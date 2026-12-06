//
// logtee_test.cpp - host tests for deferred CBareLogFile (src/platform/bare_logtee.cpp)
//
//   make check-logtee
//
#include <cstdio>
#include <cstring>
#include <string>

#include "bare_logtee.h"

namespace {

class CRecordingSink : public TBareLogFileSink
{
public:
	CRecordingSink (void) : m_nWrites (0), m_bFailNext (false) {}

	virtual int Write (const void *pBuffer, size_t nCount) override
	{
		m_nWrites++;
		if (m_bFailNext)
		{
			return -1;
		}
		m_Data.append (static_cast<const char *> (pBuffer), nCount);
		return static_cast<int> (nCount);
	}

	unsigned m_nWrites;
	bool m_bFailNext;
	std::string m_Data;
};

unsigned s_nErrors = 0;

void Check (bool bOk, const char *pWhat)
{
	if (bOk)
	{
		printf ("  ok   %s\n", pWhat);
	}
	else
	{
		printf ("  FALLA %s\n", pWhat);
		s_nErrors++;
	}
}

} // namespace

int main (void)
{
	printf ("check-logtee: deferred RAM-buffered log file writer\n");

	// 1. Critical invariant: Write() NEVER touches the sink, even when filling
	//    or exceeding the 16 KiB buffer (prevents FatFs/CEMMCDevice re-entry).
	{
		CRecordingSink Sink;
		CBareLogFile Log (&Sink);
		std::string Fill (BARE_LOG_BUFFER_SIZE, 'X');
		Log.Write (Fill.data (), Fill.size ());
		Check (Sink.m_nWrites == 0, "Write() lleno (16 KiB) nunca llama al sink");
		Check (Log.GetPending () == BARE_LOG_BUFFER_SIZE, "pendientes = 16 KiB");

		Log.Write ("overflow\n", 9);
		Check (Sink.m_nWrites == 0, "Write() con desbordamiento tampoco llama al sink");
		Check (Log.GetLinesLost () == 1, "desbordamiento incrementa lineas perdidas");

		Log.FlushNow ();
		Check (Sink.m_nWrites == 1, "FlushNow() vacia una vez");
		Check (Sink.m_Data == Fill, "contenido de 16 KiB integro tras FlushNow()");
		Check (Log.GetPending () == 0, "pendientes = 0 tras FlushNow()");
	}

	// 2. Tick() flushes on timer edge (BARE_LOG_FLUSH_MS = 2000 ms).
	{
		CRecordingSink Sink;
		CBareLogFile Log (&Sink);
		Log.Write ("line 1\n", 7);
		Log.Tick (100);
		Check (Sink.m_nWrites == 0, "primer Tick() arma reloj sin vaciar");
		Check (Log.GetPending () == 7, "pendientes = 7 bytes");

		Log.Write ("line 2\n", 7);
		Log.Tick (100 + BARE_LOG_FLUSH_MS - 1);
		Check (Sink.m_nWrites == 0, "antes de 2000 ms Tick() no vacia");

		Log.Write ("line 3\n", 7);
		Log.Tick (100 + BARE_LOG_FLUSH_MS);
		Check (Sink.m_nWrites == 1, "a los 2000 ms Tick() vacia una vez");
		Check (Log.GetPending () == 0, "pendientes = 0 tras Tick()");
		Check (Sink.m_Data == "line 1\nline 2\nline 3\n", "orden y contenido exactos");
	}

	// 3. Tick() flushes immediately when buffer >= 3/4 full (12 KiB).
	{
		CRecordingSink Sink;
		CBareLogFile Log (&Sink);
		std::string Big ((BARE_LOG_BUFFER_SIZE * 3) / 4, 'A');
		Log.Write (Big.data (), Big.size ());
		Check (Sink.m_nWrites == 0, "antes de Tick() sigue sin tocar el sink");
		Log.Tick (500);
		Check (Sink.m_nWrites == 1, "Tick() con >= 3/4 de buffer vacia de inmediato");
		Check (Sink.m_Data == Big, "bloque de 12 KiB integro");
	}

	// 4. Write failure marks file unhealthy and stops calling the sink.
	{
		CRecordingSink Sink;
		Sink.m_bFailNext = true;
		CBareLogFile Log (&Sink);
		Log.Write ("boom\n", 5);
		Log.FlushNow ();
		Check (Log.IsFileHealthy () == FALSE, "error de escritura marca no sano");
		const unsigned nWritesAtFail = Sink.m_nWrites;
		Log.Write ("after\n", 6);
		Log.Tick (5000);
		Check (Sink.m_nWrites == nWritesAtFail, "no reintenta tras error");
		Check (Log.GetLinesLost () == 1, "cuenta lineas perdidas tras error");
	}

	// 5. Null sink is a safe no-op.
	{
		CBareLogFile Log (nullptr);
		Log.Write ("ignored\n", 8);
		Log.Tick (5000);
		Log.FlushNow ();
		Check (Log.GetPending () == 0, "sink nulo no acumula buffer");
		Check (Log.IsFileHealthy () == FALSE, "sink nulo informa no sano");
	}

	// 6. Re-entrant Write() from inside sink->Write() (e.g. CEMMCDevice retry
	//    warning during an SD flush) must neither mark the file unhealthy nor
	//    drop the newly logged bytes.
	{
		class CReentrantSink : public TBareLogFileSink
		{
		public:
			CReentrantSink (void) : m_pOwner (nullptr), m_bInjected (false) {}

			virtual int Write (const void *pBuffer, size_t nCount) override
			{
				m_Data.append (static_cast<const char *> (pBuffer), nCount);
				if (!m_bInjected && m_pOwner != nullptr)
				{
					m_bInjected = true;
					m_pOwner->Write ("emmc: retry\n", 12);
					m_pOwner->FlushNow (); // nested flush must be a safe no-op
				}
				return static_cast<int> (nCount);
			}

			CBareLogFile *m_pOwner;
			bool m_bInjected;
			std::string m_Data;
		};

		CReentrantSink Sink;
		CBareLogFile Log (&Sink);
		Sink.m_pOwner = &Log;

		Log.Write ("before\n", 7);
		Log.FlushNow ();
		Check (Log.IsFileHealthy () == TRUE, "Write() reentrante durante Flush() mantiene sano el log");
		Check (Log.GetPending () == 12, "bytes reentrantes conservados pendientes tras el primer Flush()");
		Check (Sink.m_Data == "before\n", "primer Flush() escribio exactamente el bloque inicial");

		Log.FlushNow ();
		Check (Log.GetPending () == 0, "segundo Flush() vacia los bytes reentrantes");
		Check (Sink.m_Data == "before\nemmc: retry\n", "contenido completo tras ambos flushes");
	}

	// 7. Discard() drops pending RAM bytes without ever touching the sink
	//    (used when Setup disables logging and removes the current boot log).
	{
		CRecordingSink Sink;
		{
			CBareLogFile Log (&Sink);
			Log.Write ("aborted boot\n", 13);
			Log.Discard ();
			Check (Log.GetPending () == 0, "Discard() vacia los bytes pendientes");
			Log.FlushNow ();
		} // destructor must not flush either
		Check (Sink.m_nWrites == 0, "Discard() + destructor nunca escriben al sink");
	}

	printf ("\n%u fallos\n", s_nErrors);
	return s_nErrors == 0 ? 0 : 1;
}
