//
// pad_map.h - what each button of a USB gamepad is to DOS.
//
// BM-DOS (fork de Shaeon, 15-nov).  Header only, with no Circle and no
// libretro.h in it, so that scripts/hostcheck/pad_map_test.cpp can run it on
// the host; bare_input.cpp checks with static_asserts that the bit numbers
// written here are still Circle's and libretro's.
//
// ---------------------------------------------------------------------------
// The picture
// ---------------------------------------------------------------------------
//
// A USB pad arrives from Circle as a mask of TGamePadButton bits (usbgamepad.h)
// and two sticks.  DOSBox-core reads it back as a libretro *joystick* (an
// analogue device, RETRO_DEVICE_JOYSTICK in libretro.cpp): the left stick is
// the DOS stick, the right stick the second pair of axes of a 4-axis joystick
// (or the mouse, in 2-axis mode), and four bits of the libretro pad are the
// four DOS buttons - B is button 1, A button 2, Y button 3 and X button 4, in
// the core's own table (libretro_input.cpp, add4Buttons).
//
// So "which pad button is DOS button 1" is decided here, in the frontend, by
// choosing which Circle bit lights libretro's B.  The d-pad is not a set of
// bits at all on the way out: it is folded into the left stick at full
// deflection, which is what a DOS joystick reads as "all the way over" (and it
// keeps the core from also moving the mouse with it, which it does with the
// d-pad bits of a 4-axis joystick).
//
// Start and Select become keys (the core's pad0_map_start / _select options,
// answered by the frontend): Intro and Esc unless boot.conf says otherwise.
//
// With a 2-axis joystick, buttons 3 and 4 also press 1 and 2 (12-dic, from
// upstream .105): there is no button 3 or 4 for them to be, and on a USB SNES
// pad, whose makers do not agree on which face button is which, any of the
// four then fires.  With 4 axes the shoulders and triggers that are not DOS
// buttons send nothing: the core would turn them into mouse clicks.
//
// Generic pads.  Circle names the buttons (A, Start, the d-pad...) only for the
// pads it knows - Xbox, PlayStation, Switch Pro, 8BitDo.  Any other HID pad
// (CUSBGamePadStandardDevice) gives its buttons raw, from bit 0, and its d-pad
// on the first two axes or as a hat.  FromGeneric() turns those into the named
// bits, so everything below and the whole configuration work the same for
// both kinds; HatBits() turns a hat into d-pad bits.
//
// Names are the positions on an Xbox or PlayStation pad, which is also how
// Circle names them: A = Cross = the bottom one, B = Circle = the right one,
// X = Square = the left one, Y = Triangle = the top one.
//
// ---------------------------------------------------------------------------

#ifndef _bare_pad_map_h
#define _bare_pad_map_h

#include <string.h>

namespace barepad
{

/// One physical button of the pad, as boot.conf and the menu name it.
enum TButton : unsigned
{
	BtnNone = 0,
	BtnA,		// bottom   (A, Cross)
	BtnB,		// right    (B, Circle)
	BtnX,		// left     (X, Square)
	BtnY,		// top      (Y, Triangle)
	BtnLB,		// L1
	BtnRB,		// R1
	BtnLT,		// L2
	BtnRT,		// R2
	BtnL3,		// left stick pressed
	BtnR3,		// right stick pressed
	BtnCount
};

/// boot.conf's spelling of each button, in TButton order.
constexpr const char *ButtonNames[BtnCount] =
{
	"none", "a", "b", "x", "y", "lb", "rb", "lt", "rt", "l3", "r3"
};

// Circle's TGamePadButton bits (circle/usb/usbgamepad.h).  Copied as numbers so
// that this header needs no Circle; bare_input.cpp asserts they still agree.
constexpr unsigned CircleGuide  = 1u << 0;
constexpr unsigned CircleLT     = 1u << 3;
constexpr unsigned CircleRT     = 1u << 4;
constexpr unsigned CircleLB     = 1u << 5;
constexpr unsigned CircleRB     = 1u << 6;
constexpr unsigned CircleY      = 1u << 7;
constexpr unsigned CircleB      = 1u << 8;
constexpr unsigned CircleA      = 1u << 9;
constexpr unsigned CircleX      = 1u << 10;
constexpr unsigned CircleSelect = 1u << 11;
constexpr unsigned CircleL3     = 1u << 12;
constexpr unsigned CircleR3     = 1u << 13;
constexpr unsigned CircleStart  = 1u << 14;
constexpr unsigned CircleUp     = 1u << 15;
constexpr unsigned CircleRight  = 1u << 16;
constexpr unsigned CircleDown   = 1u << 17;
constexpr unsigned CircleLeft   = 1u << 18;

/// The d-pad bits together.
constexpr unsigned CircleDpad = CircleUp | CircleRight | CircleDown | CircleLeft;

/// The Circle bit of each TButton.
constexpr unsigned CircleBit[BtnCount] =
{
	0, CircleA, CircleB, CircleX, CircleY,
	CircleLB, CircleRB, CircleLT, CircleRT, CircleL3, CircleR3
};

// libretro's RETRO_DEVICE_ID_JOYPAD_* numbers (libretro.h).  Same deal.
constexpr unsigned RetroB = 0, RetroY = 1, RetroSelect = 2, RetroStart = 3,
		   RetroUp = 4, RetroDown = 5, RetroLeft = 6, RetroRight = 7,
		   RetroA = 8, RetroX = 9, RetroL = 10, RetroR = 11,
		   RetroL2 = 12, RetroR2 = 13, RetroL3 = 14, RetroR3 = 15;

/// The libretro bit that is DOS button 1..4 inside dosbox-core.
constexpr unsigned DosButtonRetroBit[4] = { RetroB, RetroA, RetroY, RetroX };

/// The libretro bit a TButton stands for when it is NOT one of the four DOS
/// buttons: the shoulders and triggers keep their own bits, which the core uses
/// for its emulated mouse's clicks.  The face buttons have none: a face button
/// that is not a DOS button does nothing, rather than turning up as another.
constexpr int OwnRetroBit[BtnCount] =
{
	-1, -1, -1, -1, -1,
	static_cast<int> (RetroL), static_cast<int> (RetroR),
	static_cast<int> (RetroL2), static_cast<int> (RetroR2),
	static_cast<int> (RetroL3), static_cast<int> (RetroR3)
};

/// The joystick DOS sees.
enum TType : unsigned
{
	TypeNone = 0,	// no joystick at all: the pad is not announced to the core
	Type2Axis,	// 2 axes, 2 buttons: what almost every DOS game reads
	Type4Axis,	// 4 axes, 4 buttons: two sticks (flight sims, some shooters)
	TypeCount
};

constexpr const char *TypeNames[TypeCount] = { "none", "2axis", "4axis" };

/// A key a button can press: boot.conf's name and libretro's RETROK_* number.
struct TKey
{
	const char *pName;
	unsigned nRetroKey;
};

/// The keys Start and Select can be.  0 is "none".  RETROK_* numbers.
constexpr TKey Keys[] =
{
	{ "none",  0 },
	{ "enter", 13 },	// RETROK_RETURN
	{ "esc",   27 },	// RETROK_ESCAPE
	{ "space", 32 },	// RETROK_SPACE
	{ "tab",   9 },		// RETROK_TAB
	{ "f1",    282 },	// RETROK_F1
	{ "ctrl",  306 },	// RETROK_LCTRL
	{ "alt",   308 },	// RETROK_LALT
	{ "shift", 304 },	// RETROK_LSHIFT
	{ "p",     112 },	// RETROK_p (pause in many games)
	{ "y",     121 },	// RETROK_y
	{ "n",     110 },	// RETROK_n
};
constexpr unsigned KeyCount = sizeof Keys / sizeof Keys[0];

/// Everything boot.conf says about the pads.  Both pads share it.
struct TConfig
{
	TType Type;
	TButton DosButton[4];	///< which pad button is DOS button 1..4
	unsigned nStartKey;	///< RETROK_*, 0 for none
	unsigned nSelectKey;
};

/// The defaults: a 2-axis, 2-button joystick with the bottom button as button
/// 1 and the right one as button 2 (then left and top for 3 and 4), Start is
/// Intro and Select is Esc - the two keys every DOS menu understands.
inline TConfig Defaults (void)
{
	TConfig Config {};
	Config.Type = Type2Axis;
	Config.DosButton[0] = BtnA;
	Config.DosButton[1] = BtnB;
	Config.DosButton[2] = BtnX;
	Config.DosButton[3] = BtnY;
	Config.nStartKey = 13;
	Config.nSelectKey = 27;
	return Config;
}

inline bool ParseButton (const char *pText, TButton *pButton)
{
	if (pText == nullptr || pButton == nullptr)
	{
		return false;
	}
	for (unsigned i = 0; i < BtnCount; i++)
	{
		if (strcmp (pText, ButtonNames[i]) == 0)
		{
			*pButton = static_cast<TButton> (i);
			return true;
		}
	}
	return false;
}

inline bool ParseType (const char *pText, TType *pType)
{
	if (pText == nullptr || pType == nullptr)
	{
		return false;
	}
	for (unsigned i = 0; i < TypeCount; i++)
	{
		if (strcmp (pText, TypeNames[i]) == 0)
		{
			*pType = static_cast<TType> (i);
			return true;
		}
	}
	return false;
}

inline bool ParseKey (const char *pText, unsigned *pRetroKey)
{
	if (pText == nullptr || pRetroKey == nullptr)
	{
		return false;
	}
	for (unsigned i = 0; i < KeyCount; i++)
	{
		if (strcmp (pText, Keys[i].pName) == 0)
		{
			*pRetroKey = Keys[i].nRetroKey;
			return true;
		}
	}
	return false;
}

/// One boot.conf line about the pads (or one choice from the menu, which
/// writes the same keys): joystick, joy_button1..4, joy_start, joy_select.
/// FALSE if the key is not one of these or the value is not valid; the config
/// is left as it was then.
inline bool Apply (TConfig *pConfig, const char *pKey, const char *pValue)
{
	if (pConfig == nullptr || pKey == nullptr || pValue == nullptr)
	{
		return false;
	}
	if (strcmp (pKey, "joystick") == 0)
	{
		return ParseType (pValue, &pConfig->Type);
	}
	if (strncmp (pKey, "joy_button", 10) == 0 && pKey[10] >= '1' && pKey[10] <= '4'
	    && pKey[11] == '\0')
	{
		return ParseButton (pValue, &pConfig->DosButton[pKey[10] - '1']);
	}
	if (strcmp (pKey, "joy_start") == 0)
	{
		return ParseKey (pValue, &pConfig->nStartKey);
	}
	if (strcmp (pKey, "joy_select") == 0)
	{
		return ParseKey (pValue, &pConfig->nSelectKey);
	}
	return false;
}

/// A standard 8-way HID hat (0 = up, then clockwise to 7 = up-left; anything
/// else, the "null" position, is centred) as Circle's d-pad bits.
inline unsigned HatBits (int nHat)
{
	switch (nHat)
	{
	case 0: return CircleUp;
	case 1: return CircleUp | CircleRight;
	case 2: return CircleRight;
	case 3: return CircleRight | CircleDown;
	case 4: return CircleDown;
	case 5: return CircleDown | CircleLeft;
	case 6: return CircleLeft;
	case 7: return CircleLeft | CircleUp;
	default: return 0;
	}
}

/// The raw buttons of a pad Circle does not know (bit 0 = HID button 1), as
/// Circle's named bits.  The first six are the face buttons and shoulders in
/// the order nearly every pad reports them; where Select and Start are depends
/// on how many buttons there are - the same layouts SDL's controller database
/// lists for the common USB SNES pads:
///   8 buttons (iBuffalo and the like): 6 Select, 7 Start
///   more (DragonRise "USB Gamepad", PC pads): 6 LT, 7 RT, 8 Select, 9 Start,
///   10 L3, 11 R3
/// A pad that does it differently is put right with joy_button1..4.
inline unsigned FromGeneric (unsigned nRaw, unsigned nButtons)
{
	static constexpr unsigned First[6] =
	{
		CircleA, CircleB, CircleX, CircleY, CircleLB, CircleRB
	};
	static constexpr unsigned Eight[2] = { CircleSelect, CircleStart };
	static constexpr unsigned More[6] =
	{
		CircleLT, CircleRT, CircleSelect, CircleStart, CircleL3, CircleR3
	};

	unsigned nBits = 0;
	for (unsigned i = 0; i < 6; i++)
	{
		if (nRaw & (1u << i))
		{
			nBits |= First[i];
		}
	}
	if (nButtons <= 8)
	{
		for (unsigned i = 0; i < 2; i++)
		{
			if (nRaw & (1u << (6 + i)))
			{
				nBits |= Eight[i];
			}
		}
	}
	else
	{
		for (unsigned i = 0; i < 6; i++)
		{
			if (nRaw & (1u << (6 + i)))
			{
				nBits |= More[i];
			}
		}
	}
	return nBits;
}

/// One report of a pad as Circle's named bits: as it came for a pad Circle
/// knows, through FromGeneric() for any other; and a hat, if the pad has one,
/// as the d-pad when the d-pad bits say nothing.
inline unsigned Normalize (bool bKnown, unsigned nButtons, unsigned nRaw, int nHats, int nHat0)
{
	unsigned nBits = bKnown ? nRaw : FromGeneric (nRaw, nButtons);
	if (nHats > 0 && (nBits & CircleDpad) == 0)
	{
		nBits |= HatBits (nHat0);
	}
	return nBits;
}

/// Circle's button mask -> libretro's pad bits, as dosbox-core will read them.
/// The d-pad is not in the result: see DpadX/DpadY.
inline unsigned RetroBits (unsigned nCircle, const TConfig &Config)
{
	unsigned nBits = 0;
	bool bUsed[BtnCount] = {};

	const unsigned nDosButtons = Config.Type == Type4Axis ? 4 : 2;
	for (unsigned i = 0; i < nDosButtons; i++)
	{
		const TButton Button = Config.DosButton[i];
		if (Button == BtnNone || Button >= BtnCount)
		{
			continue;
		}
		bUsed[Button] = true;
		if (nCircle & CircleBit[Button])
		{
			nBits |= 1u << DosButtonRetroBit[i];
		}
	}

	// 2 axes: buttons 3 and 4 press 1 and 2 as well (see the top of the file).
	if (Config.Type != Type4Axis)
	{
		for (unsigned i = 2; i < 4; i++)
		{
			const TButton Button = Config.DosButton[i];
			if (Button == BtnNone || Button >= BtnCount)
			{
				continue;
			}
			bUsed[Button] = true;
			if (nCircle & CircleBit[Button])
			{
				nBits |= 1u << DosButtonRetroBit[i - 2];
			}
		}
	}

	// The shoulders and triggers keep their own bits - the clicks of the
	// core's emulated mouse - but only with 2 axes, where the right stick is
	// that mouse.  With 4 axes the right stick is the joystick's second pair
	// of axes, and a click from a shoulder would only get in the way.
	if (Config.Type != Type4Axis)
	{
		for (unsigned b = BtnLB; b < BtnCount; b++)
		{
			if (!bUsed[b] && OwnRetroBit[b] >= 0 && (nCircle & CircleBit[b]))
			{
				nBits |= 1u << static_cast<unsigned> (OwnRetroBit[b]);
			}
		}
	}

	if (nCircle & CircleStart)
	{
		nBits |= 1u << RetroStart;
	}
	if (nCircle & CircleSelect)
	{
		nBits |= 1u << RetroSelect;
	}

	return nBits;
}

/// The left stick, with the d-pad folded in: the stick wins when it is moved
/// (it is the finer of the two), and the d-pad gives full deflection when the
/// stick is at rest.  -32768..32767, libretro's units.
inline int StickX (int nStick, unsigned nCircle)
{
	if (nStick != 0)
	{
		return nStick;
	}
	if (nCircle & CircleLeft)
	{
		return -32768;
	}
	if (nCircle & CircleRight)
	{
		return 32767;
	}
	return 0;
}

inline int StickY (int nStick, unsigned nCircle)
{
	if (nStick != 0)
	{
		return nStick;
	}
	if (nCircle & CircleUp)
	{
		return -32768;
	}
	if (nCircle & CircleDown)
	{
		return 32767;
	}
	return 0;
}

/// The core's own options this frontend answers for the pads, or nullptr when
/// the option is not one of them.  pBuffer holds the number as text (the core
/// matches option values as strings: ints as "13", bools as "true").
inline const char *CoreOption (const char *pKey, const TConfig &Config, char *pBuffer,
			       unsigned nBufferSize)
{
	if (pKey == nullptr || pBuffer == nullptr || nBufferSize < 8)
	{
		return nullptr;
	}

	// One pad: 2 or 4 axes as chosen.  (Two pads are always 2 axes each in
	// the core, whatever this says.)
	if (strcmp (pKey, "joystick_force_2axis") == 0)
	{
		return Config.Type == Type4Axis ? "false" : "true";
	}

	// The core's on-screen keyboard is toggled by Select when it is on, on top
	// of whatever key Select is mapped to: off, so Select is only its key.
	if (strcmp (pKey, "vkbd_enabled") == 0)
	{
		return "false";
	}

	unsigned nKey;
	if (strcmp (pKey, "pad0_map_start") == 0 || strcmp (pKey, "pad1_map_start") == 0)
	{
		nKey = Config.nStartKey;
	}
	else if (strcmp (pKey, "pad0_map_select") == 0 || strcmp (pKey, "pad1_map_select") == 0)
	{
		nKey = Config.nSelectKey;
	}
	else
	{
		return nullptr;
	}

	// The number as text, without snprintf (this header stays freestanding).
	char Digits[8];
	unsigned n = 0;
	do
	{
		Digits[n++] = static_cast<char> ('0' + nKey % 10);
		nKey /= 10;
	}
	while (nKey != 0 && n < sizeof Digits);
	for (unsigned i = 0; i < n; i++)
	{
		pBuffer[i] = Digits[n - 1 - i];
	}
	pBuffer[n] = '\0';
	return pBuffer;
}

} // namespace barepad

#endif
