#include "kv.hpp"
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>

namespace fs = std::filesystem;
using desktop::Settings;
using desktop::SdRoot;

static void check(bool ok, const char *message) {
    if (!ok) throw std::runtime_error(message);
}

int main() try {
    Settings memory;
    std::string key(31,'k'), value(1024,'v'), out;
    check(memory.set(key,value) == MAIA_KV_OK, "Maximum input");
    check(memory.get(key,out) == MAIA_KV_OK && out == value, "Maximum read");
    check(memory.set(key+"x",value) == MAIA_KV_INVALID, "Long key");
    check(memory.set(key,value+"x") == MAIA_KV_INVALID, "Long value");
    check(memory.remove("none") == MAIA_KV_NOT_FOUND, "Missing key");
    check(memory.set("../literal","") == MAIA_KV_OK && memory.contains("../literal") == 1,
          "Keys must be data, including path separators");
    check(memory.get("../literal",out) == MAIA_KV_OK && out.empty(), "Empty value");
    int status = MAIA_KV_OK;
    for (int i=0; i<10 && status == MAIA_KV_OK; ++i) status = memory.set(std::to_string(i),value);
    check(status == MAIA_KV_NO_SPACE && memory.get(key,out) == MAIA_KV_OK && out == value,
          "Full store must preserve committed data");

    auto dir = fs::temp_directory_path()/("maia-kv-"+std::to_string(std::random_device{}()));
    check(fs::create_directory(dir),"Cannot isolate test");
    struct Cleanup {
        fs::path dir;
        ~Cleanup() { std::error_code ec; fs::remove_all(dir,ec); }
    } cleanup{dir};
    auto utf8 = dir.u8string();
    std::string path(utf8.begin(),utf8.end());
    SdRoot rw(path,false), ro(path,true);
    auto file = dir/"maia.kv";
    Settings first(&rw), other(&rw);
    check(!fs::exists(file), "No implicit creation");
    check(first.set("key","one") == MAIA_KV_OK, "First save");
    check(other.set("key","lost") == MAIA_KV_BUSY, "Concurrent creation");
    Settings stale(&rw);
    check(first.set("key","two") == MAIA_KV_OK, "Second save");
    check(stale.set("key","lost") == MAIA_KV_BUSY, "Stale writer");
    check(stale.get("key",out) == MAIA_KV_OK && out == "one", "Restore stale session");
    auto stage = dir/"maia.kv.saving";
    check(fs::create_directory(stage),"Occupy staging directory");
    check(first.remove("key") == MAIA_KV_IO_ERROR && fs::is_directory(stage), "Fail staged delete");
    check(first.get("key",out) == MAIA_KV_OK && out == "two", "Rollback after I/O error");
    fs::remove(stage);
    Settings reader(&ro);
    check(reader.remove("key") == MAIA_KV_IO_ERROR && reader.get("key",out) == 0 && out == "two",
          "Read-only rollback");
    check(fs::file_size(file) == MAIA_KV_REGION_BYTES,"Image length");
    // The second committed snapshot starts at bank 1. Damage its magic.
    {
        std::fstream data(file,std::ios::binary|std::ios::in|std::ios::out);
        data.seekp(MAIA_KV_BANK_BYTES);
        data.put(0);
        check(bool(data),"Corrupt latest bank");
    }
    Settings fallback(&rw);
    check(fallback.get("key",out) == 0 && out == "one","Fallback to bank 0");
    check(fallback.set("key","repaired") == 0, "Rewrite damaged bank");
    check(Settings(&ro).get("key",out) == 0 && out == "repaired","Reopen after recovery");
    for (size_t n : {size_t(0),size_t(4),size_t(MAIA_KV_REGION_BYTES),size_t(MAIA_KV_REGION_BYTES+1)}) {
        std::ofstream(file,std::ios::binary) << std::string(n,'x');
        bool refused = false;
        try { Settings invalid(&rw); }
        catch (const std::runtime_error &) { refused = true; }
        check(refused && fs::file_size(file)==n,"Invalid image must be preserved");
    }
    std::cout << "PASS KV limits, rollback, conflicts and snapshot recovery\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
