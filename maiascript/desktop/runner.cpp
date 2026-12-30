// Host-side adapter for trusted MaiaScript programs. The UI process sends
// one event at a time. Drawing commands end with a "ready" line per event.
#include "emulator_rv32.hpp"
#include "riscv_asm.hpp"
#include <algorithm>
#include <cmath>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>

using CPU = maiascript::EmulatorRV32;
using Address = uint32_t;

static std::string text(CPU &cpu, Address p) {
    if (p >= cpu.memory.size()) throw std::runtime_error("Invalid text address");
    auto first = cpu.memory.begin() + p;
    auto last = std::find(first, cpu.memory.end(), 0);
    if (last == cpu.memory.end()) throw std::runtime_error("Unterminated string");
    return std::string(first, last);
}

static void hexText(const std::string &s) {
    const char *digits = "0123456789abcdef";
    for (unsigned char c : s) std::cout << digits[c >> 4] << digits[c & 15];
}

int main(int argc, char **argv) try {
    const bool selfTest = argc == 4 && std::string(argv[3]) == "--pointer-test";
    if (argc != 3 && !selfTest) throw std::runtime_error("Expected assembly and local Notes file");
    std::ifstream file(argv[1]);
    if (!file) throw std::runtime_error("Cannot open application");
    maia::riscv::Assembler assembler;
    if (!assembler.assemble_string(std::string(std::istreambuf_iterator<char>(file), {})))
        throw std::runtime_error("Assembly failed");
    auto image = assembler.get_image_binary();
    CPU cpu;
    cpu.loadCode(image.data(), image.size());
    Address heap = (image.size() + 15) & ~15U;
    const Address stackFloor = CPU::STACK_TOP - 12288;
    if (heap >= stackFloor) throw std::runtime_error("Application exceeds RV32 memory budget");
    Address key = 0, tick = 0, pointer = 0, now = 0;
    bool running = false, quit = false;
    std::map<std::pair<int,int>, Address> buttons;
    auto &hooks = cpu.hostFunctions;
    // New and delete in the gallery repeatedly open and close the dialog.
    // Reuse exact-size slots, leaving the application stack undisturbed.
    std::map<Address, Address> allocated;
    std::multimap<Address, Address> available;
    hooks["malloc"] = [&](CPU &e) -> int {
        auto size = e.regs[10];
        if (size > stackFloor) throw std::runtime_error("RV32 heap exhausted");
        if (!size) return 0;
        Address bytes = (size + 7) & ~7U;
        auto slot = available.find(bytes);
        Address ptr;
        if (slot == available.end()) {
            if (bytes > stackFloor - heap) throw std::runtime_error("RV32 heap exhausted");
            ptr = heap;
            heap += bytes;
        } else {
            ptr = slot->second;
            available.erase(slot);
            std::fill_n(e.memory.begin()+ptr, bytes, 0);
        }
        allocated.emplace(ptr, bytes);
        return ptr;
    };
    hooks["free"] = [&](CPU &e) {
        if (!e.regs[10]) return 0;
        auto slot = allocated.find(e.regs[10]);
        if (slot == allocated.end()) throw std::runtime_error("Invalid RV32 free");
        available.emplace(slot->second, slot->first);
        allocated.erase(slot);
        return 0;
    };
    for (auto name : {"display_sync", "delay_ms"})
        hooks[name] = [](CPU &) { return 0; };
    hooks["host_has_arg"] = [&](CPU &e) {
        return selfTest && text(e, e.regs[10]) == "--pointer-test";
    };
    hooks["millis"] = [&](CPU &) { return now; };
    hooks["powf"] = [](CPU &e) {
        float a, b;
        std::memcpy(&a, &e.fregs[10], 4);
        std::memcpy(&b, &e.fregs[11], 4);
        float result = std::pow(a, b);
        std::memcpy(&e.fregs[10], &result, 4);
        return 0;
    };
    // Notes keeps the loaded text in this buffer throughout app.run.
    // Cursor moves and layout changes redraw the editor without edits.
    Address noteBuffer = 0;
    std::string savedNote;
    bool dirty = false;
    hooks["host_fs_read_into"] = [&](CPU &e) -> int {
        if (selfTest) throw std::runtime_error("Unexpected file read during pointer test");
        Address dest = e.regs[11], capacity = e.regs[12];
        if (text(e,e.regs[10]) != "/sd/notes.txt" || capacity != 2050 ||
            dest > CPU::MEM_SIZE - capacity) return -1;
        noteBuffer = dest;
        savedNote.clear();
        std::ifstream in(argv[2], std::ios::binary);
        if (!in) {
            if (errno != ENOENT) return -1;
            e.memory[dest] = 0;
            return 0;
        }
        in.read(reinterpret_cast<char *>(e.memory.data()+dest), capacity-1);
        if (in.bad() || in.gcount() > 2048) return -1;
        e.memory[dest+in.gcount()] = 0;
        savedNote = text(e, dest);
        return in.gcount();
    };
    hooks["host_fs_write_text"] = [&](CPU &e) -> int {
        if (selfTest) throw std::runtime_error("Unexpected file write during pointer test");
        if (text(e,e.regs[10]) != "/sd/notes.txt") return -1;
        auto contents = text(e,e.regs[11]);
        if (contents.size() > 2048) return -1;
        std::string temp = std::string(argv[2]) + ".tmp";
        std::ofstream out(temp, std::ios::binary);
        out << contents;
        out.close();
        if (!out || std::rename(temp.c_str(),argv[2])) return -1;
        savedNote = contents;
        return contents.size();
    };
    hooks["host_bind_pointer"] = [&](CPU &e) { pointer = e.regs[10]; return 0; };
    hooks["host_bind_key"] = [&](CPU &e) { key = e.regs[10]; return 0; };
    int interval = 500;
    hooks["host_bind_tick"] = [&](CPU &e) { tick = e.regs[10]; interval = 500; return 0; };
    hooks["host_bind_interval"] = [&](CPU &e) {
        tick = e.regs[10];
        interval = std::clamp(int32_t(e.regs[11]), 20, 60000);
        return 0;
    };
    hooks["host_bind_button"] = [&](CPU &e) {
        buttons[{e.regs[10],e.regs[11]}] = e.regs[12];
        return 0;
    };
    hooks["host_app_run"] = [&](CPU &) { running = true; return 0; };
    hooks["host_app_quit"] = [&](CPU &) { quit = true; return 0; };
    auto draw = [&](std::string name, int count, int label = -1) {
        hooks[name] = [=](CPU &e) {
            std::cout << name;
            for (int i=0; i<count; ++i) {
                std::cout << ' ';
                if (i == label) hexText(text(e,e.regs[10+i]));
                else std::cout << int32_t(e.regs[10+i]);
            }
            std::cout << '\n';
            return 0;
        };
    };
    draw("draw_window",6,4);
    draw("draw_text",5,2);
    draw("draw_button",8,4);
    draw("draw_rect",5);
    draw("fill_rect",5);
    draw("draw_line",6);
    draw("play_beep",2);
    for (const auto &r : assembler.get_relocations()) {
        if (r.type != 18 && r.type != 19) continue;
        if (r.offset + 8 > image.size()) throw std::runtime_error("Invalid call relocation");
        cpu.patchCall(r.offset,r.symbol);
    }
    // Suspend main inside app.run. Callbacks share globals and run below
    // its live stack frame. Resume main on close so cleanup still runs.
    auto execute = [&](bool startup) {
        for (int i=0; i<5000000; ++i) {
            if (cpu.pc == (CPU::EXIT_TRAP & ~1U) || cpu.pc == CPU::EXIT_TRAP) return;
            if (cpu.halted || cpu.regs[2] < stackFloor)
                throw std::runtime_error("Invalid RV32 state at " + std::to_string(cpu.pc));
            auto hook = cpu.hostHooks.find(cpu.pc);
            if (hook != cpu.hostHooks.end() && !hooks.count(hook->second))
                throw std::runtime_error("Unsupported host call " + hook->second);
            cpu.step();
            if (startup && running) return;
        }
        throw std::runtime_error("RV32 event exceeded instruction limit");
    };
    cpu.pc = assembler.get_symbols().at("main").offset;
    execute(true);
    if (selfTest) {
        if (running) throw std::runtime_error("Missing pointer self-test");
        return int32_t(cpu.regs[10]);
    }
    if (!running) throw std::runtime_error("Application exited before app.run");
    std::string line;
    while (!quit) {
        if (noteBuffer) {
            bool changed = text(cpu, noteBuffer) != savedNote;
            if (changed != dirty) std::cout << "dirty " << changed << '\n';
            dirty = changed;
        }
        std::cout << "ready " << (tick ? interval : 0) << std::endl;
        if (!std::getline(std::cin,line)) break;
        std::istringstream input(line);
        std::string op;
        int x = 0, y = 0;
        input >> op >> now >> x >> y;
        Address cb = 0;
        if (op == "quit") break;
        int phase = op == "down" ? 1 : op == "up" ? 2 : op == "move" ? 3 : 0;
        if (phase) cb = pointer;
        if (op == "key") cb = key;
        if (op == "tick") cb = tick;
        if (op == "click") {
            auto it = buttons.find({x,y});
            if (it != buttons.end()) cb = it->second;
        }
        if (!cb) continue;
        auto savedPC = cpu.pc;
        uint32_t regs[32], fp[32];
        std::memcpy(regs,cpu.regs,sizeof regs);
        std::memcpy(fp,cpu.fregs,sizeof fp);
        cpu.regs[1] = CPU::EXIT_TRAP;
        cpu.regs[10] = phase ? phase : x;
        if (phase) {
            cpu.regs[11] = x;
            cpu.regs[12] = y;
        }
        cpu.pc = cb;
        execute(false);
        std::memcpy(cpu.regs,regs,sizeof regs);
        std::memcpy(cpu.fregs,fp,sizeof fp);
        cpu.pc = savedPC;
    }
    execute(false);
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << std::endl;
    return 1;
}
