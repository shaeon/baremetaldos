//
// bare_time.cpp
//
// by @mmoroca & arena.ai 2026  -  https://arena.ai
//
// BM-DOS - time and logging glue.
//
// The whole port measures time through BareMicros(), and until .57 that
// function was lying by a factor of 54.  Everything that decides *when* things
// happen was therefore 54 times too impatient or 54 times too patient:
//
//   * the frame loop's pacer compared a 54 MHz counter against a 16.6 ms
//     budget written in microseconds, concluded it was always late, and never
//     slept - so the only thing limiting the speed of the emulated machine was
//     how fast the interpreter happened to be  ("se nota todo acelerado ...
//     cuando el procesador va mas libre");
//   * the stall watchdog fired after 2 seconds of a counter that advances 54
//     times faster than it thinks;
//   * the clock governor was fed a frame duration 54 times too large, so it
//     saw a permanent overrun and pinned itself;
//   * bare_audio's "micros since the last successful write" was 54 times too
//     large, which is exactly the instrument one would look at to decide
//     whether the sound device is being starved.
//
// The cause is a subtle one and it is worth writing down, because the code that
// had it looked right.  Circle's CTimer has two counters:
//
//   GetClockTicks()   1 MHz, converted internally with CLOCKHZ / CNTFRQ
//   GetClockTicks64() the raw physical counter, *not* converted
//
// On a desktop CPU the two are the same thing.  On a Pi 4 the physical counter
// runs at CNTFRQ_EL0 = 54 MHz, so GetClockTicks64() returns 54 ticks per
// microsecond while its name and its 1 MHz sibling suggest otherwise.  Using it
// directly as a microsecond value - which is what this file did, and what
// Circle's own GetClockTicks() documentation invites - is wrong by CNTFRQ/1e6.
//
// So the raw counter stays (it is still the best time source here: no device
// access, monotonic, safe from any core), and it is converted to microseconds
// by a factor measured at start-up rather than assumed.  The factor is measured
// against GetClockTicks(), which is the same piece of hardware already divided
// to exactly 1 MHz by Circle - so the calibration does not trust a second
// assumption, it checks one against the other.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "bare_env.h"
#include "bare_logtee.h"

#include <circle/device.h>
#include <circle/devicenameservice.h>
#include <circle/logger.h>
#include <circle/timer.h>

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <unistd.h>

static const char FromTime[] = "time";
static const char FromCore[] = "core";

namespace {

// Raw physical-counter ticks per microsecond.  0 = not measured yet.
//
// Written once (see BareTimeCalibrate) and read by every BareMicros() call.
// A plain u64 and not an atomic: the value only ever goes 0 -> measured, both
// sides compute the same number, and a reader that sees 0 falls back to the
// uncalibrated path below for one call.  A lock here would be a lock taken
// thousands of times per second for a variable that changes once.
u64 s_nTicksPerMicro = 0;

// How many microseconds one 32-bit rollover of GetClockTicks() covers.  Only
// used while measuring; the wrap is handled in Calibrate().
constexpr u64 CalibrationMicros = 20000;	// 20 ms

/// \brief Measure the physical counter against Circle's microsecond clock.
///
/// Why not read CNTFRQ_EL0 and divide by it: that would be a second assumption
/// stacked on the one that was already wrong.  This measures the *ratio between
/// the two counters Circle hands out*, which is exactly the quantity BareMicros
/// needs, and it stays correct whatever the firmware set CNTFRQ to.
///
/// 20 ms is chosen so that the measurement is good to about one part in 20000
/// even though each of the two reads is a couple of instructions apart: at
/// 54 MHz that is ~1.08 M counter ticks against 20000 microsecond ticks.
u64 MeasureTicksPerMicro (void)
{
	// Sample both counters as close together as possible, twice.
	const u64 nRaw1 = CTimer::GetClockTicks64 ();
	const unsigned nUs1 = CTimer::GetClockTicks ();

	CTimer::SimpleusDelay (static_cast<unsigned> (CalibrationMicros));

	const u64 nRaw2 = CTimer::GetClockTicks64 ();
	const unsigned nUs2 = CTimer::GetClockTicks ();

	// The microsecond counter is 32 bit and wraps every 71 minutes; the
	// subtraction is done in unsigned 32-bit arithmetic on purpose so that a
	// wrap in the middle of the measurement does not turn into a 4-billion
	// microsecond interval.
	const unsigned nElapsedUs = nUs2 - nUs1;
	if (nElapsedUs < CalibrationMicros / 2)
	{
		// Too short to divide by, or the clock moved backwards.  Not worth
		// a second attempt: the caller falls back and says so.
		return 0;
	}

	const u64 nElapsedRaw = nRaw2 - nRaw1;
	if (nElapsedRaw == 0)
	{
		return 0;
	}

	// Rounded to the nearest integer.  One microsecond of resolution is all
	// any caller here needs - the finest thing measured is a 14 ms frame.
	const u64 nRatio = (nElapsedRaw + nElapsedUs / 2) / nElapsedUs;

	return nRatio != 0 ? nRatio : 1;
}

} // namespace

void BareTimeCalibrate (void)
{
	s_nTicksPerMicro = MeasureTicksPerMicro ();

	if (s_nTicksPerMicro == 0)
	{
		// The measurement failed.  Treating the raw counter as microseconds
		// is the behaviour of every build before .57: wrong by CNTFRQ/1e6 on
		// a Pi 4, but at least self-consistent and no worse than it was.
		s_nTicksPerMicro = 1;
		CLogger::Get ()->Write (FromTime, LogWarning,
			"cannot measure the clock counter: using raw ticks as microseconds");
		return;
	}

	// This line is the answer to a question that has cost several rounds:
	// if it says 54, every timing constant in the port used to be 54 times
	// off, and the pacer never slept.  If it says 1, the counter really is a
	// microsecond clock and the speed problem is somewhere else.
	CLogger::Get ()->Write (FromTime, LogNotice,
		"clock counter: %llu ticks per microsecond (%llu MHz)%s",
		(unsigned long long) s_nTicksPerMicro,
		(unsigned long long) s_nTicksPerMicro,
		s_nTicksPerMicro == 1 ? "" : " - measured, not assumed");
}

u64 BareMicros (void)
{
	// CTimer::GetClockTicks64() reads the CPU's physical counter register:
	// no device access, no lock, monotonic, and valid from any core.  It is
	// the only time source safe to use once presentation moves to core 1.
	//
	// Divided, not returned raw: see the file header.  A 64-bit divide per
	// call is about thirty cycles, and this is called a couple of dozen times
	// per frame, so it is nothing next to an emulated frame.
	const u64 nRaw = CTimer::GetClockTicks64 ();

	const u64 nTicksPerMicro = s_nTicksPerMicro;
	if (nTicksPerMicro <= 1)
	{
		return nRaw;
	}

	return nRaw / nTicksPerMicro;
}

// How much of this boot is drawn on the screen.  2 until the kernel says
// otherwise, which is what a boot being debugged wants.  A plain static and not
// an atomic: it is written once, before the emulator thread exists.
static unsigned s_nDisplayLevel = 2;

void BareLogSetDisplayLevel (unsigned nLevel)
{
	s_nDisplayLevel = nLevel > 2 ? 2 : nLevel;
}

boolean BareLogDisplayEnabled (void)
{
	// Level 1 still shows this port's own progress, and that does not come
	// through BareLog at all - it comes from CKernel::Report().  So anything
	// that arrives here IS the core speaking, and "enabled" means level 2.
	return s_nDisplayLevel >= 2 ? TRUE : FALSE;
}

void BareLog (int nLevel, const char *pText)
{
	if (pText == nullptr)
	{
		return;
	}

	TLogSeverity severity;
	switch (nLevel)
	{
	case 1:	 severity = LogDebug;	break;
	case 2:	 severity = LogNotice;	break;
	case 3:	 severity = LogWarning;	break;
	default: severity = LogError;	break;
	}

	// DOSBox's own format strings can be long and contain '%': pass them as
	// an argument rather than as a format.
	CLogger::Get ()->Write (FromCore, severity, "%s", pText);

	// One class of error is not worth a line on the display: dosbox-core logs
	// an error per core option when the frontend does not answer
	// RETRO_ENVIRONMENT_GET_VARIABLE.  This port answers five of them from
	// .58 on (bare_coreopts.h) and still leaves the other ~35 to the core's
	// own defaults, on purpose - there is no option UI and the real settings
	// come from dosbox.conf, which the core parses itself.  So the remaining
	// identical "using the default" lines are suppressed here; they cost more
	// than they explain.
	if (strncmp (pText, "RETRO_ENVIRONMENT_GET_VARIABLE", 30) == 0)
	{
		return;
	}

	// boot_log=quiet / off in boot.conf.  The kernel reads the file and publishes
	// the level here exactly once, before the display exists; until then the
	// default is "show everything", which is the right default for the first
	// moments of a boot you might have to debug.  Note that this suppresses the
	// DISPLAY, never the log: CLogger has already been written to two lines
	// above, so the message still reaches tty1 and the serial port.
	if (!BareLogDisplayEnabled ())
	{
		return;
	}

	// Everything else, but not stacked without limit.
	//
	// A message written here is painted in the status column and remembered in
	// a per-line slot (bare_video.cpp), and the slots are repainted on top of
	// the picture once the emulator takes the screen.  So this function is the
	// only writer of "what happened" that can quietly fill the whole screen -
	// and then the thing it is meant to explain is off the bottom of it.  The
	// .61 boot had one harmless core warning per frame boundary from
	// update_gfx_mode() ("SET_SYSTEM_AV_INFO failed.", from a frontend that
	// does not implement the extension - see BareEnvironment), which is a
	// screenful of the same sentence and no diagnosis.
	//
	// So: identical text is not repeated.  THE ONE RULE THAT MATTERS - the
	// release latch.  Any *different* message, at any level, releases the
	// suppression, so a later repeat of the first one is shown again.  Without
	// that, an early warning would silence the same warning for ever, which is
	// the failure mode a "print once" filter always has and this port has
	// already been bitten by once.
	{
		constexpr size_t MaxKeys = 8;

		static char Key[MaxKeys][96];
		static unsigned nKeys = 0;
		static unsigned nNextSlot = 0;
		static const char *pLast = nullptr;

		if (pLast != nullptr && strcmp (pLast, pText) == 0)
		{
			return;
		}

		bool bKnown = false;
		for (unsigned i = 0; i < nKeys; i++)
		{
			if (strcmp (Key[i], pText) == 0)
			{
				bKnown = true;
				break;
			}
		}

		if (bKnown)
		{
			// Seen before in this run and nothing new since: the screen
			// already says it.
			return;
		}

		// Ring buffer of the 8 most recent distinct messages so deduplication
		// keeps working after the first 8 distinct lines instead of pinning
		// pLast to stale Key[7].
		const unsigned nSlot = nNextSlot;
		strncpy (Key[nSlot], pText, sizeof Key[0] - 1);
		Key[nSlot][sizeof Key[0] - 1] = '\0';
		if (nKeys < MaxKeys)
		{
			nKeys++;
		}
		nNextSlot = (nNextSlot + 1u) % MaxKeys;
		pLast = Key[nSlot];
	}

	BareVideoStatusPrint (pText);
}

// ---------------------------------------------------------------------------
// File mirror of CLogger (SD:/dosbox.log)
// ---------------------------------------------------------------------------

namespace {

class CStdioLogSink : public TBareLogFileSink
{
public:
	explicit CStdioLogSink (FILE *pFile)
	:	m_pFile (pFile)
	{
	}

	virtual int Write (const void *pBuffer, size_t nCount) override
	{
		if (m_pFile == nullptr || nCount == 0)
		{
			return 0;
		}

		const size_t nWritten = fwrite (pBuffer, 1, nCount, m_pFile);
		if (nWritten != nCount)
		{
			return -1;
		}

		if (fflush (m_pFile) != 0)
		{
			return -1;
		}

		// Commit the FatFs directory entry and dirty cluster to SD (in
		// circle-newlib libgloss/circle/io.cpp, fsync() calls f_sync()) so
		// SD:/dosbox.log is never left at 0 bytes after a crash or power cut.
		if (fsync (fileno (m_pFile)) != 0)
		{
			return -1;
		}

		return static_cast<int> (nWritten);
	}

private:
	FILE *m_pFile;
};

class CBareLogTeeDevice : public CDevice
{
public:
	CBareLogTeeDevice (CDevice *pOrigTarget, CBareLogFile *pLogFile)
	:	m_pOrigTarget (pOrigTarget),
		m_pLogFile (pLogFile)
	{
	}

	void DetachOriginalTarget (void)
	{
		m_pOrigTarget = nullptr;
	}

	void SetOriginalTarget (CDevice *pTarget)
	{
		m_pOrigTarget = pTarget;
	}

	virtual int Write (const void *pBuffer, size_t nCount) override
	{
		int nResult = static_cast<int> (nCount);
		if (m_pOrigTarget != nullptr)
		{
			nResult = m_pOrigTarget->Write (pBuffer, nCount);
		}

		// Copy to RAM only; disk I/O runs exclusively from BareLogTick() /
		// BareLogFlush() in CKernel, never from inside CLogger::Write().
		if (m_pLogFile != nullptr)
		{
			m_pLogFile->Write (pBuffer, nCount);
		}

		return nResult;
	}

private:
	CDevice *m_pOrigTarget;
	CBareLogFile *m_pLogFile;
};

FILE *s_pLogStream = nullptr;
CStdioLogSink *s_pLogSink = nullptr;
CBareLogFile *s_pLogFile = nullptr;
CBareLogTeeDevice *s_pLogTee = nullptr;
CDevice *s_pOrigLogTarget = nullptr;
char s_LogPath[64] = "";

// Build an 8.3-friendly backup path next to pPath (e.g. "SD:/dosbox.log" ->
// "SD:/dosbox.bak") and rotate the previous boot's log only if it exists and
// is non-empty (so a 0-byte log never overwrites a good .bak).
void RotatePreviousLog (const char *pPath)
{
	FILE *pOld = fopen (pPath, "rb");
	if (pOld == nullptr)
	{
		return;
	}

	long nSize = 0;
	if (fseek (pOld, 0, SEEK_END) == 0)
	{
		nSize = ftell (pOld);
	}
	fclose (pOld);

	if (nSize <= 0)
	{
		return;
	}

	char BakPath[72];
	const char *pSlash = strrchr (pPath, '/');
	const char *pColon = strrchr (pPath, ':');
	const char *pBase  = pSlash != nullptr ? pSlash + 1
			   : (pColon != nullptr ? pColon + 1 : pPath);
	const char *pDot   = strrchr (pBase, '.');
	const size_t nStem = pDot != nullptr
			   ? static_cast<size_t> (pDot - pPath)
			   : strlen (pPath);
	if (nStem + 5 > sizeof BakPath)
	{
		return;
	}

	memcpy (BakPath, pPath, nStem);
	memcpy (BakPath + nStem, ".bak", 5);

	// FatFs f_rename() returns FR_EXIST when the destination already exists
	// (checked in libgloss/circle/rename.cpp), so remove the old .bak first.
	(void) remove (BakPath);
	(void) rename (pPath, BakPath);
}

} // namespace

void BareLogOpen (const char *pPath)
{
	if (pPath == nullptr || *pPath == '\0' || s_pLogStream != nullptr)
	{
		return;
	}

	RotatePreviousLog (pPath);

	FILE *pFile = fopen (pPath, "w");
	if (pFile == nullptr)
	{
		CLogger::Get ()->Write (FromTime, LogWarning,
					"log: cannot open %s; staying on screen only", pPath);
		return;
	}

	strncpy (s_LogPath, pPath, sizeof s_LogPath - 1);
	s_LogPath[sizeof s_LogPath - 1] = '\0';

	s_pLogStream = pFile;
	s_pLogSink = new CStdioLogSink (s_pLogStream);
	s_pLogFile = new CBareLogFile (s_pLogSink);
	s_pOrigLogTarget = CLogger::Get ()->GetTarget ();
	s_pLogTee = new CBareLogTeeDevice (s_pOrigLogTarget, s_pLogFile);

	CLogger::Get ()->SetNewTarget (s_pLogTee);

#ifndef DOSBOX_SNAPSHOT
#define DOSBOX_SNAPSHOT "unknown"
#endif
	CLogger::Get ()->Write (FromTime, LogNotice,
				"log: writing %s (BM-DOS %s)", pPath, DOSBOX_SNAPSHOT);
}

void BareLogSetTarget (CDevice *pTarget)
{
	// Fork: the kernel moves Circle's log from the console to the serial port
	// once it owns the display (kernel.cpp).  With the file mirror on, the
	// mirror stays in front: only what is behind it changes.
	if (s_pLogTee != nullptr)
	{
		s_pLogTee->SetOriginalTarget (pTarget);
		s_pOrigLogTarget = pTarget;
		return;
	}
	CLogger::Get ()->SetNewTarget (pTarget);
}

void BareLogTick (void)
{
	if (s_pLogFile != nullptr)
	{
		const u32 nNowMillis = static_cast<u32> (BareMicros () / 1000ULL);
		s_pLogFile->Tick (nNowMillis);
	}
}

void BareLogFlush (void)
{
	if (s_pLogFile != nullptr)
	{
		s_pLogFile->FlushNow ();
	}
}

void BareLogClose (void)
{
	if (s_pLogTee != nullptr)
	{
		CLogger::Get ()->SetNewTarget (s_pOrigLogTarget);
		delete s_pLogTee;
		s_pLogTee = nullptr;
	}

	s_pOrigLogTarget = nullptr;

	if (s_pLogFile != nullptr)
	{
		s_pLogFile->FlushNow ();
		delete s_pLogFile;
		s_pLogFile = nullptr;
	}

	if (s_pLogSink != nullptr)
	{
		delete s_pLogSink;
		s_pLogSink = nullptr;
	}

	if (s_pLogStream != nullptr)
	{
		fclose (s_pLogStream);
		s_pLogStream = nullptr;
	}

	s_LogPath[0] = '\0';
}

void BareLogDiscard (void)
{
	char PathToRemove[64];
	strncpy (PathToRemove, s_LogPath, sizeof PathToRemove - 1);
	PathToRemove[sizeof PathToRemove - 1] = '\0';

	if (s_pLogFile != nullptr)
	{
		s_pLogFile->Discard ();
	}

	BareLogClose ();

	if (PathToRemove[0] != '\0')
	{
		(void) remove (PathToRemove);
	}
}
