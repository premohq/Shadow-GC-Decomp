// GameCube disc access for the PC port: the game's files, read straight from a disc image
// (raw .iso/.gcm) or from a folder extracted with Dolphin ("Extract Entire Disc": sys/ and files/).
// The Dolphin SDK's DVD functions (pc/platform/dvd.cpp, to come) sit on top of this.
#pragma once

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace pc {

// The 0x440-byte disc header ("boot.bin").
struct DiscHeader {
    char gameId[7] = {};     // e.g. "GUPE8P"
    uint8_t discNumber = 0;
    uint8_t version = 0;
    std::string title;       // internal name, e.g. "Shadow the Hedgehog"
    uint32_t dolOffset = 0;
    uint32_t fstOffset = 0;
    uint32_t fstSize = 0;
};

// One entry of the file system table, in disc order (entry numbers match the SDK's).
struct DiscEntry {
    std::string path;        // "/" separated, no leading slash; directories end without one
    bool isDir = false;
    uint32_t offset = 0;     // files: byte offset on the disc
    uint32_t size = 0;       // files: length in bytes
    uint32_t parent = 0;     // directories: parent entry
    uint32_t next = 0;       // directories: first entry after this directory's contents
};

class Disc {
public:
    // Opens a raw disc image or an extracted disc folder. Returns null and sets `error` on failure.
    static std::unique_ptr<Disc> Open(const std::filesystem::path &path, std::string &error);

    virtual ~Disc() = default;

    const DiscHeader &Header() const { return m_header; }
    const std::vector<DiscEntry> &Entries() const { return m_entries; }

    // The SDK's DVDConvertPathToEntrynum: case-insensitive, relative to the root. -1 if absent.
    int32_t FindEntry(const std::string &path) const;

    // Reads `size` bytes at byte `offset` of the disc (as the SDK's absolute reads do). Returns the
    // number of bytes read.
    virtual size_t ReadAbsolute(uint64_t offset, void *dst, size_t size) = 0;

    // Reads part of a file entry. Returns the number of bytes read.
    virtual size_t ReadFile(int32_t entry, uint32_t offset, void *dst, size_t size);

protected:
    bool ParseHeader(const uint8_t *boot, size_t size, std::string &error);
    bool ParseFst(const uint8_t *fst, size_t size, std::string &error);

    DiscHeader m_header;
    std::vector<DiscEntry> m_entries;
};

} // namespace pc
