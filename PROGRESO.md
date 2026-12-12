# Progreso del trabajo de Shaeon en BM-DOS

Fichero de trabajo para retomar el trabajo si una sesión se corta. Se
actualiza al empezar y al terminar cada paso, y se lee al empezar cada sesión.
(Estuvo en docs/PROGRESO.md; docs/ está en el .gitignore del proyecto.)

**Regla al empezar una sesión:** `git status` y `git log -3`.  Si hay cambios sin
guardar o commits que no aparecen aquí, son de un intento interrumpido: se
revisan como código ajeno antes de usarlos, y se anotan aquí.

Repositorio: fork `github.com/shaeon/baremetaldos` (de `mmoroca/baremetaldos`),
rama `main`.  Entrega: bundle `git bundle create ... <base>..shaeon-main`, que el
usuario aplica con `git fetch <bundle> shaeon-main && git merge --ff-only FETCH_HEAD`.

## Releases

- 0.80 (9-dic): primera release publicada. `CHANGELOG.md` (inglés) y
  `CHANGELOG.es.md` (español), entrada nueva al principio en cada versión.
  Notas de la release bilingües aparte (RELEASE_vX.YY.md, no van al repo).
- Siguiente versión: subir `BMDOS_VERSION` (+0.01), cambiar el título "Sin
  publicar" de los dos CHANGELOG por la versión y fecha, commit, push,
  etiqueta `vX.YY`, publicar el borrador que crea Actions.  La 0.81 sirve
  además para probar el actualizador en placa (F4).
- Notas de la release: el enlace al español tiene que llevar la URL completa
  de la etiqueta y un ancla explícita sin tilde (GitHub añade `user-content-`
  a los id de los títulos y el `#español` relativo no funciona):
  `*[Versión en español más abajo](https://github.com/shaeon/baremetaldos/releases/tag/vX.YY#espanol)*`
  y, antes de `## Español`, `<a name="espanol"></a>`.

## Upstream .105 (12-dic)

8714a66 "Fix USB gamepad support (Xbox/HID) and boot_log=off".  Traído: los
mandos genéricos (botones en bruto desde el bit 0 + hat; pad_map.h
FromGeneric/HatBits/Normalize, GetProperties en ScanGamepads), en 2 ejes los
botones 3/4 disparan 1/2, en 4 ejes sin clics de ratón por los hombros, la CM5
en la fila de la Pi 5 del README.  No traído: joysticktype leído de dosbox.conf
(lo nuestro va en boot.conf/menú y el core reescribe esa línea), loglevel=0
con boot_log=off (vaciaría bmdos.log; nuestra pantalla ya no muestra el log de
Circle), su Setup y sus capturas.  El resto del commit (puerto como joystick,
vkbd_enabled=false) ya lo teníamos desde el 15-nov.

## Hecho (en `main` del fork)

1. MIDI en el núcleo 1 (Munt + FluidSynth), ganancia, diagnóstico en el panel.
2. Núcleos: gestor único (`bare_cores.cpp`), WFE para los libres.
3. Vídeo en el núcleo 2: triple búfer, doble página, vsync, proxy del mailbox,
   log de Circle fuera de la pantalla, escalador rápido, escalado nítido.
4. Audio: filtro de continua, limitador suave, contador de huecos.
5. CI en GitHub Actions: Pi 3, 4 y 5 + tarjeta completa (`BM-DOS-card.zip`).

## Hecho después del menú, paso 1

En GitHub hasta `9cbffd3` (elegir red WiFi).  Los dos últimos de la tabla
están en local y en el bundle, pendientes de push.

| Commit | Paso |
|---|---|
| 5a138f6 | Menú: ajustes que se guardan, pestaña Vídeo, diálogos |
| 3ea6b07 | Menú: Máquina |
| 80f4a2e | Menú: Sonido (salida, volúmenes, tarjetas, MIDI, pruebas) |
| 3836354 | Menú: Unidades (C:/E: carpetas, A:/D: imágenes en caliente, explorador) |
| 5a7270e | Menú: Entrada (KEYB, ratón, joystick) |
| a9d7eb8 | Menú: Rendimiento; el governor respeta `mode` |
| 289cfc8 | Menú: Arranque; SUPR/F2 al encender |
| a121ca7 | Red 1: Ethernet/WiFi, DHCP, NTP, zona horaria |
| 2d78fd9 | Red 2: módem y null-modem (capa SDL_net sobre sockets de Circle) |
| 357770d | Red 3: IPX sobre UDP |
| 9cbffd3 | Menú: elegir red WiFi (--wrap de ReceiveScanResult, campo de texto, teclado ES/US) |
| 533baea | **Encontrado sin conocer su origen** (intento interrumpido): WiFi encendido por defecto; espera NTP solo si hay red configurada. Revisado: correcto. **Confirmado por el usuario: WiFi siempre encendido.** |
| (el de "net: the card's web server") | Red 4: servidor web de la tarjeta (encontrado a medias de un intento interrumpido, revisado, corregido el escapado en la página, terminado) |
| (el de "fix: firmware calls from two cores, stdout off the screen...") | Fallos vistos en placa: carrera en el búfer del firmware de Circle (parche), stdout fuera de la pantalla, MIDI que perdía eventos sin consumo de audio |
| (el de "boot: BIOS-style logo, no rainbow splash...") | Logo de arranque original, sin arcoíris (disable_splash), boot_delay=0, NTP 5 s máx., tiempo de arranque en pantalla |
| (el de "web: password from the page, rename, move, free space") | Servidor web al estilo ZXMetalCircle: contraseña desde la web, renombrar, mover, espacio libre |
| (el de "fix: the boot stopped after the \"fb:\" lines") | Cuelgue al arrancar (foto del usuario): segunda llamada a CGlueStdioInit (assert) del commit 6ca96f0; quitada.  PROGRESO.md pasa a la raíz |
| (el de "dos: Ctrl+Alt+Del as on a PC - the BIOS asks...") | Ctrl+Alt+Supr como en un PC: la BIOS emulada pide el reinicio (parche), reinicio de DOS sin reiniciar la placa, CPU y caché del dynarec limpias, MIDI aparcado; R del menú = reiniciar DOS.  **Probar en placa:** 10-20 reinicios seguidos (memoria libre estable), sonido/ratón/CD después, reiniciar tras DOOM (modo protegido), Windows 3.x se queda la combinación. |
| (el de "fix: clock and temperature read only with the panel on") | Temperatura y reloj a 0: BareSysInfoRefresh solo corría con el panel PetSis visible; ahora siempre (y en el menú).  El veto por temperatura del governor no actuaba con el panel oculto.  Corrige la explicación anterior (no era la carrera del búfer del firmware) |

## En curso

**Punto 2 (governor por fotograma emulado + ver qué hace) - HECHO, pendiente de
probar en placa:** en la escena del 12-nov, "over" debe dejar de crecer y el
reloj bajar si la carga media queda por debajo del 75 %.
Pasos: [x] trabajo por fotograma (kernel: dividir por las fronteras de la
llamada)  [x] contadores en bare_sysinfo (SetLevel con motivo; subidas,
bajadas, tiempo por nivel, carga media)  [x] mostrarlos en Rendimiento
[x] pruebas PC  [x] compilar  [x] commit + bundle ("governor: work per emulated frame...").

**Punto 3 (governor sube antes: huecos de audio + calentamiento al arrancar un
programa) - HECHO, pendiente de probar en placa.**  Pasos: [x] ver detección del prompt
(no la hay: "CLI" es "sin imagen 1 s") y contador de huecos  [x] diseño:
PSP de DOS (bare_dosfiles.cpp) para el arranque de programas; 10 s arriba;
hueco -> +1 nivel (cada 0,5 s), 15 s sin bajar; 2 s de gracia tras menú /
pausa / reinicio; temperatura manda  [x] política + 11 pruebas (check-governor)
[x] kernel  [x] compilar  [x] commit + bundle ("governor: rise early...").
Limitación conocida: si el autoexec lanza un juego al arrancar, el primer PSP
visto puede ser el del juego (no hay calentamiento ese primer arranque).

**Punto 5 (perfilador) - HECHO, pendiente de leerlo en placa.**  (Encontrado a medias de
una sesión cortada; su aprobación no está en la conversación visible, pero el
usuario pidió "sigue por donde te has quedado".)  Objetivo del usuario:
decidir si se mueve el sonido al núcleo libre (3).  Pasos: [x] dónde mezcla
DOSBox (MixerChannel::Mix)  [x] diseño (ventanas de 1 s, CNTPCT_EL0)
[x] patches/dosbox-core/mixer-profile.patch  [x] port: bare_profile.cpp +
profile_core.h (check-profile); vídeo, audio, entrada (dentro de la llamada),
llamada y espera  [x] Rendimiento: "Dónde se va el tiempo"; páginas largas:
el cursor recorre las líneas informativas (menu_model.h, prueba nueva)
[x] pruebas PC  [x] compilar  [x] commit + bundle ("profile: where core 0's time goes...").

**Captura del perfilador en placa (12-nov):** "Teclado y ratón 49 %, CPU x86 0 %,
Esperando 51 %".  Error de medida: BareInputPoll termina con Yield(), que
cede la CPU a la tarea del emulador; medirlo desde fuera cargaba toda la
emulación al teclado.  Arreglado (se mide antes del Yield).  Lectura real:
emulación ~49 %, esperando 51 %: holgura de sobra (Carga 51 %, "comf").
El usuario dice que el teclado "está como lento": PREGUNTA pendiente de qué
exactamente (letras que tardan / repetición al mantener / menú).  Con el
arreglo de teclas repetidas, mantener una tecla ya repite como un PC (DOSBox:
500 ms de espera, luego ~30/s) y no a ráfagas como antes.

**WiFi muy lento en coger IP (usuario, 12-nov).**  Causa: la red, el WLAN,
wpa_supplicant y el DHCP son tareas del planificador y solo corren cuando
alguien cede la CPU; el metrónomo esperaba girando (SimpleusDelay) - la
mitad de cada segundo en un juego holgado - y el menú y la pausa también
(SimpleMsDelay).  Arreglo: esperas que ceden la CPU (Yield / MsSleep).
Además: la versión mostrada ("2026-11-10.78") es el sello manual del
proyecto, igual en todos los kernels; ahora se añade el commit
(build/bmdos_version.h, generado por el Makefile).  Hecho y entregado
("net: wait by yielding...").  Falta: probar en placa cuánto tarda la IP.

**Tres fallos del usuario (12-nov, tras "net: wait by yielding"):**
1. Hora: DOS siempre en 1970 (el WiFi tarda más de los 5 s de espera).  Hecho:
   patches/dosbox-core/bios-time-sync.patch (BIOS_SyncHostTime) y el bucle
   pone el reloj de DOS en cuanto hay hora de red; el arranque ya no espera.
2. IP que no llega con el menú (BIOS) abierto: con el kernel anterior el menú
   esperaba girando; c8751c6 ya lo cambió a MsSleep.  PROBAR con el kernel nuevo.
3. Reinicio de DOS: "Reiniciando DOS..." y pantalla negra muerta.  Causa: el
   DOSBox nuevo falla al arrancar (E_Exit) -> pide SHUTDOWN -> el port APAGABA
   la placa.  Hecho: tras un reinicio, ese SHUTDOWN se trata como fallo: se
   muestra el error de DOSBox, se guarda en SD:/bmdos-error.txt y se reinicia
   la placa.  CAUSA RAÍZ PROBABLE ENCONTRADA: la tabla de dispositivos de DOS
   (10 huecos) no se vacía al desmontar: cada arranque añade CON/NUL/LPT1 y
   nunca se quitan -> "DOS:Too many devices added" al 2º-3er reinicio.
   Arreglo: BareDosForgetDevices (bare_dosfiles.cpp) en el reinicio.  Si aún
   falla, el mensaje en pantalla / SD:/bmdos-error.txt dirá qué.
Compilado; commit "dos: the restart survives..."; falta probar en placa.

**Web (usuario, 12-nov): acciones arriba, y quitar el cambio de contraseña
desde la web (quizá más adelante en una página de configuración web).**  Hecho
("web: the actions on top..."): barra arriba (Subir ficheros, Subir carpeta,
Nueva carpeta, zona de arrastre); fuera la sección de contraseña, su JS, la
ruta /password y SavePassword.  La contraseña se pone en el menú o boot.conf.
IDEA PARA MÁS ADELANTE: página de configuración web.

**Punto 20 (panel de estado desde el menú) + rehacer la pestaña Salir -
HECHO, pendiente de probar en placa.**  El usuario: Salir "queda un poco raro"; quiere
"guardar y seguir en la BIOS" y "guardar y reiniciar la placa" (para aplicar
los cambios).  Pasos: [x] leer Salir actual  [x] diseño  [x] panel (boot.conf
+ Vídeo)  [x] Salir  [x] pruebas PC  [x] compilar  [x] commit + bundle ("menu: Salir rebuilt...").
  Hecho: boot.conf panel (+2 casos), "Panel de estado" en Vídeo (al momento);
  Salir en tres grupos (Guardar / Sin guardar / Reiniciar y apagar), Guardar y
  seguir, Guardar y reiniciar la placa, Deshacer los cambios; reiniciar DOS,
  la placa o apagar preguntan si hay cambios; el título recuerda "reinicia la
  placa/DOS para aplicar" (s_nApplyPending); las acciones sin valor usan toda
  la fila para el nombre (CMenu::LabelWidth).

**Punto 24 (Makefile con GNU Make 4.3) - HECHO ("make: the toolchain by its full path...").**  Causa:
Make < 4.4 no pasa el PATH exportado a $(shell), y Circle (Rules.mk) busca
libgcc.a, libstdc++.a, crtbegin.o... con $(shell $(CPP) -print-file-name).
Arreglo: override PREFIX/PREFIX64 con la ruta completa de opt/ (Makefile).
Comprobado: compila entero sin el toolchain en el PATH, kernel del mismo
tamaño (6930312) que con él.

**Punto 21: actualizador desde GitHub, importado de ZXMetalCircle (pedido
13-nov) - DISEÑO PROPUESTO, esperando respuesta del usuario.**
Origen (github.com/shaeon/ZXMetalCircle, src/): updater.cpp/.h (reglas:
CRC de todo antes de tocar, solo lo que cambia, .new + rename, kernels al
final, update/EN_CURSO, configuración como .nuevo), zipfile + inflate,
updatefs.cpp (FatFs), download/httpsclient + circleglue (Mbed TLS propio en
third_party/mbedtls con zxmc_config.h), kernelupdate.cpp (pantalla: NO se
trae, se rehace en nuestro menú).  Nuestro lado: circle-stdlib trae fuentes de
mbedtls sin compilar; el workflow YA publica release en etiqueta v*
(BM-DOS-card.zip + kernels).  Etiquetas: shaeon v0.66/v0.67/v0.78; mmoroca
hasta v0.80 (sus releases no llevan nuestro trabajo).
DECIDIDO (13-nov): numeración PROPIA (no la de mmoroca); repositorio por
defecto shaeon/baremetaldos (configurable); protegidos boot.conf, dosbox.conf,
cmdline.txt, config.txt, wpa_supplicant.conf (el nuevo como .nuevo, con opción
de usar los nuevos y guardar los del usuario como .bak) y dos/ entera; sección
"Actualización" en Sistema.  APROBADO: F1 -> F4.
También pedido: valores por defecto con GUS, MIDI y MPU-401 inteligente (HECHO,
commit "defaults: Gravis Ultrasound...").
F1 HECHA: src/update/ (updater, updatefs, zipfile, inflate, importados de
ZXMetalCircle 61494ca con su origen en la cabecera; cambios en updater.h:
lista de configuración BM-DOS, dos/ nunca se toca en lugar de esxdos_i, sin
paquete anterior, BM-DOS-card.zip / update/BM-DOS-<v>-card.zip).  make
check-update: 35 casos (escenarios de ZXMC reescritos + dos/, wpa_supplicant,
kernels de BM-DOS, deflate real con zipfile de Python y CRC), limpio con
ASan/UBSan.  En APP_SRCS (aún sin usar desde el kernel).
F2 APROBADA (13-nov), EN CURSO: HTTPS.  Hecho: MBEDTLS_REV v3.6.2 (la copia de
ZXMC es idéntica a la oficial) descargada por make fetch; config
src/update/bmdos_mbedtls_config.h; httpsclient + circleglue en src/update
(red como el resto del port); sd/certs/cacert.pem = Mozilla actual (118) + 3
raíces DigiCert retiradas por antigüedad que GitHub ha usado (NO las retiradas
por desconfianza), copiado por make-sd.sh a certs/.  ARREGLO de la F1: en la
tarjeta es dosbox/dosbox.conf (no la raíz) y dosbox/saves/ (partidas) tampoco
se toca.  check-update-live (red, fuera de check-host; CERTS=- con proxy): API,
plan B, descarga con redirección y un zip real de 67 entradas, todo bien.
Tu repo NO tiene releases publicadas todavía (solo etiquetas).
Kernel compilado con Mbed TLS (108 ficheros, +190 KB); check-host desde cero bien.
F3 APROBADA (13-nov), EN CURSO.  Antes, pedido: paquete como ZXMC - versión
en un fichero (BMDOS_VERSION, empieza en 0.80, +0.01 cada release), artefacto
subido como CARPETA (no zip dentro de zip), release BORRADOR con un único
BM-DOS-<v>-sd.zip (vale para el actualizador y para descomprimir en la SD);
el actualizador vuelve a buscar -sd.zip; el workflow para si la etiqueta no
coincide con BMDOS_VERSION.  HECHO (commit "release: BM-DOS 0.80...").
F3 hecha en el código: boot.conf update_repo / update_check / update_keep (+4
casos); src/platform/bare_update.cpp (consulta: plan B web y luego API; al
arrancar en una tarea; descarga con progreso a memoria, guarda en update/,
instala con CUpdater, poda; sin certs/cacert.pem NO descarga; EN_CURSO al
arrancar); menú Sistema, sección "Actualización" (En GitHub, Buscar, Instalar
la X, Paquetes guardados, Buscar al arrancar, Paquetes guardados, Repositorio)
y título "* hay una versión nueva"; kernel llama BareUpdateInit tras la red.
Compilado, check-host desde cero bien, commit "update: the setup menu...".  F4: probar en
placa (hace falta publicar la release v0.80 y luego una v0.81).
(13-nov, sesión nueva) Los commits "release: BM-DOS 0.80..." y "update: the
setup menu..." los hizo una sesión cortada y NO se entregaron: revisándolos.
"release" revisado: bien (BMDOS_VERSION en Makefile, kernel, menú; -sd.zip).
Arreglo encontrado: make-sd.sh dejaba dos/, dosbox/saves/ y
dosbox/system/soundfonts/ VACÍAS; los artefactos pierden las carpetas vacías,
así que el -sd.zip no tendría dos/ (C: no montaría): un LEEME.txt en cada una
(y en dosbox/system/, donde van .sf2 y ROM).
"update: the setup menu..." (F3) revisado: bien, salvo dos cosas corregidas
(commit "update: one HTTPS session at a time..."): Buscar/Instalar no miraban
si la consulta del arranque seguía (dos sesiones TLS sobre el búfer estático
de circleglue); ReadPackage reservaba el paquete sin mirar la memoria (panic).
ENTREGADO como parche encima de afc7d12 (F2 + release 0.80 + F3 + arreglos).
F4 (placa): publicar la release v0.80 (etiqueta v0.80 -> borrador -> publicar)
y después una v0.81 para que la 0.80 la encuentre e instale.
Preguntas hechas: repositorio por defecto (propuesto shaeon/baremetaldos,
configurable), numeración de nuestras etiquetas, ficheros protegidos (5 de
configuración + dos/ entero), sitio en el menú (Sistema), fases F1-F4.

**Arranque estilo PC (usuario, 13-nov) - A y B HECHOS (commit "boot: a PC's
boot screen...", 1521951, ya en su GitHub); C en marcha (ver abajo).**  Recordatorio: commits SOLO a
nombre de Shaeon, sin Co-Authored-By (preferencia del usuario).  Quiere: arrancar más
rápido; en vez del logo como splash, pantalla tipo POST de BIOS con el logo
BM-DOS en una esquina; tras la pausa de SUPR, "Iniciando BM-DOS..." como MS-DOS
y debajo el log; revisar el tiempo de arranque y el WiFi (sospecha en la 0.78).
Su GitHub ya está en 4917f91 (bundle aplicado).
Maquetas enviadas (outputs/arranque-1-post.png, arranque-2-iniciando.png;
generador /tmp/claude-0/mock/mock.py, fuente 8x16 de Circle + logo real).
Plan propuesto: A) log con tiempos "[ s,cc]" + copia en SD:/bmdos-arranque.txt
para medir en la placa; B) las dos pantallas (POST con logo arriba a la
derecha y "Pulsa SUPR o F2"; luego "Iniciando BM-DOS..." + log); C) acelerar
según los datos: candidatos SoundFont cargado en el arranque (ahora General
MIDI por defecto: 4-10 s con un .sf2 grande -> cargarlo en segundo plano en el
núcleo 1), CBcm4343Device::Initialize síncrono (firmware WiFi desde la SD),
usbpowerdelay=500 en cmdline.txt, setup_wait 2 s.  WiFi: lo lento de la 0.78
eran las esperas que giraban (arreglado en c8751c6); medir con A.

**C, primera tanda (14-nov, con el bmdos-arranque.txt de 1521951) - HECHA,
pendiente de un fichero nuevo de la placa.**  Lo medido: primera línea a
5,08 s (incluye firmware + Circle); TODO el arranque a 600 MHz (el governor
empezaba abajo y sólo actúa con fotogramas); red arranca 6,07; SUPR
6,09-8,10; carga del core 8,25-12,72 (4,5 s: DOSBox + dosbox.conf +
SoundFont); IP a 16,40 (10,3 s tras arrancar la red); NTP 18,95.  Causa
principal del WiFi lento: la tarea del emulador no cede la CPU durante su
carga, así que WPA/DHCP no corren esos 4,5 s.  Hecho: (1) arranque al reloj
máximo salvo modo Ahorro (bare_sysinfo); (2) BareThreadBreathe(): la carga de
la SoundFont cede la CPU cada bloque de 64 KB (sólo núcleo 0; switchThread
no lo cuenta como "timeout"); (3) BareBootNote(): al fichero del arranque
van "kernel: entra a los X s; Circle listo a los Y s", "red: WiFi asociada al
punto de acceso", "red: conectada, IP (WiFi, DHCP)" y la línea de
"fluidsynth: ... ready (KB en ms)".  Siguiente según el fichero nuevo: si la
SoundFont sigue pesando, cargarla en segundo plano; si "asociada" llega
tarde, mirar la inicialización del WLAN; usbpowerdelay y setup_wait 2 s.

**Sonido, web y subidas (usuario, 14-nov) - HECHO, pendiente de probar en placa.**
Vídeo de Deck of Time (RubenRetro, Allegro 4.2 DJGPP, música .mid): dos
fallos.  (a) Distorsión: la música iba por FM (Allegro sólo busca el MPU en
BLASTER "P", y DOSBox no lo ponía) y la suma recortaba en MIXER_CLIP.  En un
PC real también suena algo saturado (lo dice el usuario): parte es del juego.
(b) Cortes de 2-12 ms ~2/s: emulador corto de velocidad (bd64 de 70, w0%,
cycles=fixed 24000) -> huecos de audio; en el PC real no se corta.  Hecho:
patches/dosbox-core/sblaster-mpu-port.patch (P330 con SB16 y MPU activo),
mixer-soft-clip.patch (MIXER_CLIP suave desde el 75 % + contador
BARE_MixerTakeClips), panel: " clip N" (muestras/s recortadas) y "LENTO:
menos ciclos, Ctrl+F11" tras 3 s con bd < 95 % y w < 5 %.  cycles=max NO se
toca: el autoajuste de DOSBox (dosbox.cpp increaseticks) depende de dormir y
de GetTicks, que en nuestro bucle cooperativo no significan lo mismo; queda
como idea (ajustar ciclos desde el frontend con bd/w) si el usuario quiere.
Web: caja fija de progreso abajo (fichero n de N, barra por bytes, errores;
desaparece al acabar, o se queda con los errores y "Aceptar"), aviso al
cerrar la página a medias, tabla adaptada a móvil (botones bajo el nombre).
Lo subido se ve en DOS sin RESCAN: bare_web marca cambios, el bucle de
fotogramas vacía la caché de directorios de DOSBox (BareDosRescan) tras 1,5 s
de calma.  Pendiente de confirmar por el usuario: probar bajando ciclos.

### Revisión completa del proyecto (pedida por el usuario, 12-nov)

"Ahora que funciona y estamos afinando: revísalo y ve arreglando lo que veas;
si hay dudas, pregunta antes."  Orden de trabajo; marcar cada casilla al
terminarla y anotar debajo lo encontrado:

**Punto 1 de la lista (P1) - HECHO, pendiente de probar en placa:** en el
panel, `bd` debe quedar en ~70 (no 77), `drop` cerca de 0 y `HDMI` hacia la
mitad de la cola.  (El 2, governor por frame, no aprobado aún.)
Pasos: [x] stash pop (conflicto del Makefile resuelto: check-keys y check-pace)
[x] revisar pace_policy.h + prueba (correctos)  [x] revisar bare_thread /
kernel / bare_audio  [x] quitar lo del punto 2 (división por fotograma)
[x] arreglo propio: dos marcapasos peleaban (el del bucle frenaba al
metrónomo cuando el ajuste pedía acelerar); el del bucle ya no espera y sus
cuentas salen del metrónomo  [x] pruebas PC  [x] compilar  [x] commit + bundle ("pace: one metronome...").

- [x] R1. **Teclado en el menú** - hecho, compilado y en el commit "input: ...":
      - "muchas letras": bare_input.cpp entregaba "pulsada" toda tecla presente
        en cada informe USB (no solo las nuevas) -> key_report.h + check-keys.
        Afectaba también a DOS.
      - Mayús izquierdo: el manejador entrega los 8 modificadores en cada
        cambio (izquierdos primero); el menú tenía un solo flag de Mayús y el
        "derecho: suelto" borraba el "izquierdo: pulsado" -> un flag por tecla.
      - tecla ç (ISO, uso USB 0x32) era RETROK_UNKNOWN: no hacía nada ni en DOS
        -> RETROK_BACKSLASH (scancode 0x2B, lo que manda un PC).
      - Bloq Mayús en el menú (BareInputCapsLock); Retroceso con repetición.
      - distribución del menú: de cmdline.txt keymap= (teclado real), si no KEYB.
      - la contraseña se VE al escribir (Tab la oculta) y una línea dice con
        qué distribución se leen las teclas.
      - WiFi: se rechazaban comillas y barras invertidas; wpa_supplicant lee
        hasta la ÚLTIMA comilla (config.c os_strrchr) -> permitidas.
- [x] R2. Menú (punto 11 de la lista).  NOTA: encontrado a medias de una
      sesión cortada; su petición ("revisa todo el texto...") no está en la
      conversación visible, pero entra en la revisión aprobada.  Revisado: la
      prueba nueva da 14 fallos con el menú anterior y 0 con el nuevo.
      Pedido (según la sesión cortada) 12-nov junto con:
      "revisa todo el texto, hay partes que se cortan o no caben").
      Plan: [x] prueba en el PC que construye todas las pestañas con el
      bare_menu.cpp real (make check-menu-text, en check-host): 15 textos no
      cabían -> 0  [x] corregidos (valores cortos + texto completo en la
      ayuda; nombres largos con "~" al estilo DOS; Rendimiento por niveles;
      Red cabe sin desplazar)  [x] releído LoadSettings / Discard / Defaults:
      el País del WiFi nunca se leía (caía en la rama de boot.conf) y buscaba
      country= también en comentarios -> arreglado y con prueba
      [x] compilar, commit, bundle ("menu: every text fits...").
      Antes:
      Hecho: releído SaveSettings.  Encontrado y corregido: "País del WiFi"
      cambiado sin elegir red se marcaba guardado y no se escribía (ahora
      actualiza la línea country= de wpa_supplicant.conf).
      FALTA: releer LoadSettings (valores a medida, nDefault), "Fijar la IP
      actual", Discard/LoadDefaults con los ajustes en vivo, y probar en placa
      cada pestaña (cambiar, F10, mirar el fichero en el PC).
**R3-R6 APROBADOS por el usuario (12-nov): revisar y arreglar, en orden.**
- [x] R3. Arranque: orden, esperas, logo, SUPR, reinicio de DOS.  Encontrado y
      corregido: (a) "arranque: X s" se medía antes de cargar DOSBox (lo más
      lento); ahora después de "core: load ok"; (b) en el menú del arranque
      (SUPR, antes de que exista DOSBox) guardar opciones R pedía reiniciar
      DOS y ese reinicio corría justo tras arrancar: s_bBeforeDos; (c) tras
      reiniciar DOS el menú seguía mostrando las imágenes de A:/D:
      (BareMenuOnDosRestart).  Revisado sin cambios: orden de init, NTP solo
      si hay red configurada, doble cierre del MIDI aparcado (inofensivo).
- [x] R4. Audio y MIDI: releído BareAudioQueue (mezcla MIDI, filtro de
      continua, limitador, volumen, descartes, huecos) y el cierre aparcado
      del MIDI: sin fallos.  Sigue pendiente la saturación MIDI en DOOM
      (necesita una grabación del usuario).
- [x] R5. Vídeo: el mensaje "Reiniciando DOS..." se presenta ANTES de
      desmontar DOSBox, así que la última imagen guardada nunca apunta a un
      búfer liberado; menú encima y restaurar, bien.  Sin cambios.
- [x] R6. Red: el servidor web espera la red en su tarea (bien).  Encontrado:
      FatFs sin bloqueo (FF_FS_LOCK 0): borrar/mover/renombrar desde la web
      un fichero que DOS tiene abierto puede corromper el volumen.  Hecho lo
      seguro: la web rechaza tocar una imagen metida en A:/D: (o su carpeta)
      con BareDiskInUse.  **PREGUNTA AL USUARIO pendiente:** activar
      FF_FS_LOCK (parche a Circle) para cubrir los ficheros abiertos por los
      juegos; coste: límite de ficheros abiertos a la vez (p. ej. 64).
      **DECIDIDO (usuario, 12-nov): NO el bloqueo de FatFs (impediría a un
      programa abrir dos veces para escribir el mismo fichero), SÍ consultar
      la tabla de ficheros abiertos de DOSBox (Files[]) desde la web.**  Hecho en
      el código: bare_dosfiles.cpp (BareDosFileOpen, con las banderas de DOSBox),
      la web lo consulta junto a BareDiskInUse.  Compilado; commit "web: ...open files".
      Probar en placa: con un juego guardando partida, intentar borrar su
      fichero desde la web -> debe negarse con el motivo.
      Compilado y en el commit "review R3-R6: ...".  Pregunta respondida (ver arriba).
- [x] R7. Governor y ritmo: hecho con los puntos 1 (metrónomo) y 2 (governor
      por fotograma).
- [ ] R8. CI, make-sd, parches, README.

## Pendiente (lista rehecha el 15-nov; sustituye a la numeración anterior)

Por probar en la placa (entregado):
1. Arranque y WiFi: un bmdos-arranque.txt nuevo (c302118: reloj al máximo,
   la red respira durante la SoundFont, pasos de la conexión con tiempo).
2. Sonido: Deck of Time con P330 (barra "gm" con bytes), "clip", "LENTO" y
   bajar ciclos con Ctrl+F11 (2e094a0).
3. Web: caja fija de subida, móvil, lo subido visible en DOS sin RESCAN.
4. Lo de Miguel Ángel (.82): copias desde ISO/IMG, espacio libre real (quitar
   -freesize del dosbox.conf de la tarjeta), watchdog a 10 s.
5. Bloq Mayús y Bloq Num (bios-lock-keys.patch).
6. Mandos: stick izquierdo, botones, Start/Select, dos mandos, menú Entrada.
7. Menú en general y reinicio de DOS con Ctrl+Alt+Supr (pendiente de antes).

Esperando respuesta del usuario:
8. Test de rendimiento "486 / 386 / Pentium": ¿sólo AdLib o también Sound
   Blaster digital?  Diseño propuesto, sin empezar.
9. Teclado "lento": qué síntoma, con un kernel >= 0.80.
10. Saturación MIDI en DOOM: una grabación (va por FluidSynth, no por el
    mezclador de DOSBox: el recorte suave no le afecta).

Por hacer / propuesto:
11. Actualizador F4: etiquetar y publicar v0.80, probar la actualización a v0.81.
12. Ajuste automático de ciclos desde el frontend (con bd/w, lo que ya usa
    "LENTO"), en lugar de cycles=max.
13. SoundFont en segundo plano / inicialización del WLAN (según el punto 1).
14. Governor: margen de temperatura (A4).
15. -O3 / LTO en DOSBox-core (medir).
16. Ajustes de DOSBox en el menú: oplemu, frecuencia del mezclador, volúmenes
    del MIXER (FM, SB, GUS).
17. OPL / sonido en el núcleo 3 (sólo si el perfilador lo justifica).
18. Repetición del teclado configurable (retardo y velocidad).
19. Página de configuración por la web (y la contraseña ahí).
20. Menú: lanzador de juegos, corrección de aspecto.
21. Mandos: asignar botones "pulsándolos" (aprender) en vez de elegir de la lista.
22. Arranque desde USB / EEPROM.
23. R8: CI, make-sd, README.
24. Makefile con GNU Make 4.3 (PATH en $(shell)).
25. PR a Miguel Ángel con lo que le sirva.
Futuro, proyecto aparte: el mismo frontend con DOSBox Pure.

**Upstream .99-.104 (6-dic, acordado con el usuario) - HECHO, pendiente de placa.**
Fallos que teníamos igual: (1) teclas entregadas desde la interrupción USB ->
cola SPSC (bare_input EnqueueKeyEvent / BareInputDrainKeys, vaciada en el
sondeo del core, el bucle de fotogramas, BareMenuTick y la ventana de SUPR);
modificadores antes que teclas; ratón y LED con atómicos.  (2) Governor:
BareSysInfoSetCLIActivity recibía "inactivo" y lo leía como "activo" (ramas al
revés); cpu_max_mhz se aplicaba antes de leer el máximo del firmware (nunca
valía); sobrecarga sostenida = 10 fotogramas en 3 s de la misma racha; etiqueta
idle con pantalla quieta.  (3) GET_PERF_INTERFACE escribía un puntero sobre la
estructura (fallo PXN al llamar get_time_usec).  (4) SET_GEOMETRY se leía como
av_info (fps leído fuera de la estructura iba al ritmo).  (5) Salida limpia con
RETRO_ENVIRONMENT_SHUTDOWN (BareThreadNoteCoreExit: return en vez de
EmuThreadCanceled fuera del try).  (6) Audio: StopAndDeleteDevice (espera a
que pare la DMA), PWM/I2S sólo si HDMI falla.  NO su inversión de pFree en
BareAudioQueueFrames: nuestro kernel ya lo lee como "en cola".  (7) Presupuesto
de fotograma desde milihercios (14268 us a 70,086 Hz).  Además: logtee Flush
reentrante + fsync, rotación a .bak, dedup en anillo; teclas en pausa no se
guardan (las sueltas sí); filtro del ruido GET_VARIABLE; README con inicio
rápido sin compilar (FAT32, copiar, no grabar como imagen).  CM5/Pi 500 ya los
teníamos.  Sin traer: su Setup, sus capturas, su Ctrl+Alt+Supr, su Bloq Mayús.

**Pi 5 (usuario, 30-nov, fotos) - HECHO, pendiente de placa.**  Imagen estirada,
duplicada y logo emborronado arriba a la izquierda: el firmware de la Pi 5 dio
pitch 3840 para 1280 px (24 bpp) y nosotros pintamos 32 bpp; Circle no relee la
profundidad.  sd/config.txt [pi5]: framebuffer_depth=32 y
framebuffer_ignore_alpha=1 (estaban comentadas, como en el config de Circle).
bare_video: las sondas "fb:" van al log (se pintaban sobre la cabecera) y un
error claro si el pitch no da 4 bytes por píxel.  Antes, la tarjeta no
arrancaba: partición 0x07 (exFAT); el firmware sólo arranca FAT32.

**Upstream .94-.98 (30-nov, usuario: traer 1-6) - HECHO, pendiente de placa.**
1. Opciones del core: el core pregunta "dosbox_core_<clave>"; ni bare_coreopts
   ni pad_map casaban nunca (los ciclos iban bien de casualidad; Start/Select
   como teclas, 2/4 ejes y vkbd apagado NO llegaban).  bare_coreopts.h y su
   prueba de upstream (KEY_PREFIX, ipx=true); bare_libretro quita el prefijo
   para pad_map.  option_handling=disable de upstream NO: con "lock" (por
   defecto) el .conf ya manda (se lee antes y bloquea la opción) y "disable"
   impide al core poner joysticktype (con joysticktype=none en un dosbox.conf
   viejo no habría joystick).  sd/dosbox.conf sin joysticktype.
2. "Fotograma doble": aquí ya lo frena el metrónomo en cada frontera (12-nov);
   traído sólo que el frontend entregue un informe pendiente antes de volver a
   correr el emulador (un cambio de modo no se pisa).
3. Governor: umbral de holgura proporcional al nivel de abajo, calor de un
   nivel por lectura, return en reposo (sin diente de sierra), bajar sólo con
   holgura (fuera la regla de 30 s); se conserva lo nuestro (calentamiento,
   huecos de audio).  Pruebas de los dos en governor_test.
4. SoundFont: tras un error de lectura se cierra y reabre (FR_DISK_ERR de
   FatFs no se limpia con clearerr).
5. IPX: ya lo teníamos (11-nov, nuestro bare_sdlnet con módem); traído sólo
   ceder la CPU a la WiFi en envío y recepción UDP; [ipx] ipx=true en
   dosbox.conf; README corregido (decía "no implementado").
6. Log completo en SD:/bmdos.log (bare_logtee de upstream, boot.conf
   log_file); BareLogSetTarget para que el paso a serie no se salte el espejo.
No traído: su vídeo, su BM-DOS Setup, su red en el kernel, sus README/sd.

**Bloq Mayús (usuario, 15-nov) - HECHO.**  El LED se encendía (es nuestro) y
DOS escribía en minúsculas: en bios_keyboard.cpp CAN_USE_LOCK sólo se define
con SDL >= 1.2.14 y el SDL falso de libretro dice 0, así que el core usaba el
truco viejo de SDL (pulsar = activado, soltar = desactivado): Bloq Mayús y Bloq
Num sólo duraban mientras se tenía la tecla.  patches/dosbox-core/
bios-lock-keys.patch lo define también con __LIBRETRO__.

**Mandos (usuario, 15-nov: "seguir con la configuración de los joysticks") -
HECHO.**  Encontrado: (a) el port anunciaba el mando como "Gamepad" del core,
que pone la cruceta como joystick y el STICK IZQUIERDO EN NADA; ahora es el
"Joystick" del core (RETRO_DEVICE_SUBCLASS(ANALOG,1)) y la cruceta se pliega en
el stick (pad_map.h); (b) Circle llama B al botón de la DERECHA (nombres de
Xbox) y era el botón 1 de DOS; ahora A (abajo) es el 1; (c) el core reescribe
joysticktype él mismo (2axis/4axis), así que FCS/CH del menú nunca llegaban;
(d) un solo estado para todos los mandos.  Hecho: pad_map.h (+ prueba
check-padmap), boot.conf joystick / joy_button1..4 / joy_start / joy_select,
menú Entrada con esas opciones (se aplican al momento: botones en el
siguiente sondeo, tipo y teclas re-anunciando los puertos entre fotogramas),
dos mandos = dos joysticks (bare_portorder Ports = 2), opciones del core
contestadas por el frontend (joystick_force_2axis, padN_map_start/_select,
vkbd_enabled=false).

## Entrega con parches (desde el 12-nov, a petición del usuario)

En vez de bundle: `git format-patch --binary --stdout <su origin/main>..HEAD >
baremetaldos-<hash>.patch`; el usuario: `git am --3way fichero.patch` y `git
push origin main`.  Conserva autor, fecha y mensaje, pero los HASHES CAMBIAN
(el committer es él).  Por eso, al empezar cada entrega: `git fetch origin`
(en /tmp/chk) y, si su árbol es idéntico al mío, alinear mi main con el suyo
(`git reset --hard origin/main` tras comprobar `git diff` vacío) para que los
hashes de PROGRESO, del sello BMDOS_COMMIT y de las bases coincidan.  El sello
del kernel que entrego lleva MI hash; el de GitHub Actions, el suyo.

## Hoja de ruta de rendimiento (12-nov, pendiente de que el usuario elija)

A. Governor: A1 ver qué hace (datos en Rendimiento), A2 subir antes (huecos de
   audio como señal, calentamiento al arrancar un programa), A4 margen de
   temperatura.  (A3 overclock: DESCARTADO por ahora, decisión del usuario
   12-nov: "nada de overclocking de momento".)
B. Perfilador por partes del frame en el núcleo 0.
C. Compilación: -O3 y LTO en DOSBox-core (medir).
D. Ajustes de DOSBox en el menú: oplemu, frecuencia del mezclador, ciclos
   automáticos.
E. No copiar el frame: DESCARTADO (12-nov), a petición del usuario se midió:
   el perfilador da "Vídeo 0,4 %" del núcleo 0 (BareVideoPresent entero, copia
   incluida; ~3 % como mucho con la pantalla entera cambiando a 70 fps), y
   dosbox-core no admite GET_CURRENT_SOFTWARE_FRAMEBUFFER: evitar la copia
   obligaría a tocar el render de DOSBox o a que el núcleo 2 lea el búfer de
   DOSBox mientras se escribe (desgarros).  No compensa.
F. OPL en el núcleo 3 (solo si B lo justifica).

Lectura del panel del usuario (12-nov, escena de créditos, Pi 4):
`v2 39/s ov0 12.6ms vs | 1500 MHz 43C | L1/2 max over3215 | pace 38/70 w0% bd77
dup 0 + | fr 25673us | HDMI 4734/5292 | drop 9512 gap 0`.  Núcleo 2 bien; la
temperatura ya se lee.  bd77 > 70: la máquina avanza ~10 % más rápido que el
tiempo real sin que el bucle la frene (w0%, "+"), el audio llega de más y se
tira (drop 9512 muestras/s = ~11 % de 88200): posible origen de chasquidos.
El governor recibe el tiempo de toda la llamada (fr 25.7 ms, con ~2 fronteras
dentro) contra el presupuesto de UN frame (14.3 ms) -> ve sobrecarga
(over3215) que no es real y se queda en el máximo.  Propuesta: P1 frenar a la
máquina cuando va por delante (prioritario), P2 governor midiendo por
frontera (A1/A2).

## Otros emuladores (valorado el 12-nov a petición del usuario; sin decisión)

BM-DOS es un frontend libretro: cambiar de núcleo cuesta poco solo si el otro
también es un core libretro.  DOSBox Pure lo es (Voodoo, Windows 9x, ZIP);
DOSBox Staging, DOSBox-X y 86Box son aplicaciones SDL/Qt: port nuevo.  86Box
además es emulación de bajo nivel: pide BIOS, DOS instalado en imagen de disco
y mucha más CPU (su FAQ: ~700 puntos mono-hilo para un 486DX2/66).
Recomendación dada: seguir con dosbox-core.

IDEA PARA EL FUTURO (usuario, 12-nov): un proyecto aparte, el mismo frontend
(Circle + libretro) con DOSBox Pure como núcleo, para probar cómo va.  Si se
empezara de cero, sería la elección: un core libretro que lo trae casi todo
dentro (sin el SDL falso, SDL_net, FluidSynth ni Munt externos), con Voodoo por
software, juegos desde ZIP, lanzador y apoyo para Windows 9x, y la misma
velocidad que DOSBox.  Sin probar en bare-metal: lo incierto es su dynarec
ARM64 y sus hilos en Circle (lo que más costó con dosbox-core), y su menú
propio, que habría que apagar o rodear.  ESTE proyecto sigue con dosbox-core.  Dato útil: el código de Voodoo
YA está en third_party/dosbox-core/src/hardware/voodoo*.cpp, excluido en el
Makefile (WITH_VOODOO=0, "OpenGL"): mirar si su ruta por software compila
(punto 23).

## Upstream (mmoroca) desde nuestra base v0.78 (mirado el 13-nov)

Dos commits: 444e70d (quita un script local) y 4301875 = v0.80
("2026-11-11.80"): MIDI General MIDI con TinySoundFont (tsf.h, solo cabecera)
dentro de midi_stub.cpp; lector de SoundFont rápido (búfer propio de 64 KB
alineado a 64, _IONBF, reintento de bloques con EIO: 9863 ms -> 3836 ms con
31 MB); guarda de memoria antes de cargar (Circle hace panic sin memoria, no
devuelve NULL); cabecera del arranque en una caja con glifos CP437 y columna
que se desplaza (bare_video.cpp); setup.sh genera circle/memory.h; READMEs y
dosbox.conf documentan [midi]; pruebas check-sf2reader y status_test.
Choca con lo nuestro: nuestro MIDI es FluidSynth + Munt en el núcleo 1
(midi_stub.cpp, bare_midi.cpp), y bare_video.cpp, Makefile, READMEs,
dosbox.conf, bare_env.h y bare_sysinfo.cpp también los hemos cambiado.
Aprovechable: su forma de leer el SoundFont rápido y con reintentos, y la
guarda de memoria (nuestro FluidSynth carga con fopen/fread de newlib).
HECHO (13-nov, pedido): lector rápido en las cinco funciones de fichero que
usa FluidSynth (bare_midi.cpp: bloque propio de 64 KB alineado a 64, _IONBF,
reintento en trozos de 4 KB), y la guarda de memoria con HEAP_LOW (el montón
de malloc; upstream usa HEAP_ANY, que en Pi 4/5 suma memoria que malloc no
usa).  Probado en el PC: lectura exacta byte a byte (32 MB, 358 lecturas
variadas, saltos, final), guarda que rechaza con 4 MB, carga y suena.  Sin
probar: el camino de reintento (no se puede provocar un EIO en el PC).

**Upstream .82 (eee8b39, 13-nov) - TRAÍDO el 14-nov (pedido: "todo como dices").**
Parches 0001-0003 (lectura contigua de .ISO/.IMG, COPY con búfer de 60 KB) y
0004 (espacio libre real en C:) tal cual en patches/dosbox-core/; aplican
limpios con los nuestros, en orden y en reverso.  core-patch en el Makefile:
los parches se aplican en cada compilación, no sólo en fetch (idempotente;
"make deps" y "make check-rev" dicen cuántos están).  Watchdog a 10 s y
"HOST: one core call took N ms" a partir de 250 ms (kernel.cpp).  Espacio
libre: bare_space.h + su prueba en storage_test; bare_storage_dos_space va en
nuestro bare_cardfree.cpp (no su bare_freespace.cpp) con TOPE de 2 GiB
(BareCapDosSpace: instaladores con cuentas de 32 bits con signo); sd/dosbox.conf
"MOUNT C /dos" sin -freesize (las tarjetas ya instaladas conservan su
dosbox.conf protegido hasta que lo cambie el usuario).  READMEs: notas en
dosbox.conf y en el panel (gap/clip/LENTO).  Sin traer: su número de versión
y sus READMEs completos.

## Notas técnicas

- Compilar: `export PATH=$PWD/opt/arm-gnu-toolchain-15.2.rel1-x86_64-aarch64-none-elf/bin:$PATH; make -j2 RASPPI=4`.
  Con cambios en `bare_env.h` o en el Makefile se recompila casi todo (~15 min).
- Pruebas en el PC: `make check-host` (o las sueltas: check-menu, check-conf,
  check-bootconf, check-platform, check-kernel...).
- `bare_net.cpp`, `bare_sdlnet.cpp`, `bare_web.cpp` no compilan con los
  sustitutos del PC (cabeceras de red de Circle): se listan en check-symbols
  como definidos en otra parte; solo los comprueba la compilación cruzada.
