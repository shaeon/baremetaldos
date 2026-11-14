//
// bare_cardfree.cpp
//
// BM-DOS - free space on the SD card, for the web server's page and for DOS's C:.  Circle's
// newlib has no statvfs (it always fails), so FatFs is asked directly - in a
// file of its own, because fatfs/ff.h and newlib's dirent.h both define DIR.
//
// Shaeon (Carlos Palmero) 2026, for BM-DOS by @mmoroca.  GPL-3.0-or-later.
//
#include "bare_env.h"

#include <fatfs/ff.h>
#include "bare_space.h"

u64 BareCardFreeBytes (void)
{
	DWORD nClusters = 0;
	FATFS *pFS = nullptr;
	if (f_getfree ("SD:", &nClusters, &pFS) != FR_OK || pFS == nullptr)
	{
		return 0;
	}
#if FF_MAX_SS != FF_MIN_SS
	const u64 nSector = pFS->ssize;
#else
	const u64 nSector = FF_MAX_SS;
#endif
	return static_cast<u64> (nClusters) * pFS->csize * nSector;
}

// The free space DOS sees on C: (patches/dosbox-core/0004-drive-local-real-
// free-space.patch, from upstream .82): a plain "MOUNT C /dos" asks here instead
// of repeating the geometry compiled into DOSBox.  The conversion to DOS's four
// 16-bit numbers is bare_space.h's; the fork caps it at 2 GiB (BareCapDosSpace),
// for the installers that do the sum in signed 32 bits.
extern "C" bool bare_storage_dos_space (unsigned int *pBytesPerSector,
	unsigned int *pSectorsPerCluster, unsigned int *pTotalClusters, unsigned int *pFreeClusters)
{
	if (pBytesPerSector == nullptr || pSectorsPerCluster == nullptr ||
	    pTotalClusters == nullptr || pFreeClusters == nullptr)
	{
		return false;
	}

	DWORD nFreeClusters = 0;
	FATFS *pFS = nullptr;
	if (f_getfree ("SD:", &nFreeClusters, &pFS) != FR_OK || pFS == nullptr)
	{
		return false;
	}
#if FF_MAX_SS != FF_MIN_SS
	const unsigned nSector = pFS->ssize;
#else
	const unsigned nSector = FF_MAX_SS;
#endif

	TBareDosSpace Space;
	if (!BareMapFatFsSpace (nSector, pFS->csize, static_cast<unsigned> (pFS->n_fatent),
				static_cast<unsigned> (nFreeClusters), &Space))
	{
		return false;
	}
	BareCapDosSpace (&Space, BareDosSpaceLimit);

	*pBytesPerSector = Space.nBytesPerSector;
	*pSectorsPerCluster = Space.nSectorsPerCluster;
	*pTotalClusters = Space.nTotalClusters;
	*pFreeClusters = Space.nFreeClusters;
	return true;
}
