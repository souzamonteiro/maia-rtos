#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <cassert>
#include <cmath>

#include "ast.hpp"
#include "parser.hpp"
#include "codegen_riscv.hpp"
#include "emulator_rv32.hpp"

#include "../../assembler/include/riscv_asm.hpp"
#include "../../assembler/include/riscv_disasm.hpp"

int main() {
    std::vector<std::pair<std::string, int32_t>> testCases = {
        {"01_return", 42},
        {"02_arithmetic", 38},
        {"03_branch", 9},
        {"04_loop", 15},
        {"05_function_call", 36},
        {"06_memory", 9},
        {"07_bitwise", 53},
        {"08_recursion", 120},
        {"09_strings", 77},
        {"10_struct", 42},
        {"11_arrays", 150},
        {"12_float", 42},
        {"13_extern", 100},
        {"14_profiling", 42},
        {"15_classes", 2},
        {"16_heap_objects", 43},
        {"17_printf", 42},
        {"18_namespaces", 70},
        {"19_include_modules", 86},
        {"20_defer_stmt", 42},
        {"21_result_try_operator", 42},
        {"22_gui_app", 42},
        {"23_gui_layout_widgets", 42},
        {"24_text_editor_fs", 42},
        {"25_events_canvas", 42},
        {"26_direct_lvgl", 42},
        {"27_wifi_net", 42},
        {"28_storage_usb", 42},
        {"29_audio_sound", 42},
        {"30_hardware_i2c", 42},
        {"31_scientific_math", 42},
        {"32_scicalc_input", 42},
        {"33_maia_kv", 42},
        {"34_alarm_input", 42}
    };

    std::string basePath = "/Volumes/External_SSD/Documentos/Projects/maia-rtos/maiascript/tests/pairs/";
    int passed = 0;

    std::cout << "=================================================================\n";
    std::cout << "MAIASCRIPT -> MAIAASM -> EMULATOR END-TO-END VERIFICATION SUITE\n";
    std::cout << "=================================================================\n";

    maiascript::CodegenRISCV codegen;

    for (const auto& tc : testCases) {
        const std::string& name = tc.first;
        int32_t expectedA0 = tc.second;
        std::string msPath = basePath + name + "/main.ms";

        std::cout << "TEST [" << name << "]: ";

        // 1. Parse MaiaScript source
        std::string parseErr;
        auto prog = maiascript::Parser::parseFile(msPath, parseErr);
        if (!prog) {
            std::cout << "FAIL (Parse error: " << parseErr << ")\n";
            continue;
        }

        const bool calculator = name == "32_scicalc_input";
        const bool alarm = name == "34_alarm_input";
        if (calculator || alarm) {
            // Exercise the real application's handlers without launching its GUI.
            auto app = maiascript::Parser::parseFile(basePath + "../../apps/" + (calculator ? "scicalc" : "alarm") + "/main.ms", parseErr);
            if (!app) { std::cout << "FAIL (App parse: " << parseErr << ")\n"; continue; }
            for (auto& declaration : app->decls) {
                auto function = maiascript::ast_cast<maiascript::FunctionDecl>(declaration);
                if (function && function->name == "main") function->name = "app_ui_main";
            }
            prog->decls.insert(prog->decls.begin(), app->decls.begin(), app->decls.end());
            prog->namespaces.insert(app->namespaces.begin(), app->namespaces.end());
        }

        // 2. Generate RISC-V assembly
        std::string asmCode = codegen.generateAssembly(prog);
        if (asmCode.empty()) {
            std::cout << "FAIL (Codegen produced empty assembly)\n";
            continue;
        }

        // 3. Assemble with MaiaASM
        maia::riscv::Assembler assembler;
        if (!assembler.assemble_string(asmCode)) {
            std::cout << "FAIL (MaiaASM assembly error):\n";
            for (const auto& diag : assembler.get_diagnostics()) {
                std::cout << "  " << diag.message << " (line " << diag.line << ")\n";
            }
            continue;
        }

        std::vector<uint8_t> machineCode = assembler.get_image_binary();

        // 4. Find entry point for "main"
        uint32_t mainOffset = 0;
        const auto& symbols = assembler.get_symbols();
        auto it = symbols.find("main");
        if (it != symbols.end()) {
            mainOffset = it->second.offset;
        }

        // 5. Execute in RV32 emulator
        maiascript::EmulatorRV32 emu;
        emu.loadCode(machineCode.data(), machineCode.size(), 0);

        // Register host test mock functions
        emu.registerHostFunction("add_host", [](maiascript::EmulatorRV32& e) -> int32_t {
            int32_t a = (int32_t)e.regs[10];
            int32_t b = (int32_t)e.regs[11];
            return a + b;
        });
        emu.registerHostFunction("multiply_host", [](maiascript::EmulatorRV32& e) -> int32_t {
            int32_t a = (int32_t)e.regs[10];
            int32_t b = (int32_t)e.regs[11];
            return a * b;
        });
        emu.registerHostFunction("cycles", [](maiascript::EmulatorRV32& e) -> int32_t {
            return (int32_t)e.getCycleCount();
        });
        // Reset for every guest. Large UI examples extend past 0x4000.
        static uint32_t s_test_heap;
        s_test_heap = (machineCode.size() + 15U) & ~15U;
        if (s_test_heap < 0x4000U) s_test_heap = 0x4000U;
        emu.registerHostFunction("malloc", [](maiascript::EmulatorRV32& e) -> int32_t {
            uint32_t sz = e.regs[10];
            if (s_test_heap > e.regs[2] || sz > e.regs[2] - s_test_heap) return 0;
            sz = (sz + 7) & ~7;
            uint32_t a = s_test_heap;
            s_test_heap += sz;
            return (int32_t)a;
        });
        emu.registerHostFunction("powf", [](maiascript::EmulatorRV32& e) -> int32_t {
            float base, exponent;
            std::memcpy(&base, &e.fregs[10], 4);
            std::memcpy(&exponent, &e.fregs[11], 4);
            float result = std::pow(base, exponent);
            std::memcpy(&e.fregs[10], &result, 4);
            return 0;
        });
        emu.registerHostFunction("free", [](maiascript::EmulatorRV32&) -> int32_t {
            return 0;
        });
        emu.registerHostFunction("draw_window", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        emu.registerHostFunction("draw_text", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        emu.registerHostFunction("draw_button", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        emu.registerHostFunction("draw_rect", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        emu.registerHostFunction("fill_rect", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        emu.registerHostFunction("draw_line", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        emu.registerHostFunction("display_sync", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        emu.registerHostFunction("touch_poll", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        emu.registerHostFunction("touch_x", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        emu.registerHostFunction("touch_y", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        emu.registerHostFunction("delay_ms", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        emu.registerHostFunction("host_bind_button", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        static int32_t s_app_exit_code = 0;
        emu.registerHostFunction("host_app_quit", [](maiascript::EmulatorRV32& e) -> int32_t {
            s_app_exit_code = (int32_t)e.regs[10];
            return 0;
        });
        emu.registerHostFunction("host_app_run", [](maiascript::EmulatorRV32&) -> int32_t {
            return s_app_exit_code;
        });

        static std::unordered_map<std::string, std::string> s_virtual_fs;
        s_virtual_fs["/home/notes.txt"] = "Hello MaiaRTOS!";
        static std::unordered_map<std::string, std::string> s_virtual_kv;
        static int32_t s_kv_last_get_error = 0;
        auto read_emu_string = [](maiascript::EmulatorRV32& e, uint32_t address) {
            std::string value;
            while (address < e.memory.size() && e.memory[address] != 0) {
                value += (char)e.memory[address++];
            }
            return value;
        };

        emu.registerHostFunction("host_fs_exists", [](maiascript::EmulatorRV32& e) -> int32_t {
            uint32_t path_ptr = e.regs[10];
            std::string path;
            while (path_ptr < e.memory.size() && e.memory[path_ptr] != 0) path += (char)e.memory[path_ptr++];
            return s_virtual_fs.count(path) ? 1 : 0;
        });

        emu.registerHostFunction("host_fs_read_text", [](maiascript::EmulatorRV32& e) -> int32_t {
            uint32_t path_ptr = e.regs[10];
            std::string path;
            while (path_ptr < e.memory.size() && e.memory[path_ptr] != 0) path += (char)e.memory[path_ptr++];
            if (s_virtual_fs.count(path)) {
                const std::string& content = s_virtual_fs[path];
                uint32_t str_addr = s_test_heap;
                for (char c : content) {
                    if (s_test_heap < e.memory.size()) e.memory[s_test_heap++] = (uint8_t)c;
                }
                if (s_test_heap < e.memory.size()) e.memory[s_test_heap++] = 0;
                s_test_heap = (s_test_heap + 7) & ~7;
                return (int32_t)str_addr;
            }
            return 0;
        });

        emu.registerHostFunction("host_fs_write_text", [](maiascript::EmulatorRV32& e) -> int32_t {
            uint32_t path_ptr = e.regs[10];
            uint32_t content_ptr = e.regs[11];
            std::string path;
            while (path_ptr < e.memory.size() && e.memory[path_ptr] != 0) path += (char)e.memory[path_ptr++];
            std::string content;
            while (content_ptr < e.memory.size() && e.memory[content_ptr] != 0) content += (char)e.memory[content_ptr++];
            s_virtual_fs[path] = content;
            return (int32_t)content.length();
        });

        emu.registerHostFunction("host_fs_remove", [](maiascript::EmulatorRV32& e) -> int32_t {
            uint32_t path_ptr = e.regs[10];
            std::string path;
            while (path_ptr < e.memory.size() && e.memory[path_ptr] != 0) path += (char)e.memory[path_ptr++];
            if (s_virtual_fs.count(path)) {
                s_virtual_fs.erase(path);
                return 0;
            }
            return -1;
        });
        if (name == "33_maia_kv") {
            emu.registerHostFunction("host_kv_set_text", [&](maiascript::EmulatorRV32& e) -> int32_t {
                std::string key = read_emu_string(e, e.regs[10]);
                std::string value = read_emu_string(e, e.regs[11]);
                s_virtual_kv[key] = value;
                return 0;
            });
            emu.registerHostFunction("host_kv_get_text", [&](maiascript::EmulatorRV32& e) -> int32_t {
                std::string key = read_emu_string(e, e.regs[10]);
                auto it = s_virtual_kv.find(key);
                if (it == s_virtual_kv.end()) {
                    s_kv_last_get_error = -3;
                    return 0;
                }
                s_kv_last_get_error = 0;
                uint32_t address = s_test_heap;
                if (address + it->second.size() + 1 >= e.memory.size()) {
                    s_kv_last_get_error = -5;
                    return 0;
                }
                for (char ch : it->second) e.memory[s_test_heap++] = (uint8_t)ch;
                e.memory[s_test_heap++] = 0;
                s_test_heap = (s_test_heap + 7) & ~7;
                return (int32_t)address;
            });
            emu.registerHostFunction("host_kv_last_get_error", [&](maiascript::EmulatorRV32&) -> int32_t {
                return s_kv_last_get_error;
            });
            emu.registerHostFunction("host_kv_free_text", [](maiascript::EmulatorRV32&) -> int32_t {
                return 0;
            });
            emu.registerHostFunction("host_kv_delete_text", [&](maiascript::EmulatorRV32& e) -> int32_t {
                std::string key = read_emu_string(e, e.regs[10]);
                return s_virtual_kv.erase(key) == 1U ? 0 : -3;
            });
            emu.registerHostFunction("host_kv_contains_text", [&](maiascript::EmulatorRV32& e) -> int32_t {
                std::string key = read_emu_string(e, e.regs[10]);
                return s_virtual_kv.count(key) != 0U ? 1 : 0;
            });
        }
        for (const char* symbol : {"print", "println", "print_int", "play_beep"}) {
            emu.registerHostFunction(symbol, [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        }
        bool debug = false;
        unsigned logs = 0;
        bool unexpected_log = false;
        emu.registerHostFunction("millis", [](maiascript::EmulatorRV32&) -> int32_t { return 0; });
        emu.registerHostFunction("test_enable_debug", [&](maiascript::EmulatorRV32&) -> int32_t {
            debug = true;
            return 0;
        });
        emu.registerHostFunction("host_has_arg", [&](maiascript::EmulatorRV32& e) -> int32_t {
            return debug && read_emu_string(e, e.regs[10]) == "--debug-usb";
        });
        emu.registerHostFunction("printf", [&](maiascript::EmulatorRV32& e) -> int32_t {
            if (calculator || alarm) {
                ++logs;
                if (!debug) unexpected_log = true;
            }
            uint32_t fmt_ptr = e.regs[10];
            int argIdx = 11;
            int fArgIdx = 0;
            int count = 0;
            while (fmt_ptr < e.memory.size() && e.memory[fmt_ptr] != 0) {
                char ch = (char)e.memory[fmt_ptr++];
                if (ch == '%' && fmt_ptr < e.memory.size()) {
                    char spec = (char)e.memory[fmt_ptr++];
                    if (spec == 'd' || spec == 'i') {
                        if (argIdx <= 17) argIdx++;
                    } else if (spec == 'u' || spec == 'x' || spec == 'X' || spec == 'c' || spec == 's') {
                        if (argIdx <= 17) argIdx++;
                    } else if (spec == 'f') {
                        if (fArgIdx < 8) fArgIdx++;
                    }
                }
                count++;
            }
            return count;
        });

        // Patch external calls from relocations
        for (const auto& r : assembler.get_relocations()) {
            if (r.type == 19 || r.type == 18) {
                emu.patchCall(r.offset, r.symbol);
            }
        }

        int32_t actualA0 = 0;
        try {
            actualA0 = emu.run(mainOffset, 200000);
        } catch (const std::exception& ex) {
            std::cout << "FAIL (Emulator runtime exception: " << ex.what() << ")\n";
            if (name == "32_scicalc_input") {
                std::cout << "PC=" << emu.pc << " SP=" << emu.regs[2] << " image=" << machineCode.size() << "\n";
                for (const auto& symbol : assembler.get_symbols()) {
                    if (symbol.second.offset <= emu.pc && emu.pc - symbol.second.offset < 100)
                        std::cout << "near " << symbol.first << "+" << emu.pc-symbol.second.offset << "\n";
                }
            }
            continue;
        }

        // 6. Verify result
        if (unexpected_log || (calculator && logs != 1) || (alarm && logs != 3)) {
            std::cout << "FAIL (unexpected USB logging, calls = " << logs << ")\n";
            continue;
        }
        if (actualA0 == expectedA0) {
            std::cout << "PASS (return a0 = " << actualA0
                      << ", " << emu.instructionCount << " instructions, "
                      << machineCode.size() << " bytes)\n";
            passed++;
        } else {
            std::cout << "FAIL (expected a0 = " << expectedA0
                      << ", got " << actualA0 << ")\n";
        }
    }

    std::cout << "=================================================================\n";
    std::cout << "RESULT: " << passed << "/" << testCases.size() << " tests passed.\n";
    std::cout << "=================================================================\n";

    return (passed == (int)testCases.size()) ? 0 : 1;
}
