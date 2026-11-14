//
// bare_web.cpp
//
// BM-DOS - the card's web server: from a browser on the same network, list the
// card's folders, download, upload (files or whole folders), create folders and
// delete.  boot.conf web_server = on, optionally web_password.
//
// Not Circle's CHTTPDaemon: it holds a whole request and a whole response in a
// buffer, which suits small pages and not a 200 MB game.  This server is a
// scheduler task with one listening socket and one client at a time, and moves
// files in 16 KB pieces between the socket and the card:
//
//   GET  /?dir=/dos           the page: the folder, its files, the upload box
//   GET  /get?path=/dos/X     the file, as a download
//   PUT  /put?path=/dos/X     the request body becomes the file, written to
//                             X.part and renamed at the end (a cut transfer
//                             leaves the old file); missing folders are made
//   POST /mkdir?path=/dos/N   a folder
//   POST /delete?path=/dos/X  a file, or a folder and everything in it
//   POST /rename?path=/dos/X  name=Y in the body: X becomes Y, same folder
//   POST /move?path=/dos/X    to=/dest in the body: X goes into folder /dest
//
// The password is set in the setup menu (Red) or in boot.conf web_password,
// not from the page: changing it from the web may come back later on a web
// settings page of its own.
//
// The page sends each file of an upload as its own PUT, from JavaScript, with
// the folder structure in the path - no multipart parsing on this side.
//
// Every path goes through bareweb::SafePath (web_util.h): inside the card,
// no "..".  It runs as a task on core 0, so it only works when the frame loop
// yields - DOSBox keeps running, a little slower during a big transfer - and
// its file calls never interleave with DOSBox's inside FatFs.  After uploading
// while DOS runs, RESCAN in DOS makes DOSBox see the new files.
//
// Shaeon (Carlos Palmero) 2026, for BM-DOS by @mmoroca.  GPL-3.0-or-later.
//
#include "bare_env.h"
#include "web_util.h"

#include <circle/logger.h>
#include <circle/net/in.h>
#include <circle/net/ipaddress.h>
#include <circle/net/netsubsystem.h>
#include <circle/net/socket.h>
#include <circle/sched/scheduler.h>
#include <circle/sched/task.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <vector>

static const char FromWeb[] = "web";

namespace {

constexpr unsigned ChunkSize = 16 * 1024;
constexpr unsigned MaxHeader = 8 * 1024;

std::string s_Password;
u16 s_nPort = 80;
bool s_bRunning = false;

std::string Card (const std::string &Path)
{
	return "SD:" + Path;
}

bool SendAll (CSocket *pSocket, const void *pData, unsigned nLength)
{
	const u8 *p = static_cast<const u8 *> (pData);
	while (nLength != 0)
	{
		const int n = pSocket->Send (p, nLength, 0);
		if (n <= 0) return false;
		p += n;
		nLength -= static_cast<unsigned> (n);
	}
	return true;
}

bool SendText (CSocket *pSocket, const std::string &Text)
{
	return SendAll (pSocket, Text.data (), static_cast<unsigned> (Text.size ()));
}

void Respond (CSocket *pSocket, const char *pStatus, const char *pType, const std::string &Body,
	      const char *pExtraHeaders = "")
{
	char Header[256];
	snprintf (Header, sizeof Header,
		  "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %u\r\n%sConnection: close\r\n\r\n",
		  pStatus, pType, static_cast<unsigned> (Body.size ()), pExtraHeaders);
	SendText (pSocket, Header);
	SendText (pSocket, Body);
}

struct TEntry
{
	std::string Name;
	bool bFolder;
	u64 nSize;
};

std::vector<TEntry> List (const std::string &Dir)
{
	std::vector<TEntry> Out;
	DIR *pDir = opendir (Card (Dir).c_str ());
	if (pDir == nullptr) return Out;
	while (const dirent *pEntry = readdir (pDir))
	{
		const std::string Name = pEntry->d_name;
		if (Name.empty () || Name == "." || Name == "..") continue;
		struct stat Info;
		const std::string Full = Card (Dir == "/" ? "/" + Name : Dir + "/" + Name);
		if (stat (Full.c_str (), &Info) != 0) continue;
		Out.push_back ({ Name, S_ISDIR (Info.st_mode), static_cast<u64> (Info.st_size) });
	}
	closedir (pDir);
	std::sort (Out.begin (), Out.end (), [] (const TEntry &a, const TEntry &b)
	{
		if (a.bFolder != b.bFolder) return a.bFolder;
		return strcasecmp (a.Name.c_str (), b.Name.c_str ()) < 0;
	});
	return Out;
}

// A short form body (application/x-www-form-urlencoded): what came with the
// header plus the rest, up to nMax bytes.  "" if it is longer or cut.
bool ReadSmallBody (CSocket *pSocket, const std::string &Already, u64 nLength, std::string *pBody)
{
	constexpr u64 MaxForm = 1024;
	if (nLength > MaxForm)
	{
		return false;
	}
	*pBody = Already.substr (0, static_cast<size_t> (nLength));
	char Buffer[256];
	while (pBody->size () < nLength)
	{
		const int n = pSocket->Receive (Buffer, sizeof Buffer, 0);
		if (n <= 0) return false;
		pBody->append (Buffer, static_cast<size_t> (n));
	}
	pBody->resize (static_cast<size_t> (nLength));
	return true;
}


// Why a delete, rename or move must be refused, or "" if it need not: a disk
// image DOS has in a drive, or a file a DOS program has open - there or inside
// this folder.  FatFs keeps no lock, and removing an open file can corrupt the
// card (bare_dosfiles.cpp).
std::string InUse (const std::string &Path)
{
	if (const char cDrive = BareDiskInUse (Path.c_str ()))
	{
		return std::string ("Está metido en la unidad ") + cDrive + ": de DOS (o lo está algo "
		       "de dentro de esta carpeta). Sácalo antes en el menú: Win+F12, Unidades.";
	}
	if (const char cDrive = BareDosFileOpen (Path.c_str ()))
	{
		return std::string ("Un programa de DOS lo tiene abierto (o algo de dentro de esta "
		       "carpeta), en la unidad ") + cDrive + ":. Sal de ese programa en DOS y vuelve "
		       "a intentarlo.";
	}
	return "";
}

std::string FreeSpace (void)
{
	const u64 nFree = BareCardFreeBytes ();
	return nFree == 0 ? std::string ("?") : bareweb::HumanSize (nFree);
}

// Something on the card changed from here (a file put, a folder made, deleted,
// renamed or moved), and when.  DOSBox keeps the card's folders cached, so DOS
// would not see it until RESCAN: the frame loop asks BareWebTakeChanges() and
// empties that cache itself, once the web has been quiet for a moment - one
// rescan at the end of a folder upload, not one per file.
bool s_bChanged = false;
u64 s_nChangedMicros = 0;

void Changed (void)
{
	s_bChanged = true;
	s_nChangedMicros = BareMicros ();
}

// --- the page ---------------------------------------------------------------------

std::string Page (const std::string &Dir)
{
	using namespace bareweb;
	std::string H;
	H += "<!doctype html><html lang=es><head><meta charset=utf-8>"
	     "<meta name=viewport content='width=device-width,initial-scale=1'>"
	     "<title>BM-DOS - " + HtmlEscape (Dir) + "</title><style>"
	     "body{font:15px system-ui,sans-serif;margin:0;background:#0000aa;color:#fff}"
	     "header{background:#00aaaa;color:#000;padding:.6em 1em;font-weight:bold}"
	     "main{padding:1em;max-width:60em}"
	     "a{color:#ffff55}table{border-collapse:collapse;width:100%;background:#aaa;color:#000}"
	     "td,th{padding:.35em .6em;border-bottom:1px solid #888;text-align:left}"
	     "th{background:#555;color:#fff}td.n{text-align:right;white-space:nowrap}"
	     "td a{color:#0000aa}button{font:inherit;cursor:pointer}"
	     ".bar{display:flex;flex-wrap:wrap;gap:.5em;align-items:center;margin:.5em 0 1em}"
	     ".btn{display:inline-block;cursor:pointer;font:inherit;padding:.3em .8em;"
	     "border:1px solid #55ffff;background:#0000aa;color:#fff}"
	     "#drop{flex:1;min-width:16em;border:2px dashed #55ffff;padding:.6em;text-align:center}"
	     "#drop.on{background:#0000ff}"
	     // The upload box: fixed at the bottom of the window, the same size
	     // from the first file to the last (the page under it does not move),
	     // gone when the upload ends - or left with the failures and a button.
	     // The shadow covers the page meanwhile: nothing to click by mistake.
	     "#up{position:fixed;left:50%;bottom:1em;transform:translateX(-50%);box-sizing:border-box;"
	     "width:min(32em,calc(100% - 2em));background:#000080;border:2px solid #55ffff;padding:.8em 1em;"
	     "box-shadow:0 0 0 100vmax rgba(0,0,0,.45)}"
	     "#upt{white-space:nowrap;overflow:hidden;text-overflow:ellipsis}"
	     "#upn{font-size:.85em;color:#aaa}"
	     ".pb{height:1em;background:#333;margin:.5em 0;border:1px solid #55ffff}"
	     ".pb i{display:block;height:100%;width:0;background:#55ffff}"
	     "#upe{max-height:8em;overflow:auto;font-family:monospace;font-size:.85em;color:#ff5555;white-space:pre-wrap}"
	     // Phones: the three buttons of a row go under its name instead of
	     // pushing the table wider than the screen, and the drop zone (no
	     // dragging on a touch screen) leaves the bar.
	     "@media (max-width:40em){main{padding:.6em}table,tbody{display:block}"
	     "tr{display:grid;grid-template-columns:1fr auto}td,th{padding:.3em .4em}"
	     "th:last-child,tr:not(.f) td:last-child{display:none}"
	     "tr.f td{border-bottom:0}tr.f td:first-child{word-break:break-all}"
	     "tr.f td:last-child{grid-column:1/3;padding-top:0;border-bottom:2px solid #666;white-space:normal!important}"
	     "tr.f td:last-child button{margin:.15em .3em .15em 0;padding:.25em .6em}}"
	     "@media (hover:none){#drop{display:none}}"
	     "</style></head><body><header>BM-DOS &mdash; tarjeta SD"
	     "<span style='float:right;font-weight:normal'>libre: " + FreeSpace () + "</span>"
	     "</header><main>";

	// Breadcrumbs.
	H += "<p><a href='/?dir=/'>SD:</a>";
	std::string Acc;
	size_t i = 1;
	while (i < Dir.size ())
	{
		size_t e = Dir.find ('/', i);
		if (e == std::string::npos) e = Dir.size ();
		const std::string Part = Dir.substr (i, e - i);
		Acc += "/" + Part;
		H += " / <a href='/?dir=" + UrlEncode (Acc) + "'>" + HtmlEscape (Part) + "</a>";
		i = e + 1;
	}
	H += "</p>";

	// The actions first, above the list: upload files, upload a folder, a new
	// folder, and the drop zone - what the page is for, without scrolling
	// down a long folder to find it.
	H += "<div class=bar>"
	     "<label class=btn>Subir ficheros<input type=file id=files multiple hidden></label>"
	     "<label class=btn>Subir carpeta<input type=file id=dirs webkitdirectory multiple hidden></label>"
	     "<button class=btn onclick=mkdir()>Nueva carpeta</button>"
	     "<div id=drop>o arrastra aquí ficheros o carpetas para subirlos a <b>" + HtmlEscape (Dir) + "</b></div>"
	     "</div>"
	     "<div id=up hidden><div id=upt></div><div class=pb><i id=upb></i></div>"
	     "<div id=upn></div><div id=upe></div>"
	     "<p id=upk hidden><button class=btn onclick=location.reload()>Aceptar</button></p></div>";

	H += "<table><tr><th>Nombre</th><th class=n>Tamaño</th><th></th></tr>";
	if (Dir != "/")
	{
		H += "<tr><td><a href='/?dir=" + UrlEncode (Parent (Dir)) + "'>.. (subir)</a></td><td></td><td></td></tr>";
	}
	for (const TEntry &E : List (Dir))
	{
		const std::string Path = Dir == "/" ? "/" + E.Name : Dir + "/" + E.Name;
		H += "<tr class=f><td>";
		if (E.bFolder)
			H += "<a href='/?dir=" + UrlEncode (Path) + "'>[" + HtmlEscape (E.Name) + "]</a>";
		else
			H += "<a href='/get?path=" + UrlEncode (Path) + "'>" + HtmlEscape (E.Name) + "</a>";
		H += "</td><td class=n>" + std::string (E.bFolder ? "carpeta" : HumanSize (E.nSize)) + "</td>"
		     "<td style='white-space:nowrap'>"
		     "<button onclick=\"ren('" + JsString (UrlEncode (Path)) + "','" + JsString (E.Name) + "')\">Renombrar</button> "
		     "<button onclick=\"mov('" + JsString (UrlEncode (Path)) + "','" + JsString (E.Name) + "')\">Mover</button> "
		     "<button onclick=\"del('" + JsString (UrlEncode (Path)) + "','"
		     + JsString (E.Name) + "'," + (E.bFolder ? "1" : "0") + ")\">Borrar</button></td></tr>";
	}
	H += "</table>";

	H += "<p><small>DOS ve lo que subas en cuanto termina la subida (si un programa ya tenía "
	     "la carpeta en pantalla, puede hacer falta volver a entrar en ella). "
	     "No cortes la corriente mientras se sube algo.</small></p>";

	H += "<script>const DIR=" + std::string ("'") + JsString (Dir) + "';"
	     "const $=i=>document.getElementById(i);"
	     "function enc(p){return encodeURIComponent(p).replace(/%2F/g,'/')}"
	     "function size(n){return n<1048576?(n/1024).toFixed(0)+' KB':(n/1048576).toFixed(1)+' MB'}"
	     "function put(file,rel,prog){const p=(DIR=='/'?'':DIR)+'/'+rel;"
	     "return new Promise(ok=>{const x=new XMLHttpRequest();x.open('PUT','/put?path='+enc(p));"
	     "x.upload.onprogress=e=>prog(e.loaded);"
	     "x.onload=()=>ok(x.status==200);x.onerror=()=>ok(false);x.send(file)})}"
	     "let busy=false;window.onbeforeunload=e=>{if(busy){e.preventDefault();return ''}};"
	     "async function upload(list){if(!list.length)return;"
	     "const tot=list.reduce((a,[f])=>a+f.size,0)||1;let done=0,n=0,bad=0;"
	     "busy=true;$('up').hidden=false;$('upe').textContent='';"
	     "const show=(rel,l)=>{const pc=100*(done+l)/tot;$('upb').style.width=pc.toFixed(1)+'%';"
	     "$('upt').textContent='Subiendo '+n+' de '+list.length+': '+rel;"
	     "$('upn').textContent=size(done+l)+' de '+size(tot)+' ('+Math.floor(pc)+' %)'+(bad?', '+bad+' con error':'');"
	     "document.title=Math.floor(pc)+'% - BM-DOS'};"
	     "for(const [f,rel] of list){n++;show(rel,0);"
	     "if(!await put(f,rel,l=>show(rel,l))){bad++;$('upe').textContent+='ERROR '+rel+'\\n'}"
	     "done+=f.size;show(rel,0)}"
	     "busy=false;if(!bad){location.reload();return}"
	     "$('upt').textContent=(list.length-bad)+' de '+list.length+' subidos; '+(bad==1?'1 no se pudo subir:':bad+' no se pudieron subir:');"
	     "$('upk').hidden=false}"
	     "document.getElementById('files').onchange=e=>upload([...e.target.files].map(f=>[f,f.name]));"
	     "document.getElementById('dirs').onchange=e=>upload([...e.target.files].map(f=>[f,f.webkitRelativePath]));"
	     "const d=document.getElementById('drop');"
	     "d.ondragover=e=>{e.preventDefault();d.classList.add('on')};d.ondragleave=()=>d.classList.remove('on');"
	     "async function walk(entry,path,out){if(entry.isFile){out.push([await new Promise(r=>entry.file(r)),path+entry.name])}"
	     "else{const r=entry.createReader();let b;do{b=await new Promise(ok=>r.readEntries(ok));"
	     "for(const e of b)await walk(e,path+entry.name+'/',out)}while(b.length)}}"
	     "d.ondrop=async e=>{e.preventDefault();d.classList.remove('on');const out=[];"
	     "for(const it of e.dataTransfer.items){const en=it.webkitGetAsEntry();if(en)await walk(en,'',out)}upload(out)};"
	     "async function del(p,n,dir){if(!confirm('¿Borrar '+n+(dir?' y todo lo que contiene':'')+'?'))return;"
	     "const r=await fetch('/delete?path='+p,{method:'POST'});if(!r.ok)alert(await r.text());location.reload()}"
	     "async function mkdir(){const n=prompt('Nombre de la carpeta:');if(!n)return;"
	     "const r=await fetch('/mkdir?path='+enc((DIR=='/'?'':DIR)+'/'+n),{method:'POST'});"
	     "if(!r.ok)alert(await r.text());location.reload()}"
	     "async function post(url,data){const r=await fetch(url,{method:'POST',"
	     "headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(data)});"
	     "if(!r.ok){alert(await r.text());return false}return true}"
	     "async function ren(p,n){const m=prompt('Nuevo nombre para '+n+':',n);if(!m||m==n)return;"
	     "if(await post('/rename?path='+p,{name:m}))location.reload()}"
	     "async function mov(p,n){const d=prompt('Mover '+n+' a la carpeta (por ejemplo /dos/JUEGOS):',DIR);"
	     "if(!d||d==DIR)return;if(await post('/move?path='+p,{to:d}))location.reload()}"
	     "</script></main></body></html>";
	return H;
}

// --- file operations ---------------------------------------------------------------

bool MakeFolders (const std::string &Dir)
{
	if (Dir == "/" || Dir.empty ()) return true;
	struct stat Info;
	if (stat (Card (Dir).c_str (), &Info) == 0) return S_ISDIR (Info.st_mode);
	if (!MakeFolders (bareweb::Parent (Dir))) return false;
	return mkdir (Card (Dir).c_str (), 0777) == 0;
}

bool RemoveTree (const std::string &Path)
{
	struct stat Info;
	if (stat (Card (Path).c_str (), &Info) != 0) return false;
	if (S_ISDIR (Info.st_mode))
	{
		for (const TEntry &E : List (Path))
		{
			if (!RemoveTree (Path + "/" + E.Name)) return false;
		}
	}
	return remove (Card (Path).c_str ()) == 0;
}

void SendFile (CSocket *pSocket, const std::string &Path)
{
	struct stat Info;
	FILE *pFile = nullptr;
	if (stat (Card (Path).c_str (), &Info) != 0 || S_ISDIR (Info.st_mode)
	    || (pFile = fopen (Card (Path).c_str (), "rb")) == nullptr)
	{
		Respond (pSocket, "404 Not Found", "text/plain; charset=utf-8", "No existe: " + Path);
		return;
	}

	const std::string Name = Path.substr (Path.find_last_of ('/') + 1);
	char Header[512];
	snprintf (Header, sizeof Header,
		  "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %llu\r\n"
		  "Content-Disposition: attachment; filename=\"%s\"\r\nConnection: close\r\n\r\n",
		  static_cast<unsigned long long> (Info.st_size), Name.c_str ());
	if (SendText (pSocket, Header))
	{
		static u8 Buffer[ChunkSize];
		size_t n;
		while ((n = fread (Buffer, 1, sizeof Buffer, pFile)) != 0)
		{
			if (!SendAll (pSocket, Buffer, static_cast<unsigned> (n))) break;
		}
	}
	fclose (pFile);
}

// The body (nLength bytes, nAlready of them already read with the header) to
// Path, through Path.part.
bool ReceiveFile (CSocket *pSocket, const std::string &Path, const std::string &Already, u64 nLength)
{
	if (!MakeFolders (bareweb::Parent (Path))) return false;

	const std::string Part = Card (Path + ".part");
	FILE *pFile = fopen (Part.c_str (), "wb");
	if (pFile == nullptr) return false;

	bool bOk = true;
	u64 nGot = Already.size () < nLength ? Already.size () : nLength;
	if (nGot != 0 && fwrite (Already.data (), 1, nGot, pFile) != nGot) bOk = false;

	static u8 Buffer[ChunkSize];
	while (bOk && nGot < nLength)
	{
		const unsigned nWant = nLength - nGot < ChunkSize ? static_cast<unsigned> (nLength - nGot) : ChunkSize;
		const int n = pSocket->Receive (Buffer, nWant, 0);
		if (n <= 0) { bOk = false; break; }
		if (fwrite (Buffer, 1, static_cast<size_t> (n), pFile) != static_cast<size_t> (n)) bOk = false;
		nGot += static_cast<u64> (n);
	}

	bOk = fclose (pFile) == 0 && bOk;		// f_close: f_sync to the card
	if (!bOk)
	{
		remove (Part.c_str ());
		return false;
	}
	remove (Card (Path).c_str ());
	return rename (Part.c_str (), Card (Path).c_str ()) == 0;
}

// --- one request ----------------------------------------------------------------------

void Handle (CSocket *pSocket)
{
	pSocket->SetOptionReceiveTimeout (15 * 1000000);

	// The header, and whatever of the body came with it.
	std::string Data;
	static char Buffer[2048];
	size_t nHeaderEnd;
	while ((nHeaderEnd = Data.find ("\r\n\r\n")) == std::string::npos)
	{
		if (Data.size () > MaxHeader) return;
		const int n = pSocket->Receive (Buffer, sizeof Buffer, 0);
		if (n <= 0) return;
		Data.append (Buffer, static_cast<size_t> (n));
	}
	const std::string Header = Data.substr (0, nHeaderEnd);
	const std::string Body = Data.substr (nHeaderEnd + 4);

	bareweb::TRequestLine R;
	if (!bareweb::ParseRequestLine (Header.substr (0, Header.find ("\r\n")), &R))
	{
		Respond (pSocket, "400 Bad Request", "text/plain", "Bad request");
		return;
	}

	// Headers that matter: the body's length and the password.
	u64 nLength = 0;
	std::string Auth;
	size_t i = Header.find ("\r\n");
	while (i != std::string::npos)
	{
		const size_t e = Header.find ("\r\n", i + 2);
		const std::string Line = Header.substr (i + 2, e == std::string::npos ? std::string::npos : e - i - 2);
		const size_t c = Line.find (':');
		if (c != std::string::npos)
		{
			std::string Name = Line.substr (0, c);
			for (char &ch : Name) ch = static_cast<char> (tolower (static_cast<unsigned char> (ch)));
			std::string Value = Line.substr (c + 1);
			while (!Value.empty () && Value[0] == ' ') Value.erase (0, 1);
			if (Name == "content-length") nLength = strtoull (Value.c_str (), nullptr, 10);
			else if (Name == "authorization") Auth = Value;
		}
		i = e;
	}

	if (!s_Password.empty () && !bareweb::BasicAuthOk (Auth, s_Password))
	{
		Respond (pSocket, "401 Unauthorized", "text/plain; charset=utf-8",
			 "Hace falta la contraseña (web_password de boot.conf).",
			 "WWW-Authenticate: Basic realm=\"BM-DOS\"\r\n");
		return;
	}

	const std::string Raw = bareweb::QueryParam (R.Query, R.Path == "/" ? "dir" : "path");
	const std::string Path = bareweb::SafePath (Raw.empty () ? "/" : Raw);
	if (Path.empty ())
	{
		Respond (pSocket, "400 Bad Request", "text/plain; charset=utf-8", "Ruta no válida: " + Raw);
		return;
	}

	if (R.Method == "GET" && R.Path == "/")
	{
		Respond (pSocket, "200 OK", "text/html; charset=utf-8", Page (Path));
	}
	else if (R.Method == "GET" && R.Path == "/get")
	{
		SendFile (pSocket, Path);
	}
	else if (R.Method == "PUT" && R.Path == "/put" && Path != "/")
	{
		const bool bOk = ReceiveFile (pSocket, Path, Body, nLength);
		Changed ();
		CLogger::Get ()->Write (FromWeb, bOk ? LogNotice : LogWarning, "PUT %s: %s", Path.c_str (),
					bOk ? "ok" : "failed");
		Respond (pSocket, bOk ? "200 OK" : "500 Internal Server Error", "text/plain; charset=utf-8",
			 bOk ? "ok" : "No se pudo escribir " + Path);
	}
	else if (R.Method == "POST" && (R.Path == "/rename" || R.Path == "/move"))
	{
		std::string Form;
		if (!ReadSmallBody (pSocket, Body, nLength, &Form))
		{
			Respond (pSocket, "400 Bad Request", "text/plain; charset=utf-8", "Formulario no válido");
			return;
		}

		if (Path == "/")
		{
			Respond (pSocket, "400 Bad Request", "text/plain; charset=utf-8", "La raíz no se mueve");
			return;
		}

		if (const std::string Why = InUse (Path); !Why.empty ())
		{
			Respond (pSocket, "409 Conflict", "text/plain; charset=utf-8", Why);
			return;
		}

		std::string To;
		if (R.Path == "/rename")
		{
			const std::string Name = bareweb::QueryParam (Form, "name");
			if (!bareweb::ValidName (Name))
			{
				Respond (pSocket, "400 Bad Request", "text/plain; charset=utf-8",
					 "Nombre no válido: sin / \\ : * ? \" < > |, y que no acabe en punto o espacio.");
				return;
			}
			const std::string Parent = bareweb::Parent (Path);
			To = Parent == "/" ? "/" + Name : Parent + "/" + Name;
		}
		else
		{
			const std::string Dest = bareweb::SafePath (bareweb::QueryParam (Form, "to"));
			struct stat Info;
			if (Dest.empty () || stat (Card (Dest).c_str (), &Info) != 0 || !S_ISDIR (Info.st_mode))
			{
				Respond (pSocket, "400 Bad Request", "text/plain; charset=utf-8",
					 "Esa carpeta no existe en la tarjeta.");
				return;
			}
			// Not into itself or a folder inside it.
			if (Dest == Path || Dest.rfind (Path + "/", 0) == 0)
			{
				Respond (pSocket, "400 Bad Request", "text/plain; charset=utf-8",
					 "Una carpeta no puede ir dentro de sí misma.");
				return;
			}
			const std::string Name = Path.substr (Path.find_last_of ('/') + 1);
			To = Dest == "/" ? "/" + Name : Dest + "/" + Name;
		}

		struct stat Exists;
		if (stat (Card (To).c_str (), &Exists) == 0)
		{
			Respond (pSocket, "409 Conflict", "text/plain; charset=utf-8", "Ya existe " + To);
			return;
		}
		// FatFs's f_rename moves too, within the card.
		const bool bOk = rename (Card (Path).c_str (), Card (To).c_str ()) == 0;
		Changed ();
		CLogger::Get ()->Write (FromWeb, LogNotice, "%s %s -> %s: %s", R.Path.c_str () + 1,
					Path.c_str (), To.c_str (), bOk ? "ok" : "failed");
		Respond (pSocket, bOk ? "200 OK" : "500 Internal Server Error", "text/plain; charset=utf-8",
			 bOk ? "ok" : "No se pudo: " + Path + " -> " + To);
	}
	else if (R.Method == "POST" && R.Path == "/mkdir" && Path != "/")
	{
		if (!bareweb::ValidName (Path.substr (Path.find_last_of ('/') + 1)))
		{
			Respond (pSocket, "400 Bad Request", "text/plain; charset=utf-8",
				 "Nombre no válido: sin / \\ : * ? \" < > |, y que no acabe en punto o espacio.");
			return;
		}
		const bool bOk = MakeFolders (Path);
		Changed ();
		Respond (pSocket, bOk ? "200 OK" : "500 Internal Server Error", "text/plain; charset=utf-8",
			 bOk ? "ok" : "No se pudo crear " + Path);
	}
	else if (R.Method == "POST" && R.Path == "/delete" && Path != "/")
	{
		if (const std::string Why = InUse (Path); !Why.empty ())
		{
			Respond (pSocket, "409 Conflict", "text/plain; charset=utf-8", Why);
			return;
		}
		const bool bOk = RemoveTree (Path);
		Changed ();
		CLogger::Get ()->Write (FromWeb, LogNotice, "delete %s: %s", Path.c_str (), bOk ? "ok" : "failed");
		Respond (pSocket, bOk ? "200 OK" : "500 Internal Server Error", "text/plain; charset=utf-8",
			 bOk ? "ok" : "No se pudo borrar " + Path);
	}
	else
	{
		Respond (pSocket, "404 Not Found", "text/plain", "Not found");
	}
}

class CWebServer : public CTask
{
public:
	void Run (void) override
	{
		// Wait for the network; bare_net.cpp started it.
		CNetSubSystem *pNet = nullptr;
		while ((pNet = CNetSubSystem::Get ()) == nullptr || !pNet->IsRunning ())
		{
			CScheduler::Get ()->MsSleep (500);
		}

		CSocket Listener (pNet, IPPROTO_TCP);
		if (Listener.Bind (s_nPort) < 0 || Listener.Listen () < 0)
		{
			CLogger::Get ()->Write (FromWeb, LogError, "cannot listen on port %u", s_nPort);
			return;
		}
		s_bRunning = true;
		CLogger::Get ()->Write (FromWeb, LogNotice, "serving the card on port %u", s_nPort);

		for (;;)
		{
			CIPAddress ForeignIP;
			u16 nForeignPort;
			CSocket *pClient = Listener.Accept (&ForeignIP, &nForeignPort);
			if (pClient == nullptr)
			{
				CScheduler::Get ()->MsSleep (100);
				continue;
			}
			Handle (pClient);
			delete pClient;
		}
	}
};

} // namespace

boolean BareWebStart (const char *pPassword, unsigned nPort)
{
	if (BareNetMode () == BareNetOff)
	{
		return FALSE;
	}
	s_Password = pPassword != nullptr ? pPassword : "";
	s_nPort = static_cast<u16> (nPort != 0 ? nPort : 80);
	new CWebServer;
	return TRUE;
}

boolean BareWebRunning (void)
{
	return s_bRunning ? TRUE : FALSE;
}

boolean BareWebTakeChanges (void)
{
	// 1.5 s without another change: between the files of one upload the
	// browser takes far less, so a folder of a thousand files is one rescan.
	if (!s_bChanged || BareMicros () - s_nChangedMicros < 1500000)
	{
		return FALSE;
	}
	s_bChanged = false;
	return TRUE;
}
