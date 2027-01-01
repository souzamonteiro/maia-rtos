#pragma once
#include "sd.hpp"
#include <maia/services/kv.h>
#include <string>

namespace desktop {

// One store per guest. A null backing directory selects volatile storage.
// Calls run synchronously on the VM thread. Errors follow maia_kv_result_t.
class Settings {
public:
    explicit Settings(const SdRoot *directory = nullptr);
    Settings(const Settings &) = delete;
    Settings &operator=(const Settings &) = delete;
    int get(const std::string &key, std::string &value);
    int contains(const std::string &key);
    int set(const std::string &key, const std::string &value);
    int remove(const std::string &key);
private:
    int update(const std::string &key, const std::string *value);
    int init();
    const SdRoot *directory;
    bool persisted = false;
    std::string bytes;
    maia_kv_store_t store{};
};
}
