// Host services and callback dispatch for trusted MaiaScript applications.
#include "emulator_rv32.hpp"
#include "guest_printf.hpp"
#include "guest_clock.hpp"
#include "runtime.hpp"
#include "sd.hpp"
#include "kv.hpp"
#include <set>
#include <algorithm>
#include <cmath>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <filesystem>
#include <map>

namespace desktop {

using CPU = maiascript::EmulatorRV32;
using Address = uint32_t;

// Only form a host pointer after validating the entire nonempty guest span.
static uint8_t *guestSpan(CPU &cpu, Address start, uint32_t count) {
    if (!start || start >= cpu.memory.size() || count > cpu.memory.size() - start)
        throw std::runtime_error("Invalid guest buffer range");
    return cpu.memory.data() + start;
}

static Address transferBytes(CPU &cpu, bool move) {
    Address dst = cpu.regs[10], src = cpu.regs[11], count = cpu.regs[12];
    if (!count) return dst;
    auto out = guestSpan(cpu, dst, count);
    auto in = guestSpan(cpu, src, count);
    if (move) {
        std::memmove(out, in, count);
    } else {
        if ((dst > src ? dst - src : src - dst) < count)
            throw std::runtime_error("Overlapping memcpy ranges");
        std::memcpy(out, in, count);
    }
    return dst;
}

// Validate only the bytes the loader reads, including a NUL if present.
// Check the entire destination and source before modifying guest memory.
static Address copyText(CPU &cpu) {
    Address dst = cpu.regs[10], src = cpu.regs[11], count = cpu.regs[12];
    if (!dst || !count) return dst;
    auto out = guestSpan(cpu, dst, count);
    uint32_t length = 0;
    if (src) {
        auto in = guestSpan(cpu, src, 1);
        size_t available = std::min<size_t>(count, cpu.memory.size() - src);
        length = uint32_t(std::find(in, in + available, 0) - in);
        if (length == available && length < count)
            throw std::runtime_error("Invalid guest buffer range");
        uint32_t read = length + (length < count);
        if (dst < src + read && src < dst + count)
            throw std::runtime_error("Overlapping strncpy ranges");
        std::memcpy(out, in, length);
    }
    std::memset(out + length, 0, count - length);
    return dst;
}

using maiascript::guest::textLength;
using maiascript::guest::text;
using maiascript::guest::formatConsole;

bool Backend::console(const std::string &bytes) {
    std::cout.write(bytes.data(), bytes.size()).flush();
    return bool(std::cout);
}

// Match the loader's unsigned byte comparisons. Stop at the first difference,
// NUL or byte limit, even when a bounded span ends at the last guest byte.
static int compareText(const CPU &cpu, Address a, Address b, uint32_t limit) {
    if (!limit || (!a && !b)) return 0;
    if (!a) return -1;
    if (!b) return 1;
    while (limit--) {
        if (a >= cpu.memory.size() || b >= cpu.memory.size())
            throw std::runtime_error("Invalid text address");
        int left = cpu.memory[a++], right = cpu.memory[b++];
        if (!left || left != right) return left - right;
    }
    return 0;
}

int run(const Image &image, Backend &backend, const char *notesPath, bool selfTest,
        const SdRoot *sd, const SdRoot *kvDirectory) {
    CPU cpu;
    cpu.loadCode(image.bytes.data(), image.bytes.size());
    Address heap = (image.bytes.size() + 15) & ~15U;
    const Address stackFloor = CPU::STACK_TOP - 12288;
    if (heap >= stackFloor) throw std::runtime_error("Application exceeds RV32 memory budget");
    Address key = 0, tick = 0, pointer = 0;
    bool running = false, quit = false;
    std::map<std::pair<int,int>, Address> buttons;
    auto &hooks = cpu.hostFunctions;
    // New and delete in the gallery repeatedly open and close the dialog.
    // Reuse exact-size slots, leaving the application stack undisturbed.
    std::map<Address, Address> allocated;
    std::multimap<Address, Address> available;
    auto allocate = [&](CPU &e, Address size) -> Address {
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
    hooks["malloc"] = [&](CPU &e) { return allocate(e,e.regs[10]); };
    Address noteBuffer = 0, nameBuffer = 0, emptyString = 0;
    std::set<Address> kvValues;
    auto release = [&](CPU &e) {
        if (!e.regs[10]) return 0;
        if (e.regs[10] == nameBuffer || e.regs[10] == emptyString)
            throw std::runtime_error("Cannot free borrowed file service strings");
        if (e.regs[10] == noteBuffer) noteBuffer = 0;
        auto slot = allocated.find(e.regs[10]);
        if (slot == allocated.end()) throw std::runtime_error("Invalid RV32 free");
        available.emplace(slot->second, slot->first);
        allocated.erase(slot);
        return 0;
    };
    hooks["free"] = [&](CPU &e) {
        if (kvValues.count(e.regs[10])) throw std::runtime_error("Use kv.freeText for KV values");
        return release(e);
    };
    hooks["display_sync"] = [](CPU &) { return 0; };
    hooks["host_has_arg"] = [&](CPU &e) {
        return selfTest && text(e, e.regs[10]) == "--pointer-test";
    };
    hooks["memcpy"] = [](CPU &e) { return transferBytes(e, false); };
    hooks["memmove"] = [](CPU &e) { return transferBytes(e, true); };
    hooks["memset"] = [](CPU &e) {
        Address dst = e.regs[10], count = e.regs[12];
        if (count) std::memset(guestSpan(e, dst, count), e.regs[11] & 255, count);
        return dst;
    };
    hooks["memcmp"] = [](CPU &e) {
        Address count = e.regs[12];
        if (!count) return 0;
        auto left = guestSpan(e, e.regs[10], count);
        auto right = guestSpan(e, e.regs[11], count);
        return std::memcmp(left, right, count);
    };
    hooks["print"] = [&](CPU &e) {
        if (e.regs[10]) backend.console(text(e, e.regs[10]));
        return 0;
    };
    hooks["println"] = [&](CPU &e) {
        backend.console(e.regs[10] ? text(e, e.regs[10]) + "\n" : "\n");
        return 0;
    };
    hooks["print_int"] = [&](CPU &e) {
        backend.console(std::to_string(int32_t(e.regs[10])) + "\n");
        return 0;
    };
    hooks["puts"] = [&](CPU &e) {
        if (!e.regs[10]) throw std::runtime_error("Null puts string");
        return backend.console(text(e, e.regs[10]) + "\n") ? 0 : -1;
    };
    hooks["printf"] = [&](CPU &e) {
        auto bytes = formatConsole(e);
        return backend.console(bytes) ? int(bytes.size()) : -1;
    };
    hooks["strncpy"] = copyText;
    hooks["strlen"] = [](CPU &e) -> int {
        Address start = e.regs[10];
        return start ? int(textLength(e, start)) : 0;
    };
    hooks["strcmp"] = [](CPU &e) { return compareText(e, e.regs[10], e.regs[11], UINT32_MAX); };
    hooks["strncmp"] = [](CPU &e) { return compareText(e, e.regs[10], e.regs[11], e.regs[12]); };
    hooks["powf"] = [](CPU &e) {
        float a, b;
        std::memcpy(&a, &e.fregs[10], 4);
        std::memcpy(&b, &e.fregs[11], 4);
        float result = std::pow(a, b);
        std::memcpy(&e.fregs[10], &result, 4);
        return 0;
    };
    // The board lends a single directory name buffer until the next name lookup.
    auto guestString = [&](CPU &e, const std::string &value, bool borrowed) {
        if (borrowed && !nameBuffer) nameBuffer = allocate(e,256);
        Address dest = borrowed ? nameBuffer : allocate(e,Address(value.size()+1));
        std::copy(value.begin(),value.end(),e.memory.begin()+dest);
        e.memory[dest+value.size()] = 0;
        return dest;
    };
    Settings settings(kvDirectory);
    int lastGet = MAIA_KV_OK;
    bool usedKV = false;
    auto keyText = [&](CPU &e) {
        usedKV = true;
        return e.regs[10] ? text(e,e.regs[10]) : std::string{};
    };
    hooks["host_kv_set_text"] = [&](CPU &e) -> int {
        auto key = keyText(e);
        if (!e.regs[11]) return MAIA_KV_INVALID;
        return settings.set(key,text(e,e.regs[11]));
    };
    hooks["host_kv_contains_text"] = [&](CPU &e) { return settings.contains(keyText(e)); };
    hooks["host_kv_delete_text"] = [&](CPU &e) { return settings.remove(keyText(e)); };
    hooks["host_kv_get_text"] = [&](CPU &e) -> int {
        std::string value;
        lastGet = settings.get(keyText(e),value);
        if (lastGet != MAIA_KV_OK) return 0;
        Address bytes = (Address(value.size())+8U) & ~7U;
        if (bytes > stackFloor-heap && !available.count(bytes)) {
            lastGet = MAIA_KV_NO_SPACE;
            return 0;
        }
        Address ptr = guestString(e,value,false);
        kvValues.insert(ptr);
        return ptr;
    };
    hooks["host_kv_last_get_error"] = [&](CPU &) { return lastGet; };
    hooks["host_kv_free_text"] = [&](CPU &e) {
        if (e.regs[10] && !kvValues.erase(e.regs[10]))
            throw std::runtime_error("Invalid kv.freeText pointer");
        return release(e);
    };
    hooks["host_fs_exists"] = [&](CPU &e) {
        return sd && sd->exists(text(e,e.regs[10]));
    };
    hooks["host_fs_read_text"] = [&](CPU &e) {
        if (sd) {
            std::vector<char> data(stackFloor-heap);
            int n = sd->read(text(e,e.regs[10]),data.data(),data.size(),true);
            if (n > 0) return guestString(e,std::string(data.data(),n),false);
        }
        if (!emptyString) emptyString = allocate(e,1);
        return emptyString;
    };
    // One sorted snapshot per count, so indexed browsing scans the card once.
    std::string listedPath;
    std::vector<SdRoot::Entry> entries;
    auto refresh = [&](CPU &e) {
        listedPath = text(e,e.regs[10]);
        entries = sd->list(listedPath);
    };
    hooks["host_fs_remove"] = [&](CPU &e) {
        listedPath.clear();
        return sd ? sd->remove(text(e,e.regs[10])) : -1;
    };
    hooks["host_fs_list_count"] = [&](CPU &e) {
        if (!sd) return 0;
        refresh(e);
        return int(entries.size());
    };
    auto item = [&](CPU &e) {
        if (sd) {
            if (listedPath.empty() || listedPath != text(e,e.regs[10])) refresh(e);
            if (e.regs[11] < entries.size()) return entries[e.regs[11]];
        }
        return SdRoot::Entry{"",false};
    };
    hooks["host_fs_list_item_name"] = [&](CPU &e) {
        return guestString(e,item(e).name,true);
    };
    hooks["host_fs_list_item_is_dir"] = [&](CPU &e) { return item(e).directory; };
    // Notes keeps the loaded text in this buffer throughout app.run.
    // Cursor moves and layout changes redraw the editor without edits.
    std::string savedNote;
    bool dirty = false;
    hooks["host_fs_read_into"] = [&](CPU &e) -> int {
        if (selfTest) throw std::runtime_error("Unexpected file read during pointer test");
        Address dest = e.regs[11], capacity = e.regs[12];
        if (!dest || !capacity || capacity > CPU::MEM_SIZE || dest > CPU::MEM_SIZE-capacity)
            return -1;
        auto path = text(e,e.regs[10]);
        if (sd) {
            int n = sd->read(path,reinterpret_cast<char *>(e.memory.data()+dest),capacity,false);
            if (n >= 0 && path == "/sd/notes.txt" && capacity == 2050) {
                if (n > 2048 || text(e,dest).size() != size_t(n)) return -1;
                noteBuffer = dest;
                savedNote = text(e,dest);
            }
            return n;
        }
        if (!notesPath || path != "/sd/notes.txt" || capacity != 2050) return -1;
        noteBuffer = dest;
        savedNote.clear();
        std::ifstream in(std::filesystem::u8path(notesPath), std::ios::binary);
        if (!in) {
            if (errno != ENOENT) return -1;
            e.memory[dest] = 0;
            return 0;
        }
        in.read(reinterpret_cast<char *>(e.memory.data()+dest), capacity-1);
        if (in.bad() || in.gcount() > 2048) return -1;
        e.memory[dest+in.gcount()] = 0;
        savedNote = text(e, dest);
        if (savedNote.size() != size_t(in.gcount())) return -1;
        return in.gcount();
    };
    hooks["host_fs_write_text"] = [&](CPU &e) -> int {
        if (selfTest) throw std::runtime_error("Unexpected file write during pointer test");
        auto path = text(e,e.regs[10]);
        auto contents = text(e,e.regs[11]);
        if (sd) {
            if (path == "/sd/notes.txt" && noteBuffer && contents.size() > 2048) return -1;
            listedPath.clear();
            int n = sd->write(path,contents);
            if (n >= 0 && path == "/sd/notes.txt") savedNote = contents;
            return n;
        }
        if (!notesPath || path != "/sd/notes.txt" || contents.size() > 2048 ||
            !replaceText(std::filesystem::u8path(notesPath),contents)) return -1;
        savedNote = contents;
        return contents.size();
    };
    Touch touch;
    bool pointerCallback = false;
    hooks["touch_poll"] = [&](CPU &) {
        if (!pointerCallback && !backend.pollTouch(touch)) return -1;
        return touch.pressed ? 1 : 0;
    };
    hooks["touch_x"] = [&](CPU &) { return touch.x; };
    hooks["touch_y"] = [&](CPU &) { return touch.y; };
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
        hooks[name] = [=, &backend](CPU &e) {
            int32_t args[8]{};
            for (int i=0; i<count; ++i) args[i] = int32_t(e.regs[10+i]);
            backend.draw(name, args, count, label, label < 0 ? "" : text(e,args[label]));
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
    bool importsRun = false;
    for (const auto &r : image.calls) {
        if (r.symbol == "host_app_run") importsRun = true;
        if (r.offset > image.bytes.size() || image.bytes.size() - r.offset < 8)
            throw std::runtime_error("Invalid call relocation");
        cpu.patchCall(r.offset, r.symbol);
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
    maiascript::guest::Clock clock;
    clock.install(cpu);
    cpu.pc = image.entry;
    execute(true);
    if (selfTest) {
        if (running) throw std::runtime_error("Missing pointer self-test");
        return int32_t(cpu.regs[10]);
    }
    if (!running && (!importsRun || sd || kvDirectory || usedKV)) return int32_t(cpu.regs[10]);
    if (!running) throw std::runtime_error("Application exited before app.run");
    while (!quit) {
        if (noteBuffer) {
            bool changed = text(cpu, noteBuffer) != savedNote;
            if (changed != dirty) backend.dirty(changed);
            dirty = changed;
        }
        auto event = backend.next(tick ? interval : 0);
        const auto &op = event.op;
        clock.advanceTo(event.time);
        int x = event.x, y = event.y;
        Address cb = 0;
        if (op == "quit") break;
        int phase = op == "down" ? 1 : op == "up" ? 2 : op == "move" ? 3 : 0;
        if (phase) {
            // Update polling state even without a registered callback.
            // Like the Tab5, queries keep the last pressed coordinates on release.
            if (phase == 2) touch.pressed = false;
            else touch = {x, y, true};
            cb = pointer;
        }
        if (op == "key") cb = key;
        if (op == "tick") cb = tick;
        if (op == "click") {
            auto it = buttons.find({x,y});
            if (it == buttons.end()) continue;
            cb = it->second;
        } else if (!cb) continue;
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
        // Keep a queued gesture coherent even if SDL has a newer sample.
        pointerCallback = phase != 0;
        execute(false);
        pointerCallback = false;
        std::memcpy(cpu.regs,regs,sizeof regs);
        std::memcpy(cpu.fregs,fp,sizeof fp);
        cpu.pc = savedPC;
    }
    execute(false);
    return 0;
}
}
