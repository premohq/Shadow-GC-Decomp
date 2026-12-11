// The Dolphin SDK's DVD library for the PC port, on top of pc::Disc.
//
// The game calls these by the names the decomp gives them (mostly still addresses), so each
// function is defined under its SDK name and, where the game uses it, its fn_ name. Struct
// layouts come from the decomp's include/dolphin/dvd.h; this file is compiled like a decomp unit
// (32-bit, compat.h) so they match.
//
// Reads complete before the call returns: the command block is already DVD_STATE_END and the
// callback has run. The game polls DVDGetCommandBlockStatus or waits for the callback, and both
// see a finished read. If something turns out to rely on the callback running later (from the
// DVD interrupt on the GameCube), queue it and run it from the frame pump instead.

#include <dolphin/dvd.h>

#include <cstring>

#include "platform/disc.h"
#include "platform/platform.h"

namespace pc {
namespace {
Disc *g_disc = nullptr;
DVDDiskID g_diskId;
} // namespace

void PlatformSetDisc(Disc *disc) {
    g_disc = disc;
    std::memset(&g_diskId, 0, sizeof(g_diskId));
    if (disc) {
        std::memcpy(g_diskId.gameName, disc->Header().gameId, 4);
        std::memcpy(g_diskId.company, disc->Header().gameId + 4, 2);
        g_diskId.diskNumber = disc->Header().discNumber;
        g_diskId.gameVersion = disc->Header().version;
    }
}

Disc *PlatformDisc() {
    return g_disc;
}
} // namespace pc

extern "C" BOOL DVDOpen(const char *fileName, DVDFileInfo *fileInfo);
extern "C" BOOL DVDClose(DVDFileInfo *fileInfo);
extern "C" s32 DVDReadPrio(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, s32 prio);
extern "C" s32 DVDGetCommandBlockStatus(const DVDCommandBlock *block);

long pc::PlatformDvdSelfTest(const char *path, unsigned char *out, int outSize) {
    DVDFileInfo info;
    if (!DVDOpen(path, &info))
        return -1;
    const s32 got = DVDReadPrio(&info, out, outSize, 0, 2);
    DVDClose(&info);
    return got == outSize && DVDGetCommandBlockStatus(&info.cb) == DVD_STATE_END ? long(info.length) : -1;
}

// The SDK's directory handle and entry (dvdfs.c; not in the decomp's public header).
struct DVDDir {
    u32 entryNum; // the directory
    u32 location; // the next entry to read
    u32 next;     // the first entry after the directory
};

struct DVDDirEntry {
    u32 entryNum;
    BOOL isDir;
    char *name;
};

namespace {

// Entry names handed out by DVDReadDir must stay valid, as the FST's string table does.
const char *EntryName(int32_t entry) {
    const std::string &path = pc::PlatformDisc()->Entries()[entry].path;
    const size_t slash = path.rfind('/');
    return path.c_str() + (slash == std::string::npos ? 0 : slash + 1);
}

void Finish(DVDCommandBlock *block, s32 transferred) {
    block->transferredSize = u32(transferred);
    block->currTransferSize = 0;
    block->state = transferred >= 0 ? DVD_STATE_END : DVD_STATE_FATAL_ERROR;
}

} // namespace

extern "C" {

void DVDInit(void) {}

void DVDReset(void) {}

s32 DVDConvertPathToEntrynum(const char *path) {
    return pc::PlatformDisc() ? pc::PlatformDisc()->FindEntry(path) : -1;
}

BOOL DVDFastOpen(s32 entrynum, DVDFileInfo *fileInfo) {
    pc::Disc *disc = pc::PlatformDisc();
    if (!disc || entrynum < 0 || size_t(entrynum) >= disc->Entries().size() || disc->Entries()[entrynum].isDir)
        return FALSE;
    const pc::DiscEntry &e = disc->Entries()[entrynum];
    std::memset(fileInfo, 0, sizeof(*fileInfo));
    fileInfo->startAddr = e.offset;
    fileInfo->length = e.size;
    fileInfo->cb.state = DVD_STATE_END;
    return TRUE;
}

BOOL DVDOpen(const char *fileName, DVDFileInfo *fileInfo) {
    return DVDFastOpen(DVDConvertPathToEntrynum(fileName), fileInfo);
}

BOOL DVDClose(DVDFileInfo *fileInfo) {
    (void)fileInfo;
    return TRUE;
}

s32 DVDReadPrio(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, s32 prio) {
    (void)prio;
    pc::Disc *disc = pc::PlatformDisc();
    if (!disc || offset < 0 || length < 0 || u32(offset) > fileInfo->length) {
        Finish(&fileInfo->cb, -1);
        return DVD_RESULT_FATAL_ERROR;
    }
    if (u32(offset) + u32(length) > fileInfo->length)
        length = s32(fileInfo->length - u32(offset));
    fileInfo->cb.addr = addr;
    fileInfo->cb.offset = fileInfo->startAddr + u32(offset);
    fileInfo->cb.length = u32(length);
    const s32 got = s32(disc->ReadAbsolute(uint64_t(fileInfo->startAddr) + u32(offset), addr, size_t(length)));
    Finish(&fileInfo->cb, got);
    return got;
}

BOOL DVDReadAsyncPrio(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, DVDCallback callback, s32 prio) {
    const s32 got = DVDReadPrio(fileInfo, addr, length, offset, prio);
    fileInfo->callback = callback;
    if (callback)
        callback(got, fileInfo);
    return got >= 0;
}

s32 DVDGetTransferredSize(DVDFileInfo *fileInfo) {
    return s32(fileInfo->cb.transferredSize);
}

s32 DVDGetCommandBlockStatus(const DVDCommandBlock *block) {
    return block->state;
}

s32 DVDGetDriveStatus(void) {
    return pc::PlatformDisc() ? DVD_STATE_END : DVD_STATE_NO_DISK;
}

BOOL DVDCheckDisk(void) {
    return pc::PlatformDisc() != nullptr;
}

s32 DVDCancel(DVDCommandBlock *block) {
    (void)block;
    return 0; // nothing is ever in flight
}

BOOL DVDCancelAsync(DVDCommandBlock *block, DVDCBCallback callback) {
    if (callback)
        callback(0, block);
    return TRUE;
}

BOOL DVDSetAutoFatalMessaging(BOOL enable) {
    (void)enable;
    return FALSE;
}

DVDDiskID *DVDGetCurrentDiskID(void) {
    return &pc::g_diskId;
}

BOOL DVDOpenDir(const char *dirName, DVDDir *dir) {
    pc::Disc *disc = pc::PlatformDisc();
    const s32 entry = DVDConvertPathToEntrynum(dirName);
    if (!disc || entry < 0 || !disc->Entries()[entry].isDir)
        return FALSE;
    dir->entryNum = u32(entry);
    dir->location = u32(entry) + 1;
    dir->next = disc->Entries()[entry].next;
    return TRUE;
}

BOOL DVDReadDir(DVDDir *dir, DVDDirEntry *dirent) {
    pc::Disc *disc = pc::PlatformDisc();
    if (!disc || dir->location <= dir->entryNum || dir->location >= dir->next)
        return FALSE;
    const u32 entry = dir->location;
    const pc::DiscEntry &e = disc->Entries()[entry];
    dirent->entryNum = entry;
    dirent->isDir = e.isDir;
    dirent->name = const_cast<char *>(EntryName(int32_t(entry)));
    dir->location = e.isDir ? e.next : entry + 1; // skip a subdirectory's contents
    return TRUE;
}

BOOL DVDCloseDir(DVDDir *dir) {
    (void)dir;
    return TRUE;
}

// ---- The decomp's names for the same functions (include/dolphin/dvd.h, src/dolphin/dvd) ----

s32 fn_80379964(const char *pathPtr) { return DVDConvertPathToEntrynum(pathPtr); }
BOOL fn_80379C58(const char *fileName, DVDFileInfo *fileInfo) { return DVDOpen(fileName, fileInfo); }
BOOL fn_80379D20(DVDFileInfo *fileInfo) { return DVDClose(fileInfo); }
BOOL fn_8037A0BC(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, DVDCallback callback, s32 prio) {
    return DVDReadAsyncPrio(fileInfo, addr, length, offset, callback, prio);
}
s32 fn_8037A1AC(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, s32 prio) {
    return DVDReadPrio(fileInfo, addr, length, offset, prio);
}
BOOL fn_8037A2E8(const char *dirName, DVDDir *dir) { return DVDOpenDir(dirName, dir); }
BOOL fn_8037A3A8(DVDDir *dir, DVDDirEntry *dirent) { return DVDReadDir(dir, dirent); }
s32 fn_8037A44C(DVDFileInfo *fileInfo) { return DVDGetTransferredSize(fileInfo); }
s32 fn_8037C548(const DVDCommandBlock *block) { return DVDGetCommandBlockStatus(block); }
BOOL fn_8037C6A0(DVDCommandBlock *block, DVDCBCallback callback) { return DVDCancelAsync(block, callback); }
s32 fn_8037C91C(DVDCommandBlock *block) { return DVDCancel(block); }
DVDDiskID *fn_8037C9EC(void) { return DVDGetCurrentDiskID(); }
BOOL fn_8037C9F4(void) { return DVDCheckDisk(); }
BOOL fn_8037D154(BOOL enable) { return DVDSetAutoFatalMessaging(enable); }

} // extern "C"
