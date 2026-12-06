//
// bare_logtee.h
//
// BM-DOS - deferred RAM-buffered log file writer behind CLogger.
//
// by @mmoroca & arena.ai 2026  -  https://arena.ai
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Why flushing MUST be deferred (not called from Write()):
//
//   Circle's SD driver (addon/SDCard/emmc.cpp) calls CLogger::Write() from
//   inside an active SD transfer whenever it logs a retry/timeout.  If the
//   logger target calls fwrite()/fflush() synchronously inside Write(), it
//   re-enters FatFs and CEMMCDevice while a SoundFont or DOS file read is in
//   flight — which corrupted sector 19 (offset 9728) of SD:/dosbox.log with
//   16-bit PCM samples from CREATIVE_8MBGM.SF2 on the .83 board run.
//
//   Therefore Write() ONLY copies bytes into an in-RAM buffer and NEVER calls
//   the file sink.  Actual I/O runs exclusively from Tick() / FlushNow(),
//   invoked by CKernel at safe points outside any FatFs/EMMC call.
//
// Nothing here depends on Circle or FatFs, so `make check-logtee` verifies
// every invariant (including "Write() never touches the sink") on the host.
//
#ifndef BM_DOS_BARE_LOGTEE_H
#define BM_DOS_BARE_LOGTEE_H

#include <circle/types.h>

#include <cstddef>

/// \brief Abstract file sink so host tests can capture writes without FatFs.
class TBareLogFileSink
{
public:
	virtual int Write (const void *pBuffer, size_t nCount) = 0;

	virtual ~TBareLogFileSink (void) {}
};

/// \brief Maximum age (in milliseconds) before Tick() flushes pending bytes.
#define BARE_LOG_FLUSH_MS	2000

/// \brief In-RAM buffer capacity (16 KiB holds an entire boot between flushes).
#define BARE_LOG_BUFFER_SIZE	16384

/// \brief Deferred buffered writer that never performs I/O inside Write().
class CBareLogFile
{
public:
	/// \param pFile Destination sink, or nullptr when file logging is disabled.
	explicit CBareLogFile (TBareLogFileSink *pFile);
	~CBareLogFile (void);

	/// \brief Copy bytes into the in-RAM buffer.  NEVER calls the sink.
	void Write (const void *pBuffer, size_t nCount);

	/// \brief Called by CKernel at safe points (between frames) to flush when
	///        either the 3/4 fill threshold or BARE_LOG_FLUSH_MS is reached.
	void Tick (u32 nNowMillis);

	/// \brief Flush any buffered bytes immediately (safe boot milestones / shutdown).
	void FlushNow (void);

	/// \brief Drop pending RAM bytes without writing them (used when Setup
	///        disables logging and deletes the new boot's log file).
	void Discard (void);

	/// \return Number of write calls dropped because the buffer filled or the sink failed.
	unsigned GetLinesLost (void) const { return m_nLinesLost; }

	/// \return FALSE once the sink has returned an error or short write.
	boolean IsFileHealthy (void) const { return m_bFileHealthy; }

	/// \return Number of bytes currently buffered and not yet written to the sink.
	size_t GetPending (void) const { return m_nUsed; }

private:
	void Flush (void);

	TBareLogFileSink *m_pFile;

	u8 m_Buffer[BARE_LOG_BUFFER_SIZE];
	size_t m_nUsed;

	u32 m_nLastFlushMillis;
	boolean m_bTimerArmed;

	unsigned m_nLinesLost;
	boolean m_bFileHealthy;
	boolean m_bFlushing;
};

#endif
