CXX ?= clang++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -O2
INCLUDES = -Iinclude -I../assembler/include -I../lib/maiaregex

GRAMMAR_EBNF = docs/MaiaScript_Native_v0_1_MaiaCC.ebnf
PARSER_INC = src/maiascript_parser.inc
TREX_SH = ../tools/maiacc/bin/tREx.sh

REGEX_SRC = ../lib/maiaregex/maia_regex.c
PARSER_SRC = src/parser.cpp
CODEGEN_SRC = src/codegen_riscv.cpp
ASM_SRCS = ../assembler/src/riscv_isa.cpp ../assembler/src/riscv_asm.cpp ../assembler/src/riscv_disasm.cpp

COMMON_OBJS = $(PARSER_SRC:.cpp=.o) $(CODEGEN_SRC:.cpp=.o) \
              ../assembler/src/riscv_isa.o ../assembler/src/riscv_asm.o ../assembler/src/riscv_disasm.o \
              ../lib/maiaregex/maia_regex.o

all: bin/maiasc bin/test_compiler

parser: $(GRAMMAR_EBNF)
	bash $(TREX_SH) --ebnf --language cpp98 $< $(PARSER_INC)
	@python3 tests/tools/patch_parser_try.py $(PARSER_INC)
	@echo "==> Running full regression test suite after grammar update..."
	$(MAKE) test

src/codegen_riscv.o: include/codegen_riscv.hpp include/ast.hpp
src/parser.o: src/parser.cpp $(PARSER_INC) include/parser.hpp include/ast.hpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

../lib/maiaregex/maia_regex.o: $(REGEX_SRC)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

../assembler/src/%.o: ../assembler/src/%.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

bin/maiasc: src/main_maiasc.cpp include/emulator_rv32.hpp include/guest_printf.hpp include/guest_clock.hpp $(COMMON_OBJS)
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< $(COMMON_OBJS) -o $@
	@cp $@ maiasc

bin/test_compiler: tests/test_compiler.cpp include/emulator_rv32.hpp include/guest_printf.hpp include/guest_clock.hpp $(COMMON_OBJS)
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< $(COMMON_OBJS) -o $@

bin/test_parser_lifetime: tests/test_parser_lifetime.cpp src/parser.o ../lib/maiaregex/maia_regex.o include/parser.hpp include/ast.hpp
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< src/parser.o ../lib/maiaregex/maia_regex.o -o $@

test: bin/test_compiler bin/test_parser_lifetime test-control-flow test-printf
	@./bin/test_compiler
	@./bin/test_parser_lifetime

clean:
	rm -f src/*.o bin/* maiasc

# Desktop builds stay separate from the checked-in compiler binaries.
UI_DIR = build-ui
$(UI_DIR)/printf-promotion: tests/printf_promotion.cpp include/emulator_rv32.hpp ../assembler/src/riscv_isa.o ../assembler/src/riscv_asm.o | $(UI_DIR)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(filter %.cpp %.o,$^) -o $@

.PHONY: test-printf
test-printf: $(UI_DIR)/maiasc $(UI_DIR)/printf-promotion
	$(UI_DIR)/maiasc tests/printf_float.ms -I lib -o $(UI_DIR)/printf_float.s
	$(UI_DIR)/printf-promotion $(UI_DIR)/printf_float.s

.PHONY: test-control-flow
test-control-flow: $(UI_DIR)/maiasc
	python3 tests/control_flow.py $<

UI_APPS = gallery selectors meters keys scicalc alarm notes
UI_ASM = $(UI_APPS:%=$(UI_DIR)/%.s)
UI_LIBS = $(wildcard lib/*.ms lib/maia/*.ms)
$(UI_DIR):
	mkdir -p $@

$(UI_DIR)/kv.o: ../services/kv.c ../include/maia/services/kv.h | $(UI_DIR)
	$(CC) -std=c11 -O2 -I../include -c $< -o $@

$(UI_DIR)/runner: desktop/kv.cpp desktop/kv.hpp $(UI_DIR)/kv.o desktop/runner.cpp desktop/runtime.cpp desktop/sd.cpp desktop/sd.hpp desktop/runtime.hpp include/emulator_rv32.hpp include/guest_printf.hpp include/guest_clock.hpp ../assembler/src/riscv_isa.o ../assembler/src/riscv_asm.o | $(UI_DIR)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -I../include $(filter %.cpp %.o,$^) -o $@

$(UI_DIR)/maiasc: src/main_maiasc.cpp include/emulator_rv32.hpp include/guest_printf.hpp include/guest_clock.hpp $(COMMON_OBJS) | $(UI_DIR)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< $(COMMON_OBJS) -o $@

$(UI_DIR)/%.s: apps/%/main.ms $(UI_LIBS) $(UI_DIR)/maiasc
	$(UI_DIR)/maiasc $< -I lib -o $@

.PHONY: desktop desktop-test desktop-build
desktop-build: $(UI_DIR)/runner $(UI_ASM)
desktop: desktop-build
	python3 desktop/gallery.py
desktop-test: desktop-build
	python3 -B desktop/test_gallery.py

VM_DIR = $(UI_DIR)/native
VM_MODULE ?= ../examples/modules/scicalc/scicalc.mobj
VM_DEMOS = vm-gallery vm-selectors vm-meters vm-keys vm-alarm vm-scicalc
.PHONY: vm-build vm vm-test vm-notes $(VM_DEMOS)
vm-build:
	cmake -S desktop/native -B $(VM_DIR) -DCMAKE_BUILD_TYPE=Release
	cmake --build $(VM_DIR) --config Release --parallel 4
vm: vm-build
	$(VM_DIR)/maia-vm "$(VM_MODULE)"
$(VM_DEMOS): vm-%: vm-build
	$(VM_DIR)/maia-vm ../examples/modules/$*/$*.mobj
vm-notes: vm-build
	$(VM_DIR)/maia-vm ../include/maia/exec/notes.mobj --notes
vm-test: vm-build
	ctest --test-dir $(VM_DIR) -C Release --output-on-failure

# Cross builds use their own static SDL2, never the host's installed library.
LOCAL_WINE = $(CURDIR)/$(UI_DIR)/tooling/wine-build/wine
WINE ?= $(if $(wildcard $(LOCAL_WINE)),$(LOCAL_WINE),wine)
.PHONY: vm-win64 vm-wine vm-wine-test vm-rosetta-test
vm-win64:
	cmake -S desktop/native -B $(UI_DIR)/win64 -DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_TOOLCHAIN_FILE="$(CURDIR)/desktop/native/mingw64.cmake" -DVM_BUILD_SDL=ON
	cmake --build $(UI_DIR)/win64 --parallel 4

vm-wine vm-wine-test: export WINEPREFIX := $(CURDIR)/$(UI_DIR)/wine-prefix
vm-wine vm-wine-test: export WINEDLLOVERRIDES := mscoree,mshtml=
vm-wine: vm-win64
	"$(WINE)" $(UI_DIR)/win64/maia-vm.exe "$(VM_MODULE)"

vm-wine-test: vm-win64
	cd $(UI_DIR)/win64 && "$(WINE)" ./kv-checks.exe
	cd $(UI_DIR)/win64 && "$(WINE)" ./sd-checks.exe
	cd $(UI_DIR)/win64 && "$(WINE)" ./vm-checks.exe scicalc.mobj
	cd $(UI_DIR)/win64 && SDL_VIDEODRIVER=dummy "$(WINE)" ./maia-vm.exe scicalc.mobj --self-test
	cd $(UI_DIR)/win64 && export SDL_VIDEODRIVER=dummy && \
		for app in alarm gallery selectors meters keys notes; do \
			"$(WINE)" ./maia-vm.exe "$$app.mobj" "--$$app-test" || exit 1; \
		done

vm-rosetta-test:
	cmake -S desktop/native -B $(UI_DIR)/mac-x64 -DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_OSX_ARCHITECTURES=x86_64 -DVM_BUILD_SDL=ON
	cmake --build $(UI_DIR)/mac-x64 --parallel 4
	ctest --test-dir $(UI_DIR)/mac-x64 --output-on-failure --no-tests=error
