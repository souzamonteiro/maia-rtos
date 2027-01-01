#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace desktop {

// One explicitly selected host directory per VM. No implicit current directory.
class SdRoot {
public:
    struct Entry { std::string name; bool directory; };
    SdRoot(const std::string &directory, bool readOnly);
    const std::filesystem::path &path() const { return root; }
    bool exists(const std::string &guest) const;
    int read(const std::string &guest, char *buffer, size_t capacity, bool requireWhole) const;
    int write(const std::string &guest, const std::string &data) const;
    int remove(const std::string &guest) const;
    std::vector<Entry> list(const std::string &guest) const;
private:
    std::filesystem::path root;
    bool readOnly;
    uint64_t volume = 0, directoryId = 0;
    std::filesystem::path resolve(const std::string &guest, bool missingLeaf = false) const;
};

bool replaceText(const std::filesystem::path &destination, const std::string &contents);
}
