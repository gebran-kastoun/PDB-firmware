#include "fatfs_port.hpp"

namespace pdb::fatfs {
namespace {

constexpr int kTries = 3;  // a checksum error on the wire is worth another go
SdCard* card = nullptr;
bool started = false;
SdCard::Status status = SdCard::Status::NoCard;

template <typename Action>
DRESULT retry(Action action) {
    if (card == nullptr || !started) return RES_NOTRDY;
    for (int i = 0; i < kTries; ++i) {
        status = action();
        if (status == SdCard::Status::Ok) return RES_OK;
        if (status != SdCard::Status::BadCrc) break;
    }
    return RES_ERROR;
}

}  // namespace

void useCard(SdCard* newCard) {
    card = newCard;
    started = false;
}
SdCard::Status lastStatus() { return status; }

}  // namespace pdb::fatfs

using namespace pdb;

extern "C" {

DSTATUS disk_initialize(BYTE) {
    if (fatfs::card == nullptr) return STA_NOINIT;
    fatfs::status = fatfs::card->begin();
    fatfs::started = fatfs::status == SdCard::Status::Ok;
    return disk_status(0);
}

DSTATUS disk_status(BYTE) { return static_cast<DSTATUS>(fatfs::started ? 0 : STA_NOINIT); }

DRESULT disk_read(BYTE, BYTE* buffer, LBA_t sector, UINT count) {
    for (UINT i = 0; i < count; ++i) {
        const DRESULT r = fatfs::retry([&] {
            return fatfs::card->readBlock(static_cast<std::uint32_t>(sector + i), buffer + i * SdCard::kBlockSize);
        });
        if (r != RES_OK) return r;
    }
    return RES_OK;
}

DRESULT disk_write(BYTE, const BYTE* buffer, LBA_t sector, UINT count) {
    for (UINT i = 0; i < count; ++i) {
        const DRESULT r = fatfs::retry([&] {
            return fatfs::card->writeBlock(static_cast<std::uint32_t>(sector + i), buffer + i * SdCard::kBlockSize);
        });
        if (r != RES_OK) return r;
    }
    return RES_OK;
}

DRESULT disk_ioctl(BYTE, BYTE command, [[maybe_unused]] void* buffer) {
    if (command == CTRL_SYNC) return RES_OK;  // writeBlock already waits for the card to finish
#ifdef PDB_FATFS_MKFS
    if (command == GET_SECTOR_COUNT) {
        *static_cast<LBA_t*>(buffer) = fatfs::testCardSectors;
        return RES_OK;
    }
    if (command == GET_BLOCK_SIZE) {
        *static_cast<DWORD*>(buffer) = 1;
        return RES_OK;
    }
#endif
    return RES_PARERR;
}

}  // extern "C"
