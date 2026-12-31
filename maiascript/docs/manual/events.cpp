// Run the book's actual ELF modules with the desktop VM and a scripted display.
#include "module.hpp"
#include <iostream>
#include <stdexcept>

struct Screen : desktop::Backend {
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

int main() {
    Screen first, second;
    if (desktop::run(loadModule("flags.mobj"), first, nullptr, true) != 42)
        throw std::runtime_error("Expected an exact pointer test argument");
    if (desktop::run(loadModule("welcome.mobj"), first) || !first.button || !first.greeting)
        throw std::runtime_error("Welcome button did not update its label");
    if (desktop::run(loadModule("levels.mobj"), second) || !second.filled || !second.cleared)
        throw std::runtime_error("Switch did not fill and clear the bar");
    std::cout << "PASS desktop VM button and switch events\n";
}
