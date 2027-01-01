// Line protocol for the Tk gallery.
#include "runtime.hpp"
#include "riscv_asm.hpp"
#include <fstream>
#include <iterator>
#include <iostream>
#include <sstream>

static void hexText(const std::string &s) {
    const char *digits = "0123456789abcdef";
    for (unsigned char c : s) std::cout << digits[c >> 4] << digits[c & 15];
}

struct TkBackend : desktop::Backend {
    bool console(const std::string &bytes) override {
        std::cout << "console ";
        hexText(bytes);
        std::cout << std::endl;
        return bool(std::cout);
    }
    void draw(const std::string &name, const int32_t *args, int count,
              int label, const std::string &caption) override {
        std::cout << name;
        for (int i=0; i<count; ++i) {
            std::cout << ' ';
            if (i == label) hexText(caption);
            else std::cout << args[i];
        }
        std::cout << '\n';
    }
    void dirty(bool changed) override { std::cout << "dirty " << changed << '\n'; }
    desktop::Event next(int interval) override {
        std::cout << "ready " << interval << std::endl;
        std::string line;
        if (!std::getline(std::cin,line)) return {"quit"};
        desktop::Event event;
        std::istringstream(line) >> event.op >> event.time >> event.x >> event.y;
        return event;
    }
};

int main(int argc, char **argv) try {
    const bool selfTest = argc == 4 && std::string(argv[3]) == "--pointer-test";
    if (argc != 3 && !selfTest) throw std::runtime_error("Expected assembly and local Notes file");
    std::ifstream file(argv[1]);
    if (!file) throw std::runtime_error("Cannot open application");
    maia::riscv::Assembler assembler;
    if (!assembler.assemble_string(std::string(std::istreambuf_iterator<char>(file), {})))
        throw std::runtime_error("Assembly failed");
    desktop::Image image{assembler.get_image_binary(), assembler.get_symbols().at("main").offset, {}};
    for (const auto &r : assembler.get_relocations())
        if (r.type == 18 || r.type == 19) image.calls.push_back({r.offset, r.symbol});
    TkBackend backend;
    return desktop::run(image, backend, argv[2], selfTest);
} catch (const std::exception &error) {
    std::cerr << error.what() << std::endl;
    return 1;
}
