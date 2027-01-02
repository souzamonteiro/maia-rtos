// Run the book's actual ELF modules with the desktop VM and a scripted display.
#include "module.hpp"
#include "sd.hpp"
#include <iostream>
#include <stdexcept>

struct Screen : desktop::Backend {
    std::string output;
    bool console(const std::string &bytes) override {
        output += bytes;
        return true;
    }
    bool button = false, greeting = false, filled = false, cleared = false;
    int step = 0;

    void draw(const std::string &name, const int32_t *a, int, int,
              const std::string &text) override {
        if (name == "draw_button" && text == "Greet" && a[0] == 424 && a[1] == 320 &&
            a[2] > 0 && a[3] > 0) button = true;
        if (name == "draw_text" && text == "Hello!" && step == 1) greeting = true;
        if (name == "fill_rect" && a[0] == 432 && a[1] == 380 && a[2] == 360) {
            if (step == 1 && a[4] == 0x36d5) filled = true;
            if (step == 3) cleared = a[4] == 0x39e7;
        }
    }

    desktop::Event next(int) override {
        if (button) return step++ == 0 ? desktop::Event{"click", 1, 424, 320}
                                       : desktop::Event{"quit"};
        if (step >= 4) return {"quit"};
        ++step;
        return {step % 2 ? "down" : "up", unsigned(step * 10), 440, 310};
    }
};

struct Timer : desktop::Backend {
    int calls = 0, tones = 0;

    void draw(const std::string &name, const int32_t *a, int n, int,
              const std::string &) override {
        if (name != "play_beep" || n != 2 || a[0] != 800 || a[1] != 20 || calls != 1)
            throw std::runtime_error("Unexpected tone request");
        ++tones;
    }

    desktop::Event next(int interval) override {
        if (calls >= 2 || interval != (calls == 0 ? 500 : 80))
            throw std::runtime_error("Unexpected timer period");
        return {"tick", ++calls == 1 ? 500U : 580U};
    }
};

int main(int argc, char **argv) {
    if (argc != 2) throw std::runtime_error("Expected an isolated KV directory");
    Timer timer;
    if (desktop::run(loadModule("pulse.mobj"), timer) || timer.calls != 2 || timer.tones != 1)
        throw std::runtime_error("Expected two callbacks and one beep");
    Screen first, second;
    if (desktop::run(loadModule("sample_contact.mobj"), first) != 0)
        throw std::runtime_error("Expected a released pointer");
    if (desktop::run(loadModule("measure_time.mobj"), first) != 42)
        throw std::runtime_error("Unexpected clock or cycle count");
    if (desktop::run(loadModule("report.mobj"), first) || first.output != "sensor ready\nvalue=002A\nsensor 2 = 21.25 C\n")
        throw std::runtime_error("Unexpected console report");
    if (desktop::run(loadModule("packet.mobj"), first) != 42)
        throw std::runtime_error("Unexpected buffer result");
    if (desktop::run(loadModule("check_prefix.mobj"), first) != 42)
        throw std::runtime_error("Unexpected text prefix result");
    desktop::SdRoot writable(argv[1],false), readOnly(argv[1],true);
    auto save = loadModule("save_setting.mobj"), read = loadModule("setting.mobj");
    if (desktop::run(read,first) != 3 ||
        desktop::run(save,first,nullptr,false,nullptr,&writable) != 0 ||
        desktop::run(read,first,nullptr,false,nullptr,&readOnly) != 4 ||
        desktop::run(save,first,nullptr,false,nullptr,&readOnly) != 7)
        throw std::runtime_error("Unexpected settings persistence or read-only result");
    if (desktop::run(loadModule("flags.mobj"), first, nullptr, true) != 42)
        throw std::runtime_error("Expected an exact pointer test argument");
    if (desktop::run(loadModule("welcome.mobj"), first) || !first.button || !first.greeting)
        throw std::runtime_error("Welcome button did not update its label");
    if (desktop::run(loadModule("levels.mobj"), second) || !second.filled || !second.cleared)
        throw std::runtime_error("Switch did not fill and clear the bar");
    std::cout << "PASS desktop VM button and switch events\n";
}
