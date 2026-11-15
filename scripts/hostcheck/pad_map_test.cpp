// pad_map_test.cpp - what each button of a USB gamepad is to DOS (pad_map.h).
//
// BM-DOS (fork de Shaeon).  On the host: no Circle, no libretro.h.
#include "pad_map.h"

#include <cstdio>
#include <cstring>

using namespace barepad;

static unsigned s_nFailures = 0;

static void Expect (bool bOk, const char *pText)
{
	printf ("  %s  %s\n", bOk ? "ok   " : "FALLO", pText);
	if (!bOk)
	{
		s_nFailures++;
	}
}

int main (void)
{
	printf ("pad_map.h\n");

	TConfig C = Defaults ();
	Expect (C.Type == Type2Axis, "por defecto: joystick de 2 ejes y 2 botones");
	Expect (C.DosButton[0] == BtnA && C.DosButton[1] == BtnB,
		"por defecto: el botón de abajo es el 1 y el de la derecha el 2");
	Expect (C.nStartKey == 13 && C.nSelectKey == 27, "por defecto: Start = Intro, Select = Esc");

	// Buttons
	Expect (RetroBits (CircleA, C) == (1u << RetroB),
		"A (abajo) enciende el bit B de libretro, que el core lee como botón 1");
	Expect (RetroBits (CircleB, C) == (1u << RetroA), "B (derecha) es el botón 2");
	Expect (RetroBits (CircleX, C) == 0, "con 2 ejes, X no es nada (no hay botón 3)");
	{
		TConfig C4 = C;
		C4.Type = Type4Axis;
		Expect (RetroBits (CircleX, C4) == (1u << RetroY), "con 4 ejes, X es el botón 3 (bit Y)");
		Expect (RetroBits (CircleY, C4) == (1u << RetroX), "y Y el botón 4 (bit X)");
	}
	Expect (RetroBits (CircleLB | CircleRT, C) == ((1u << RetroL) | (1u << RetroR2)),
		"los hombros que no son botón de DOS conservan su bit (clics del ratón del core)");
	Expect (RetroBits (CircleStart | CircleSelect, C) == ((1u << RetroStart) | (1u << RetroSelect)),
		"Start y Select llegan como tales (el core los convierte en teclas)");
	Expect (RetroBits (CircleUp | CircleLeft, C) == 0, "la cruceta no sale como bits");
	{
		TConfig R = C;
		Expect (Apply (&R, "joy_button1", "rb"), "joy_button1 = rb se acepta");
		Expect (RetroBits (CircleRB, R) == (1u << RetroB), "y RB pasa a ser el botón 1");
		Expect (RetroBits (CircleA, R) == 0, "y A ya no es nada");
		Expect (Apply (&R, "joy_button2", "rb"), "el mismo botón en dos sitios se acepta");
		Expect (RetroBits (CircleRB, R) == ((1u << RetroB) | (1u << RetroA)),
			"y pulsa los dos botones de DOS");
		Expect (Apply (&R, "joy_button2", "none"), "joy_button2 = none se acepta");
		Expect (RetroBits (CircleB, R) == 0, "un botón de DOS sin asignar no lo pulsa nadie");
	}

	// Stick and d-pad
	Expect (StickX (0, CircleLeft) == -32768 && StickX (0, CircleRight) == 32767,
		"la cruceta da el tope del eje X con el stick quieto");
	Expect (StickY (0, CircleUp) == -32768 && StickY (0, CircleDown) == 32767, "y del eje Y");
	Expect (StickX (12000, CircleLeft) == 12000, "el stick movido manda sobre la cruceta");
	Expect (StickY (0, 0) == 0, "nada pulsado: centro");

	// Parsing
	{
		TConfig P = C;
		Expect (Apply (&P, "joystick", "4axis") && P.Type == Type4Axis, "joystick = 4axis");
		Expect (Apply (&P, "joystick", "none") && P.Type == TypeNone, "joystick = none");
		Expect (!Apply (&P, "joystick", "fcs") && P.Type == TypeNone,
			"joystick = fcs no se acepta y no cambia nada");
		Expect (Apply (&P, "joy_start", "space") && P.nStartKey == 32, "joy_start = space");
		Expect (Apply (&P, "joy_select", "none") && P.nSelectKey == 0, "joy_select = none");
		Expect (!Apply (&P, "joy_select", "Esc"), "los nombres van en minúsculas");
		Expect (!Apply (&P, "joy_button5", "a"), "no hay botón 5");
		Expect (!Apply (&P, "joy_button", "a"), "ni botón sin número");
		Expect (!Apply (&P, "mouse_speed", "100"), "lo que no es del mando no es suyo");
	}

	// The core's options
	{
		char Buffer[16];
		TConfig O = C;
		const char *p = CoreOption ("joystick_force_2axis", O, Buffer, sizeof Buffer);
		Expect (p != nullptr && strcmp (p, "true") == 0, "2 ejes: joystick_force_2axis = true");
		O.Type = Type4Axis;
		p = CoreOption ("joystick_force_2axis", O, Buffer, sizeof Buffer);
		Expect (p != nullptr && strcmp (p, "false") == 0, "4 ejes: joystick_force_2axis = false");
		p = CoreOption ("pad0_map_start", O, Buffer, sizeof Buffer);
		Expect (p != nullptr && strcmp (p, "13") == 0, "pad0_map_start = \"13\" (RETROK_RETURN)");
		p = CoreOption ("pad1_map_select", O, Buffer, sizeof Buffer);
		Expect (p != nullptr && strcmp (p, "27") == 0, "pad1_map_select = \"27\" (RETROK_ESCAPE)");
		O.nStartKey = 282;
		p = CoreOption ("pad0_map_start", O, Buffer, sizeof Buffer);
		Expect (p != nullptr && strcmp (p, "282") == 0, "F1 = \"282\"");
		O.nSelectKey = 0;
		p = CoreOption ("pad0_map_select", O, Buffer, sizeof Buffer);
		Expect (p != nullptr && strcmp (p, "0") == 0, "ninguna = \"0\" (RETROK_UNKNOWN)");
		p = CoreOption ("vkbd_enabled", O, Buffer, sizeof Buffer);
		Expect (p != nullptr && strcmp (p, "false") == 0, "el teclado en pantalla del core, apagado");
		Expect (CoreOption ("cpu_cycles", O, Buffer, sizeof Buffer) == nullptr,
			"las demás opciones no son del mando");
	}

	// The names are what the menu writes
	{
		for (unsigned i = 0; i < KeyCount; i++)
		{
			unsigned n = 999;
			if (!ParseKey (Keys[i].pName, &n) || n != Keys[i].nRetroKey)
			{
				Expect (false, Keys[i].pName);
			}
		}
		Expect (true, "cada tecla de la tabla se lee con su número");
	}

	printf ("\n%u fallos\n", s_nFailures);
	return s_nFailures != 0 ? 1 : 0;
}
