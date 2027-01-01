#include "kv.hpp"
#include <cstring>
#include <stdexcept>

// Each guest owns a private store used only on its interpreter thread.
// The hosted build has no interrupt handler accessing this store.
extern "C" uintptr_t maia_arch_irq_save(void) { return 0; }
extern "C" void maia_arch_irq_restore(uintptr_t) {}

namespace desktop {
namespace {
constexpr char file[] = "/sd/maia.kv";
constexpr size_t size = MAIA_KV_REGION_BYTES;

bool valid(uint32_t offset, uint32_t length) {
    return offset <= size && length <= size-offset;
}

int readBank(void *context, uint32_t offset, void *out, uint32_t length) {
    if (!valid(offset,length)) return -1;
    std::memcpy(out,static_cast<std::string *>(context)->data()+offset,length);
    return 0;
}

int writeBank(void *context, uint32_t offset, const void *data, uint32_t length) {
    if (!valid(offset,length)) return -1;
    std::memcpy(static_cast<std::string *>(context)->data()+offset,data,length);
    return 0;
}

int eraseBank(void *context, uint32_t offset, uint32_t length) {
    if (!valid(offset,length)) return -1;
    std::memset(static_cast<std::string *>(context)->data()+offset,0xff,length);
    return 0;
}
}

int Settings::init() {
    maia_kv_flash_t flash{readBank,writeBank,eraseBank,&bytes,MAIA_KV_REGION_BYTES,
                          MAIA_KV_ERASE_BYTES};
    return maia_kv_init(&store,&flash);
}

Settings::Settings(const SdRoot *root) : directory(root), bytes(size,char(0xff)) {
    if (directory) {
        std::string input(size+2,0);
        int count = directory->read(file,input.data(),input.size(),false);
        if (count < 0 || (count == 0 && directory->exists(file)))
            throw std::runtime_error("Cannot read VM settings or empty maia.kv");
        if (count) {
            if (count != int(size))
                throw std::runtime_error("Expected a 16384-byte maia.kv");
            bytes.assign(input.data(),size);
            persisted = true;
        }
    }
    // A corrupt image must never silently become a new writable store.
    if (init() != MAIA_KV_OK) throw std::runtime_error("Invalid maia.kv snapshot");
}

int Settings::get(const std::string &key, std::string &value) {
    char buffer[MAIA_KV_VALUE_MAX];
    uint32_t count = 0;
    int result = maia_kv_get(&store,key.c_str(),buffer,sizeof(buffer),&count);
    if (result != MAIA_KV_OK) return result;
    if (std::memchr(buffer,0,count)) return MAIA_KV_INVALID;
    value.assign(buffer,count);
    return MAIA_KV_OK;
}

int Settings::contains(const std::string &key) {
    uint32_t count = 0;
    int result = maia_kv_get(&store,key.c_str(),nullptr,0,&count);
    if (result == MAIA_KV_NOT_FOUND) return 0;
    if (result == MAIA_KV_OK || result == MAIA_KV_BUFFER_TOO_SMALL) return 1;
    return result;
}

int Settings::set(const std::string &key, const std::string &value) {
    if (value.size() > MAIA_KV_VALUE_MAX) return MAIA_KV_INVALID;
    return update(key,&value);
}

int Settings::remove(const std::string &key) {
    return update(key,nullptr);
}

int Settings::update(const std::string &key, const std::string *value) {
    std::string previous = bytes;
    int result = value ? maia_kv_set(&store,key.c_str(),value->data(),uint32_t(value->size()))
                       : maia_kv_delete(&store,key.c_str());
    if (result == MAIA_KV_OK && directory) {
        const std::string absent;
        int n = directory->write(file,bytes,persisted ? &previous : &absent);
        if (n == int(size)) persisted = true;
        else result = n == -2 ? MAIA_KV_BUSY : MAIA_KV_IO_ERROR;
    }
    if (result != MAIA_KV_OK) {
        bytes.swap(previous);
        init();
    }
    return result;
}
}
