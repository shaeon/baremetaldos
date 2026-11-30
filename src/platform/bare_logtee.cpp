//
// bare_logtee.cpp
//
// BM-DOS - deferred RAM-buffered log file writer (host-testable, no Circle).
//
// by @mmoroca & arena.ai 2026  -  https://arena.ai
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "bare_logtee.h"

#include <cstring>

namespace {

// Flush once the buffer reaches 75% capacity (12 KiB of 16 KiB) during Tick().
constexpr size_t FlushThreshold = (BARE_LOG_BUFFER_SIZE * 3) / 4;

} // namespace

CBareLogFile::CBareLogFile (TBareLogFileSink *pFile)
:	m_pFile (pFile),
	m_nUsed (0),
	m_nLastFlushMillis (0),
	m_bTimerArmed (FALSE),
	m_nLinesLost (0),
	m_bFileHealthy (pFile != nullptr ? TRUE : FALSE)
{
}

CBareLogFile::~CBareLogFile (void)
{
	FlushNow ();
}

void CBareLogFile::Flush (void)
{
	if (m_pFile == nullptr || !m_bFileHealthy || m_nUsed == 0)
	{
		return;
	}

	const int nWritten = m_pFile->Write (m_Buffer, m_nUsed);
	if (nWritten < 0 || static_cast<size_t> (nWritten) != m_nUsed)
	{
		// Stop touching a failing card: never retry on every tick or stall
		// emulation waiting on an I/O error that already happened.
		m_bFileHealthy = FALSE;
		m_nUsed = 0;
		return;
	}

	m_nUsed = 0;
}

void CBareLogFile::FlushNow (void)
{
	Flush ();
}

void CBareLogFile::Write (const void *pBuffer, size_t nCount)
{
	if (pBuffer == nullptr || nCount == 0 || m_pFile == nullptr)
	{
		return;
	}

	if (!m_bFileHealthy)
	{
		m_nLinesLost++;
		return;
	}

	// Never touch m_pFile here: CLogger::Write() can be invoked from inside
	// CEMMCDevice / FatFs during an active SD transfer.  If the RAM buffer is
	// full before the next safe Tick()/FlushNow(), drop cleanly and count it.
	const size_t nSpace = sizeof m_Buffer - m_nUsed;
	if (nCount > nSpace)
	{
		m_nLinesLost++;
		return;
	}

	memcpy (m_Buffer + m_nUsed, pBuffer, nCount);
	m_nUsed += nCount;
}

void CBareLogFile::Tick (u32 nNowMillis)
{
	if (m_pFile == nullptr || !m_bFileHealthy || m_nUsed == 0)
	{
		return;
	}

	if (!m_bTimerArmed)
	{
		m_nLastFlushMillis = nNowMillis;
		m_bTimerArmed = TRUE;
	}

	const u32 nElapsed = nNowMillis - m_nLastFlushMillis;
	if (m_nUsed >= FlushThreshold || nElapsed >= BARE_LOG_FLUSH_MS)
	{
		Flush ();
		m_nLastFlushMillis = nNowMillis;
	}
}
