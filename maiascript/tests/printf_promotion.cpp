// Check the generated helper directly so printf rounding cannot hide lost bits.
#include "emulator_rv32.hpp"
#include "riscv_asm.hpp"
#include <cmath>
#include <fstream>
#include <iterator>
#include <random>

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    std::ifstream source(argv[1]);
    maia::riscv::Assembler assembler;
    if (!assembler.assemble_string(std::string(std::istreambuf_iterator<char>(source), {}))) return 1;
    auto data = assembler.get_image_binary();
    maiascript::EmulatorRV32 cpu;
    cpu.loadCode(data.data(), data.size());
    auto entry = assembler.get_symbols().at(".Lpromote").offset;
    auto check = [&](uint32_t raw) {
        float input;
        std::memcpy(&input, &raw, sizeof(input));
        double reference = input;
        uint64_t expected;
        std::memcpy(&expected, &reference, sizeof(expected));
        cpu.regs[5] = raw; // t0
        cpu.run(entry, 256);
        uint64_t actual = cpu.regs[5] | (uint64_t(cpu.regs[6]) << 32);
        if (std::isnan(input)) {
            // A host conversion may quiet a signaling NaN.
            if ((actual & 0x7ff0000000000000ULL) == 0x7ff0000000000000ULL &&
                (actual & 0xfffffffffffffULL)) return;
        } else if (actual == expected) {
            return;
        }
        std::cerr << "Promotion failed for 0x" << std::hex << raw << ", got 0x" << actual << '\n';
        throw std::runtime_error("Invalid binary64 result");
    };
    for (uint32_t bits : {0U, 1U, 2U, 0x7fffffU, 0x800000U, 0x7f7fffffU, 0x7f800000U, 0x7fc00000U}) {
        check(bits);
        check(bits | 0x80000000U);
    }
    std::mt19937 rng(42);
    for (int i = 0; i < 100000; ++i) check(rng());
    std::cout << "PASS 100016 binary32 promotions\n";
}
