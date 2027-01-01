#include "sd.hpp"
#include <algorithm>
#include <fstream>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace desktop {
namespace fs = std::filesystem;

// A mounted volume can disappear, exposing a different directory at the same path.
static bool identity(const fs::path &path, uint64_t &volume, uint64_t &id) {
#ifdef _WIN32
    HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    BY_HANDLE_FILE_INFORMATION info{};
    bool ok = GetFileInformationByHandle(h, &info) &&
              !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
    CloseHandle(h);
    volume = info.dwVolumeSerialNumber;
    id = (uint64_t(info.nFileIndexHigh) << 32) | info.nFileIndexLow;
    return ok;
#else
    struct stat info{};
    if (lstat(path.c_str(), &info) || !S_ISDIR(info.st_mode)) return false;
    volume = info.st_dev;
    id = info.st_ino;
    return true;
#endif
}

SdRoot::SdRoot(const std::string &directory, bool ro) : readOnly(ro) {
    if (directory.empty()) throw std::runtime_error("Missing SD directory");
    root = fs::canonical(fs::u8path(directory));
    if (!fs::is_directory(root) || !identity(root, volume, directoryId))
        throw std::runtime_error("Expected an existing SD directory");
}

static bool validName(const std::string &name) {
    if (name.empty() || name.size() > 255 || name.back() == '.' || name.back() == ' ' ||
        name.find_first_of("/\\:*?\"<>|") != std::string::npos) return false;
    for (unsigned char c : name) if (c < 32) return false;
#ifdef _WIN32
    auto base = name.substr(0, name.find('.'));
    while (!base.empty() && base.back() == ' ') base.pop_back();
    for (char &c : base) if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    if (base == "CON" || base == "PRN" || base == "AUX" || base == "NUL" ||
        base == "CONIN$" || base == "CONOUT$" ||
        (base.size() >= 4 && (base.substr(0,3) == "COM" || base.substr(0,3) == "LPT") &&
         ((base[3] >= '0' && base[3] <= '9') || (unsigned char)base[3] == 0xc2))) return false;
#endif
    return true;
}

fs::path SdRoot::resolve(const std::string &guest, bool missingLeaf) const {
    uint64_t currentVolume, currentId;
    if (!identity(root, currentVolume, currentId) || currentVolume != volume ||
        currentId != directoryId) return {};
    if (guest == "/sd" || guest == "/sd/") return root;
    if (guest.compare(0,4,"/sd/") || guest.back() == '/') return {};
    auto path = root;
    for (size_t at = 4; at < guest.size();) {
        auto end = guest.find('/', at);
        auto name = guest.substr(at, end-at);
        if (!validName(name)) return {};
        path /= fs::u8path(name);
        std::error_code ec;
        auto status = fs::symlink_status(path,ec);
        bool last = end == std::string::npos;
        if (last && missingLeaf && status.type() == fs::file_type::not_found) return path;
        if (ec || fs::is_symlink(status)) return {};
#ifdef _WIN32
        auto attributes = GetFileAttributesW(path.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) return {};
#else
        struct stat info{};
        if (lstat(path.c_str(), &info) || uint64_t(info.st_dev) != volume) return {};
#endif
        if (last && fs::is_regular_file(status))
            return fs::hard_link_count(path,ec) == 1 && !ec ? path : fs::path{};
        if (!fs::is_directory(status)) return {};
        if (last) return path;
        at = end+1;
    }
    return {};
}

bool SdRoot::exists(const std::string &guest) const {
    return !resolve(guest).empty();
}

int SdRoot::read(const std::string &guest, char *buffer, size_t capacity, bool requireWhole) const {
    if (!buffer || !capacity || capacity > INT32_MAX) return -1;
    buffer[0] = 0;
    auto path = resolve(guest,true);
    if (path.empty()) return -1;
    std::error_code ec;
    if (!fs::exists(path,ec)) return ec || requireWhole ? -1 : 0;
    if (!fs::is_regular_file(path,ec)) return -1;
    std::ifstream in(path,std::ios::binary);
    if (!in) return -1;
    in.read(buffer,capacity-1);
    auto count = in.gcount();
    buffer[count] = 0;
    if ((requireWhole && in.peek() != EOF) || in.bad()) return -1;
    return int(count);
}

// Keep the staging file on the same volume. Never reuse another writer's directory.
static int replaceFile(const fs::path &destination, const std::string &contents,
                       const std::string *expected) {
    auto stage = destination;
    stage += ".saving";
    std::error_code ec;
    if (!fs::create_directory(stage,ec)) return -1;
    struct Cleanup {
        fs::path path;
        ~Cleanup() { std::error_code ignored; fs::remove(path,ignored); }
    } cleanup{stage};
    if (expected) {
        if (expected->empty()) {
            if (fs::exists(destination,ec) || ec) return -2;
        } else {
            std::ifstream current(destination,std::ios::binary);
            std::string bytes(expected->size(),0);
            if (!current.read(bytes.data(),bytes.size()) || bytes != *expected ||
                current.peek() != EOF || current.bad()) return -2;
        }
    }
    auto temp = stage / "payload";
    std::ofstream out(temp, std::ios::binary);
    out << contents;
    out.close();
    if (out) fs::rename(temp,destination,ec);
    bool ok = out && !ec;
    if (!ok) fs::remove(temp,ec);
    return ok ? int(contents.size()) : -1;
}

bool replaceText(const fs::path &destination, const std::string &contents) {
    return replaceFile(destination,contents,nullptr) >= 0;
}

int SdRoot::write(const std::string &guest, const std::string &data,
                  const std::string *expected) const {
    if (readOnly || data.size() > INT32_MAX) return -1;
    auto path = resolve(guest,true);
    std::error_code ec;
    if (path.empty() || path == root || fs::is_directory(path,ec)) return -1;
    return replaceFile(path,data,expected);
}

int SdRoot::remove(const std::string &guest) const {
    if (readOnly) return -1;
    auto path = resolve(guest);
    std::error_code ec;
    if (path.empty() || !fs::is_regular_file(path,ec)) return -1;
    return fs::remove(path,ec) ? 0 : -1;
}

std::vector<SdRoot::Entry> SdRoot::list(const std::string &guest) const {
    std::vector<Entry> entries;
    auto path = resolve(guest);
    if (path.empty()) return entries;
    std::error_code ec;
    fs::directory_iterator it(path,ec), end;
    auto prefix = guest.back() == '/' ? guest : guest + "/";
    for (; !ec && it != end; it.increment(ec)) {
        auto raw = it->path().filename().u8string();
        std::string name(raw.begin(), raw.end());
        if (resolve(prefix+name).empty()) continue;
        entries.push_back({name,it->is_directory(ec)});
    }
    if (ec) return {};
    std::sort(entries.begin(),entries.end(),[](const Entry &a, const Entry &b) {
        return a.name < b.name;
    });
    return entries;
}
}
