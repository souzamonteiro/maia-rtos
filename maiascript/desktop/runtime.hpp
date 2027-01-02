#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace desktop {
struct Call {
    uint32_t offset;
    std::string symbol;
};
struct Image {
    std::vector<uint8_t> bytes;
    uint32_t entry;
    std::vector<Call> calls;
};
struct Event {
    std::string op;
    uint32_t time = 0;
    int x = 0, y = 0;
};
struct Touch {
    int x = 0, y = 0;
    bool pressed = false;
};
struct Backend {
    virtual ~Backend() = default;
    virtual void draw(const std::string &name, const int32_t *args, int count,
                      int label, const std::string &caption) = 0;
    virtual bool console(const std::string &bytes);
    // Event-only backends retain the most recently dispatched sample.
    virtual bool pollTouch(Touch &) { return true; }
    virtual void dirty(bool) {}
    virtual Event next(int interval) = 0;
};

class SdRoot;
int run(const Image &image, Backend &backend, const char *notesPath = nullptr,
        bool pointerTest = false, const SdRoot *sd = nullptr,
        const SdRoot *kvDirectory = nullptr);
}
