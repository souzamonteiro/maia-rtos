#pragma once

#include "emulator_rv32.hpp"
#include <chrono>
#include <thread>

namespace maiascript::guest {

// One clock per module execution. Keep it alive while the CPU runs.
class Clock {
    using Host = std::chrono::steady_clock;
    Host::time_point start = Host::now();
    uint32_t offset = 0;

    static int32_t wait(EmulatorRV32 &cpu) {
        uint32_t ms = cpu.regs[10];
        if (ms > INT32_MAX) throw std::runtime_error("Invalid guest delay");
        if (ms) std::this_thread::sleep_for(std::chrono::milliseconds(ms));
        return 0;
    }

    static int32_t cycles(EmulatorRV32 &cpu) {
        return int32_t(cpu.getCycleCount());
    }

public:
    uint32_t millis() const {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Host::now() - start);
        return offset + uint32_t(elapsed.count());
    }

    // Scripted backends may jump ahead. A stale event cannot undo a sleep.
    // Timestamps are modulo 2^32, with forward steps below half the range.
    void advanceTo(uint32_t timestamp) {
        uint32_t delta = timestamp - millis();
        if (delta <= INT32_MAX) offset += delta;
    }

    void install(EmulatorRV32 &cpu) {
        auto &hooks = cpu.hostFunctions;
        hooks["millis"] = [this](EmulatorRV32 &) { return int32_t(millis()); };
        hooks["cycles"] = cycles;
        hooks["rdcycle"] = cycles;
        hooks["delay_ms"] = wait;
        hooks["sleep_ms"] = wait;
    }
};

} // namespace maiascript::guest
