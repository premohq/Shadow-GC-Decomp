#include "disc/disc_image.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>

namespace pc {
namespace fs = std::filesystem;

namespace {

constexpr uint32_t kDiscMagic = 0xC2339F3D; // at 0x1C on every GameCube disc
constexpr size_t kHeaderSize = 0x440;

uint32_t ReadBE32(const uint8_t *p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}

std::string Lower(std::string s) {
    for (char &c : s)
        c = char(std::tolower((unsigned char)c));
    return s;
}

bool ReadWholeFile(const fs::path &path, std::vector<uint8_t> &out) {
    std::ifstream f(path, std::ios::binary);
    if (!f)
        return false;
    f.seekg(0, std::ios::end);
    out.resize(size_t(f.tellg()));
    f.seekg(0);
    f.read(reinterpret_cast<char *>(out.data()), std::streamsize(out.size()));
    return bool(f);
}

// A raw disc image: the whole 1.4 GB disc, sector for sector.
class ImageDisc final : public Disc {
public:
    bool Load(const fs::path &path, std::string &error) {
        m_file = std::fopen(path.string().c_str(), "rb");
        if (!m_file) {
            error = "cannot open " + path.string();
            return false;
        }
        uint8_t boot[kHeaderSize];
        if (ReadAbsolute(0, boot, sizeof(boot)) != sizeof(boot)) {
            error = "file is too small to be a disc image";
            return false;
        }
        if (!ParseHeader(boot, sizeof(boot), error))
            return false;
        std::vector<uint8_t> fst(m_header.fstSize);
        if (ReadAbsolute(m_header.fstOffset, fst.data(), fst.size()) != fst.size()) {
            error = "the file system table is past the end of the image";
            return false;
        }
        return ParseFst(fst.data(), fst.size(), error);
    }

    ~ImageDisc() override {
        if (m_file)
            std::fclose(m_file);
    }

    size_t ReadAbsolute(uint64_t offset, void *dst, size_t size) override {
        if (_fseeki64(m_file, int64_t(offset), SEEK_SET) != 0)
            return 0;
        return std::fread(dst, 1, size, m_file);
    }

private:
    std::FILE *m_file = nullptr;
};

// A disc extracted by Dolphin: sys/boot.bin, sys/bi2.bin, sys/apploader.img, sys/main.dol,
// sys/fst.bin and the game's files under files/.
class FolderDisc final : public Disc {
public:
    bool Load(const fs::path &root, std::string &error) {
        m_root = root;
        std::vector<uint8_t> boot, fst;
        if (!ReadWholeFile(root / "sys" / "boot.bin", boot)) {
            error = "missing sys/boot.bin in " + root.string();
            return false;
        }
        if (!ParseHeader(boot.data(), boot.size(), error))
            return false;
        if (!ReadWholeFile(root / "sys" / "fst.bin", fst)) {
            error = "missing sys/fst.bin in " + root.string();
            return false;
        }
        m_header.fstSize = uint32_t(fst.size());
        if (!ParseFst(fst.data(), fst.size(), error))
            return false;
        // Disc offsets of the files, sorted, for absolute reads.
        for (size_t i = 0; i < m_entries.size(); i++)
            if (!m_entries[i].isDir)
                m_byOffset.push_back(int32_t(i));
        std::sort(m_byOffset.begin(), m_byOffset.end(),
                  [&](int32_t a, int32_t b) { return m_entries[a].offset < m_entries[b].offset; });
        return true;
    }

    size_t ReadFile(int32_t entry, uint32_t offset, void *dst, size_t size) override {
        if (entry < 0 || size_t(entry) >= m_entries.size() || m_entries[entry].isDir)
            return 0;
        const DiscEntry &e = m_entries[entry];
        if (offset >= e.size)
            return 0;
        size = std::min<size_t>(size, e.size - offset);
        std::ifstream f(m_root / "files" / fs::u8path(e.path), std::ios::binary);
        if (!f)
            return 0;
        f.seekg(offset);
        f.read(static_cast<char *>(dst), std::streamsize(size));
        return size_t(f.gcount());
    }

    size_t ReadAbsolute(uint64_t offset, void *dst, size_t size) override {
        // The system area: the header, then the FST where boot.bin says it is.
        if (offset < kHeaderSize)
            return ReadPart(m_root / "sys" / "boot.bin", offset, dst, size);
        if (offset >= m_header.fstOffset && offset < uint64_t(m_header.fstOffset) + m_header.fstSize)
            return ReadPart(m_root / "sys" / "fst.bin", offset - m_header.fstOffset, dst, size);
        if (offset >= m_header.dolOffset && offset < m_header.fstOffset)
            return ReadPart(m_root / "sys" / "main.dol", offset - m_header.dolOffset, dst, size);
        // Otherwise the file that holds the offset.
        auto it = std::upper_bound(m_byOffset.begin(), m_byOffset.end(), offset,
                                   [&](uint64_t off, int32_t e) { return off < m_entries[e].offset; });
        if (it == m_byOffset.begin())
            return 0;
        int32_t e = *(it - 1);
        return ReadFile(e, uint32_t(offset - m_entries[e].offset), dst, size);
    }

private:
    static size_t ReadPart(const fs::path &path, uint64_t offset, void *dst, size_t size) {
        std::ifstream f(path, std::ios::binary);
        if (!f)
            return 0;
        f.seekg(std::streamoff(offset));
        f.read(static_cast<char *>(dst), std::streamsize(size));
        return size_t(f.gcount());
    }

    fs::path m_root;
    std::vector<int32_t> m_byOffset;
};

} // namespace

std::unique_ptr<Disc> Disc::Open(const fs::path &path, std::string &error) {
    std::error_code ec;
    if (fs::is_directory(path, ec)) {
        auto disc = std::make_unique<FolderDisc>();
        if (!disc->Load(path, error))
            return nullptr;
        return disc;
    }
    if (!fs::is_regular_file(path, ec)) {
        error = "not found: " + path.string();
        return nullptr;
    }
    std::string ext = Lower(path.extension().string());
    if (ext == ".rvz" || ext == ".wia" || ext == ".gcz" || ext == ".ciso" || ext == ".wbfs") {
        error = "compressed disc images (" + ext +
                ") are not supported yet: convert it to ISO in Dolphin (right-click > Convert File)";
        return nullptr;
    }
    auto disc = std::make_unique<ImageDisc>();
    if (!disc->Load(path, error))
        return nullptr;
    return disc;
}

bool Disc::ParseHeader(const uint8_t *boot, size_t size, std::string &error) {
    if (size < kHeaderSize || ReadBE32(boot + 0x1C) != kDiscMagic) {
        error = "not a GameCube disc (no disc magic at 0x1C)";
        return false;
    }
    std::memcpy(m_header.gameId, boot, 6);
    m_header.gameId[6] = 0;
    m_header.discNumber = boot[6];
    m_header.version = boot[7];
    const char *title = reinterpret_cast<const char *>(boot + 0x20);
    m_header.title.assign(title, strnlen(title, 0x3E0));
    m_header.dolOffset = ReadBE32(boot + 0x420);
    m_header.fstOffset = ReadBE32(boot + 0x424);
    m_header.fstSize = ReadBE32(boot + 0x428);
    return true;
}

bool Disc::ParseFst(const uint8_t *fst, size_t size, std::string &error) {
    if (size < 12 || fst[0] != 1) {
        error = "the file system table is damaged";
        return false;
    }
    const uint32_t count = ReadBE32(fst + 8);
    if (uint64_t(count) * 12 > size) {
        error = "the file system table is truncated";
        return false;
    }
    const char *names = reinterpret_cast<const char *>(fst + count * 12);
    const size_t namesSize = size - count * 12;

    m_entries.assign(count, {});
    m_entries[0].isDir = true;
    m_entries[0].next = count;
    // Walk the table keeping the stack of open directories to build each entry's path.
    std::vector<uint32_t> dirs{0};
    for (uint32_t i = 1; i < count; i++) {
        while (dirs.size() > 1 && i >= m_entries[dirs.back()].next)
            dirs.pop_back();
        const uint8_t *raw = fst + i * 12;
        const uint32_t nameOff = ReadBE32(raw) & 0x00FFFFFF;
        if (nameOff >= namesSize) {
            error = "a file name is outside the name table";
            return false;
        }
        DiscEntry &e = m_entries[i];
        const std::string name(names + nameOff, strnlen(names + nameOff, namesSize - nameOff));
        const std::string &parentPath = m_entries[dirs.back()].path;
        e.path = parentPath.empty() ? name : parentPath + "/" + name;
        e.isDir = raw[0] != 0;
        if (e.isDir) {
            e.parent = ReadBE32(raw + 4);
            e.next = ReadBE32(raw + 8);
            dirs.push_back(i);
        } else {
            e.offset = ReadBE32(raw + 4);
            e.size = ReadBE32(raw + 8);
        }
    }
    return true;
}

int32_t Disc::FindEntry(const std::string &rawPath) const {
    std::string path = rawPath;
    std::replace(path.begin(), path.end(), '\\', '/');
    while (!path.empty() && path.front() == '/')
        path.erase(path.begin());
    path = Lower(path);
    for (size_t i = 1; i < m_entries.size(); i++)
        if (Lower(m_entries[i].path) == path)
            return int32_t(i);
    return path.empty() ? 0 : -1;
}

size_t Disc::ReadFile(int32_t entry, uint32_t offset, void *dst, size_t size) {
    if (entry < 0 || size_t(entry) >= m_entries.size() || m_entries[entry].isDir)
        return 0;
    const DiscEntry &e = m_entries[entry];
    if (offset >= e.size)
        return 0;
    size = std::min<size_t>(size, e.size - offset);
    return ReadAbsolute(uint64_t(e.offset) + offset, dst, size);
}

} // namespace pc
