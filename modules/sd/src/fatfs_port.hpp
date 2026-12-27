// Connects FatFs to an SdCard. Include this last: on Windows, ff.h pulls in windows.h.
#pragma once
#include "pdb/sd_card.hpp"

extern "C" {
#include "ff.h"
#include "diskio.h"
}

namespace pdb::fatfs {

void useCard(SdCard* card);
SdCard::Status lastStatus();

#ifdef PDB_FATFS_MKFS
inline std::uint32_t testCardSectors = 0;  // size reported to f_mkfs in PC tests
#endif

}  // namespace pdb::fatfs
