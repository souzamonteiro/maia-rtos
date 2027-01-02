#include "module.hpp"
#include "emulator_rv32.hpp"
#include "guest_clock.hpp"
#include <maia/exec/elf_validator.h>
#include <fstream>
#include <iterator>

namespace {
using Bytes = std::vector<uint8_t>;
void reject(const Bytes &file) {
    try {
        parseModule(file);
    } catch (const std::runtime_error &) {
        return;
    }
    throw std::runtime_error("Invalid module accepted");
}

void checkClock() {
    maiascript::EmulatorRV32 cpu;
    maiascript::guest::Clock clock;
    clock.install(cpu);
    auto call = [&](const char *name) { return uint32_t(cpu.hostFunctions.at(name)(cpu)); };
    cpu.instructionCount = (1ULL << 32) + 42;
    if (call("cycles") != 42 || call("rdcycle") != 42)
        throw std::runtime_error("Cycle aliases must expose the low instruction word");
    clock.advanceTo(0x70000000U);
    clock.advanceTo(0xe0000000U);
    clock.advanceTo(0xffff0000U);
    auto before = call("millis");
    clock.advanceTo(1000);
    auto after = call("millis");
    if (before < 0xffff0000U || after < 1000 || after > 0x10000U)
        throw std::runtime_error("Clock did not follow timestamp wrap");
    clock.advanceTo(50);
    if (call("millis") < after) throw std::runtime_error("Stale event reversed the clock");
    for (auto name : {"delay_ms", "sleep_ms"}) {
        cpu.regs[10] = 5;
        auto start = call("millis");
        call(name);
        if (call("millis") - start < 5) throw std::runtime_error("Delay returned early");
        cpu.regs[10] = UINT32_MAX;
        try {
            call(name);
        } catch (const std::runtime_error &) {
            continue;
        }
        throw std::runtime_error("Invalid delay accepted");
    }
}

void checkAccess(uint32_t instruction, uint32_t address, bool valid) {
    maiascript::EmulatorRV32 cpu;
    cpu.loadCode(reinterpret_cast<const uint8_t *>(&instruction),4);
    cpu.regs[1] = address;
    cpu.step();
    if (cpu.halted == valid) throw std::runtime_error("Incorrect memory access boundary");
}
}

int main(int argc, char **argv) try {
    if (argc!=2) return 1;
    checkClock();
    std::ifstream input(argv[1], std::ios::binary);
    Bytes file(std::istreambuf_iterator<char>(input), {});
    auto image = parseModule(file);
    if (image.calls.empty()) throw std::runtime_error("Missing calculator imports");
    reject(Bytes(file.begin(),file.begin()+sizeof(Elf32_Ehdr)));
    auto bad = file;
    bad[offsetof(Elf32_Ehdr,e_machine)] = 0;
    reject(bad);
    Elf32_Ehdr header;
    std::memcpy(&header,file.data(),sizeof header);
    for (unsigned i=0; i<header.e_shnum; ++i) {
        Elf32_Shdr s;
        std::memcpy(&s,file.data()+header.e_shoff+i*sizeof s,sizeof s);
        if (s.sh_type != SHT_RELA || !s.sh_size) continue;
        for (unsigned field : {0u,4u,5u}) {
            bad = file;
            bad[s.sh_offset+field] = 0xff;
            if (field==5) bad[s.sh_offset+6] = 0xff;
            reject(bad);
        }
    }
    // All instructions use x1 as base with zero displacement.
    auto end = maiascript::EmulatorRV32::MEM_SIZE;
    for (unsigned op : {0x9083,0xd083,0x9023}) {
        checkAccess(op,end-2,true);
        checkAccess(op,end-1,false);
    }
    for (unsigned op : {0xa083,0xa023,0xa087,0xa027}) {
        checkAccess(op,end-4,true);
        checkAccess(op,end-3,false);
        checkAccess(op,0xffffffff,false);
    }
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
