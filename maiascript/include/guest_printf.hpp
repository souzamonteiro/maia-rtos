#pragma once

#include "emulator_rv32.hpp"
#include <algorithm>
#include <iomanip>
#include <locale>
#include <sstream>

namespace maiascript::guest {

inline size_t textLength(const EmulatorRV32 &cpu, uint32_t p) {
    if (p >= cpu.memory.size()) throw std::runtime_error("Invalid text address");
    auto first = cpu.memory.begin() + p;
    auto last = std::find(first, cpu.memory.end(), 0);
    if (last == cpu.memory.end()) throw std::runtime_error("Unterminated string");
    return size_t(last - first);
}

inline std::string text(EmulatorRV32 &cpu, uint32_t p) {
    auto length = textLength(cpu, p);
    return std::string(cpu.memory.begin() + p, cpu.memory.begin() + p + length);
}

// Decode RV32 arguments explicitly. Guest format strings never reach host printf.
inline std::string formatConsole(EmulatorRV32 &cpu) {
    if (!cpu.regs[10]) throw std::runtime_error("Null printf format");
    const auto format = text(cpu, cpu.regs[10]);
    std::string output;
    // a0 is the format. The first spilled variadic word lives at 0(sp).
    unsigned slot = 1;
    auto word = [&]() -> uint32_t {
        unsigned index = slot++;
        if (index < 8) return cpu.regs[10 + index];
        uint64_t at = uint64_t(cpu.regs[2]) + 4 * (index - 8);
        if (at + 4 > cpu.memory.size()) throw std::runtime_error("Invalid printf stack");
        const auto *p = cpu.memory.data() + at;
        return p[0] | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
    };
    size_t pos = 0;
    auto number = [&](int limit) {
        int n = 0;
        while (pos < format.size() && format[pos] >= '0' && format[pos] <= '9') {
            n = n * 10 + (format[pos++] - '0');
            if (n > limit) throw std::runtime_error("Excessive printf width or precision");
        }
        return n;
    };
    unsigned arguments = 0;
    while (pos < format.size()) {
        char ch = format[pos++];
        if (ch != '%') {
            output += ch;
            continue;
        }
        if (format[pos] == '%') {
            ++pos;
            output += '%';
            continue;
        }
        if (++arguments > 7) throw std::runtime_error("Too many printf arguments");
        bool zero = format[pos] == '0';
        int width = number(256);
        int precision = 6;
        if (format[pos] == '.') {
            ++pos;
            precision = number(9);
            if (format[pos] != 'f') throw std::runtime_error("Expected printf float precision");
        }
        if (pos == format.size()) throw std::runtime_error("Incomplete printf format");
        std::ostringstream field;
        field.imbue(std::locale::classic());
        if (zero) field << std::internal << std::setfill('0');
        field << std::setw(width);
        switch (format[pos++]) {
            case 'i': case 'd': field << int32_t(word()); break;
            case 'u': field << word(); break;
            case 'x': field << std::hex << word(); break;
            case 'X': field << std::uppercase << std::hex << word(); break;
            case 'c': field << char(word()); break;
            case 's': {
                auto ptr = word();
                if (!ptr) throw std::runtime_error("Null printf string");
                field << text(cpu, ptr);
                break;
            }
            case 'f': {
                slot = (slot + 1) & ~1U;
                uint64_t bits = word();
                bits |= uint64_t(word()) << 32;
                double value;
                static_assert(sizeof(value) == sizeof(bits), "Expected binary64");
                std::memcpy(&value, &bits, sizeof(value));
                field << std::fixed << std::setprecision(precision) << value;
                break;
            }
            default: throw std::runtime_error("Unsupported printf format");
        }
        output += field.str();
    }
    return output;
}

} // namespace maiascript::guest
