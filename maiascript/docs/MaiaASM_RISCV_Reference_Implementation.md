# MaiaASM — RISC-V implementation reference for MaiaRTOS
**Edition 0.1 · 7 November 2026 · Scope: RV32I + M + A + F + Zicsr + Zifencei, with a C/Zb/Zc roadmap and Espressif extensions.**
> **Coverage limit:** this edition is a complete operational specification of the RV32I/M/A/F core and of the Zicsr/Zifencei instructions listed below, but it is **not** yet the exhaustive catalog of all existing RISC-V extensions nor of the proprietary XespV/XespLoop encodings. For C, Zb, Zc and proprietary instructions, the exact table must be imported from the official versioned files; never generate opcodes by guessing.
## 1. Target profile
ESP32-P4: RV32IMAFC, Zb and Zc extensions (including Zcb, Zcmp, Zcmt depending on revision), XespV and XespLoop. Do not assume the D extension. Select `-march` according to the actual revision, kernel binary and effective ABI. The assembler must accept `.option arch`, reject instructions from disabled extensions and emit coherent ELF attributes. Separate user mode from privileged instructions.
## 2. Normative sources
- https://docs.riscv.org/reference/isa/v20260120/index.html
- https://github.com/riscv/riscv-opcodes — files `extensions/`, `arg_lut.csv`, `csrs.csv`, `csrs32.csv`, `instr_dict.json` generator, masks and matches.
- https://documentation.espressif.com/esp32-p4_datasheet_en.html
- https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf
- https://github.com/riscv-non-isa/riscv-elf-psabi-doc — ELF ABI, relocations, calling convention.
## 3. Instruction formats (32 bits)
Bit numbering is LSB=0; instruction words emitted in little-endian. Fields:
```text
R: funct7[31:25] rs2[24:20] rs1[19:15] funct3[14:12] rd[11:7] opcode[6:0]
I: imm[11:0][31:20] rs1[19:15] funct3[14:12] rd[11:7] opcode[6:0]
S: imm[11:5][31:25] rs2[24:20] rs1[19:15] funct3[14:12] imm[4:0][11:7] opcode[6:0]
B: imm[12][31] imm[10:5][30:25] rs2 rs1 funct3 imm[4:1][11:8] imm[11][7] opcode
U: imm[31:12][31:12] rd[11:7] opcode[6:0]
J: imm[20][31] imm[10:1][30:21] imm[11][20] imm[19:12][19:12] rd opcode
```
B/J offsets are relative to the instruction address, signed and multiples of 2. Do not confuse relative PC with PC+4. Compression changes the width and the reach of the displacement; disable relaxation initially.
### 3.1 Word constructors
```cpp
uint32_t R(unsigned f7,unsigned rs2,unsigned rs1,unsigned f3,unsigned rd,unsigned op) { return (f7<<25)|(rs2<<20)|(rs1<<15)|(f3<<12)|(rd<<7)|op; }
uint32_t I(int32_t imm,unsigned rs1,unsigned f3,unsigned rd,unsigned op) { return ((uint32_t(imm)&0xfff)<<20)|(rs1<<15)|(f3<<12)|(rd<<7)|op; }
uint32_t S(int32_t imm,unsigned rs2,unsigned rs1,unsigned f3,unsigned op) { unsigned u=uint32_t(imm)&0xfff; return ((u>>5)<<25)|(rs2<<20)|(rs1<<15)|(f3<<12)|((u&31)<<7)|op; }
uint32_t B(int32_t imm,unsigned rs2,unsigned rs1,unsigned f3,unsigned op) { unsigned u=uint32_t(imm)&0x1fff; return (((u>>12)&1)<<31)|(((u>>5)&63)<<25)|(rs2<<20)|(rs1<<15)|(f3<<12)|(((u>>1)&15)<<8)|(((u>>11)&1)<<7)|op; }
uint32_t U(uint32_t imm20,unsigned rd,unsigned op) { return ((imm20&0xfffff)<<12)|(rd<<7)|op; }
uint32_t J(int32_t imm,unsigned rd,unsigned op) { unsigned u=uint32_t(imm)&0x1fffff; return (((u>>20)&1)<<31)|(((u>>1)&1023)<<21)|(((u>>11)&1)<<20)|(((u>>12)&255)<<12)|(rd<<7)|op; }
```
Validate limits **before** masking: I/S 12-bit signed; B signed 13-bit with bit0=0; J signed 21-bit with bit0=0; RV32 shifts 0..31; CSR 12-bit unsigned. `lui`/`auipc` receive a 20-bit field (assembler convention), not an arbitrary value without normalization.
## 4. RV32I catalog — main opcode, funct3, funct7
`—` indicates a variable or non-applicable field. The `match` column is the word with zero operands; for precise masks, see section 6. Special `SYSTEM` instructions have a complete match.
| Mnemonic | Format | opcode | funct3 | funct7/imm12 | Operands |
|---|---|---|---|---|---|
| lui | U | 0x37 | — | — | rd, imm20 |
| auipc | U | 0x17 | — | — | rd, imm20 |
| jal | J | 0x6f | — | — | rd, target |
| jalr | I | 0x67 | 0 | — | rd, imm(rs1) |
| beq | B | 0x63 | 0 | — | rs1, rs2, target |
| bne | B | 0x63 | 1 | — | rs1, rs2, target |
| blt | B | 0x63 | 4 | — | rs1, rs2, target |
| bge | B | 0x63 | 5 | — | rs1, rs2, target |
| bltu | B | 0x63 | 6 | — | rs1, rs2, target |
| bgeu | B | 0x63 | 7 | — | rs1, rs2, target |
| lb | I | 0x03 | 0 | — | rd, imm(rs1) |
| lh | I | 0x03 | 1 | — | rd, imm(rs1) |
| lw | I | 0x03 | 2 | — | rd, imm(rs1) |
| lbu | I | 0x03 | 4 | — | rd, imm(rs1) |
| lhu | I | 0x03 | 5 | — | rd, imm(rs1) |
| sb | S | 0x23 | 0 | — | rs2, imm(rs1) |
| sh | S | 0x23 | 1 | — | rs2, imm(rs1) |
| sw | S | 0x23 | 2 | — | rs2, imm(rs1) |
| addi | I | 0x13 | 0 | — | rd, rs1, imm |
| slti | I | 0x13 | 2 | — | rd, rs1, imm |
| sltiu | I | 0x13 | 3 | — | rd, rs1, imm |
| xori | I | 0x13 | 4 | — | rd, rs1, imm |
| ori | I | 0x13 | 6 | — | rd, rs1, imm |
| andi | I | 0x13 | 7 | — | rd, rs1, imm |
| slli | I-shamt | 0x13 | 1 | 0x00 | rd, rs1, shamt |
| srli | I-shamt | 0x13 | 5 | 0x00 | rd, rs1, shamt |
| srai | I-shamt | 0x13 | 5 | 0x20 | rd, rs1, shamt |
| add | R | 0x33 | 0 | 0x00 | rd, rs1, rs2 |
| sub | R | 0x33 | 0 | 0x20 | rd, rs1, rs2 |
| sll | R | 0x33 | 1 | 0x00 | rd, rs1, rs2 |
| slt | R | 0x33 | 2 | 0x00 | rd, rs1, rs2 |
| sltu | R | 0x33 | 3 | 0x00 | rd, rs1, rs2 |
| xor | R | 0x33 | 4 | 0x00 | rd, rs1, rs2 |
| srl | R | 0x33 | 5 | 0x00 | rd, rs1, rs2 |
| sra | R | 0x33 | 5 | 0x20 | rd, rs1, rs2 |
| or | R | 0x33 | 6 | 0x00 | rd, rs1, rs2 |
| and | R | 0x33 | 7 | 0x00 | rd, rs1, rs2 |
| fence | I-special | 0x0f | 0 | fm/pred/succ | pred, succ |
| ecall | I-fixed | 0x73 | 0 | imm12=0x000 | — |
| ebreak | I-fixed | 0x73 | 0 | imm12=0x001 | — |
### 4.1 M extension
| Mnemonic | Format | opcode | funct3 | funct7 | Operands |
|---|---|---|---|---|---|
| mul | R | 0x33 | 0 | 0x01 | rd, rs1, rs2 |
| mulh | R | 0x33 | 1 | 0x01 | rd, rs1, rs2 |
| mulhsu | R | 0x33 | 2 | 0x01 | rd, rs1, rs2 |
| mulhu | R | 0x33 | 3 | 0x01 | rd, rs1, rs2 |
| div | R | 0x33 | 4 | 0x01 | rd, rs1, rs2 |
| divu | R | 0x33 | 5 | 0x01 | rd, rs1, rs2 |
| rem | R | 0x33 | 6 | 0x01 | rd, rs1, rs2 |
| remu | R | 0x33 | 7 | 0x01 | rd, rs1, rs2 |
### 4.2 A extension (RV32)
Opcode `0x2f`, funct3=`010`; bits [31:27]=funct5, [26]=aq, [25]=rl. `lr.w` requires rs2=0. `aq`/`rl` are the suffixes `.aq`, `.rl`, `.aqrl`.
| Mnemonic | funct5 | Operands |
|---|---|---|
| lr.w | 0x02 | rd, (rs1) |
| sc.w | 0x03 | rd, rs2, (rs1) |
| amoswap.w | 0x01 | rd, rs2, (rs1) |
| amoadd.w | 0x00 | rd, rs2, (rs1) |
| amoxor.w | 0x04 | rd, rs2, (rs1) |
| amoand.w | 0x0c | rd, rs2, (rs1) |
| amoor.w | 0x08 | rd, rs2, (rs1) |
| amomin.w | 0x10 | rd, rs2, (rs1) |
| amomax.w | 0x14 | rd, rs2, (rs1) |
| amominu.w | 0x18 | rd, rs2, (rs1) |
| amomaxu.w | 0x1c | rd, rs2, (rs1) |
### 4.3 Zicsr and Zifencei extensions
| Mnemonic | opcode | funct3 | Operands |
|---|---|---|---|
| csrrw | 0x73 | 1 | rd, csr, rs1 |
| csrrs | 0x73 | 2 | rd, csr, rs1 |
| csrrc | 0x73 | 3 | rd, csr, rs1 |
| csrrwi | 0x73 | 5 | rd, csr, zimm |
| csrrsi | 0x73 | 6 | rd, csr, zimm |
| csrrci | 0x73 | 7 | rd, csr, zimm |
| fence.i | 0x0f | 1 | — |
`fence.i` is required for instruction/data coherence after code generation, **if** the platform implements Zifencei and according to the ESP32-P4 cache protocol; do not assume that an isolated instruction replaces SoC-specific cache maintenance.
### 4.4 F extension (single precision)
Registers `f0..f31`. Instructions with `rm` use the rounding mode [14:12] (000 RNE, 001 RTZ, 010 RDN, 011 RUP, 100 RMM, 111 DYN; 101/110 reserved). `rs2` is a fixed field in unary operations and conversions; `fmt` in the fused ops is 00 for S.
| Mnemonic | opcode | funct7 (or fmt) | fixed rs2 | Operands |
|---|---|---|---|---|
| flw | 0x07 | — | — | fd, imm(rs1); funct3=010 |
| fsw | 0x27 | — | — | fs2, imm(rs1); funct3=010 |
| fmadd.s | 0x43 | fmt=00 | — | fd, fs1, fs2, fs3, rm |
| fmsub.s | 0x47 | fmt=00 | — | fd, fs1, fs2, fs3, rm |
| fnmsub.s | 0x4b | fmt=00 | — | fd, fs1, fs2, fs3, rm |
| fnmadd.s | 0x4f | fmt=00 | — | fd, fs1, fs2, fs3, rm |
| fadd.s | 0x53 | 0x00 | — | fd, fs1, fs2, rm |
| fsub.s | 0x53 | 0x04 | — | fd, fs1, fs2, rm |
| fmul.s | 0x53 | 0x08 | — | fd, fs1, fs2, rm |
| fdiv.s | 0x53 | 0x0c | — | fd, fs1, fs2, rm |
| fsqrt.s | 0x53 | 0x2c | 0 | fd, fs1, rm |
| fsgnj.s | 0x53 | 0x10 | — | fd, fs1, fs2; funct3=000 |
| fsgnjn.s | 0x53 | 0x10 | — | fd, fs1, fs2; funct3=001 |
| fsgnjx.s | 0x53 | 0x10 | — | fd, fs1, fs2; funct3=010 |
| fmin.s | 0x53 | 0x14 | — | fd, fs1, fs2; funct3=000 |
| fmax.s | 0x53 | 0x14 | — | fd, fs1, fs2; funct3=001 |
| fcvt.w.s | 0x53 | 0x60 | 0 | rd, fs1, rm |
| fcvt.wu.s | 0x53 | 0x60 | 1 | rd, fs1, rm |
| fmv.x.w | 0x53 | 0x70 | 0 | rd, fs1; funct3=000 |
| fclass.s | 0x53 | 0x70 | 0 | rd, fs1; funct3=001 |
| feq.s | 0x53 | 0x50 | — | rd, fs1, fs2; funct3=010 |
| flt.s | 0x53 | 0x50 | — | rd, fs1, fs2; funct3=001 |
| fle.s | 0x53 | 0x50 | — | rd, fs1, fs2; funct3=000 |
| fcvt.s.w | 0x53 | 0x68 | 0 | fd, rs1, rm |
| fcvt.s.wu | 0x53 | 0x68 | 1 | fd, rs1, rm |
| fmv.w.x | 0x53 | 0x78 | 0 | fd, rs1; funct3=000 |
## 5. Pseudo-instructions (they have no opcode of their own)
| Pseudo | Basic expansion |
|---|---|
| `nop` | `addi x0,x0,0` |
| `mv rd,rs` | `addi rd,rs,0` |
| `not rd,rs` | `xori rd,rs,-1` |
| `neg rd,rs` | `sub rd,x0,rs` |
| `seqz rd,rs` | `sltiu rd,rs,1` |
| `snez rd,rs` | `sltu rd,x0,rs` |
| `j label` | `jal x0,label` |
| `jr rs` | `jalr x0,0(rs)` |
| `ret` | `jalr x0,0(ra)` |
| `call sym` | `auipc ra,%pcrel_hi(sym); jalr ra,%pcrel_lo(sym)(ra) [relocation pair]` |
| `tail sym` | `auipc t1,%pcrel_hi(sym); jalr x0,%pcrel_lo(sym)(t1)` |
| `li rd,imm` | `addi if 12-bit signed; otherwise lui + addi (mind hi20 rounding)` |
| `la rd,sym` | `sequence dependent on PIC/medlow/medany and relocations` |
## 6. Mask and match: representation for lexer/parser/emitter
For R: `mask = 0xfe00707f`, `match = (funct7<<25)|(funct3<<12)|opcode`. For ordinary I: `mask = 0x0000707f`; for RV32 shift-immediate: `mask = 0xfe00707f`; for load/store/branch: `mask = 0x0000707f`; for U/J: `mask = 0x0000007f`. For AMO: base mask `0xf800707f`, plus the rs2=0 restriction on LR; aq/rl remain variable. For F, each operation has a mask dependent on fixed fields (rs2, funct3, rm), so generate it from the official catalog instead of applying a generic mask. For ECALL `match=0x00000073`, EBREAK `match=0x00100073`, `mask=0xffffffff`. For FENCE.I `match=0x0000100f`, `mask=0xffffffff` in the canonical form.
**Recommendation:** an automatically generated table with `mnemonic`, `isa_extension`, `length`, `mask`, `match`, `format`, `operands`, `immediate_kind`, `constraints`, `reloc_kind`, `privilege`. The parser identifies operand forms; the emitter selects descriptor + fields and validates the ISA.
## 7. Lexer and parser for MaiaCC
Tokens: identifier (`[A-Za-z_.$][A-Za-z0-9_.$]*` with care for local names `1f/1b`), integer registers x0..x31 + ABI aliases, floating-point registers f0..f31 + aliases, decimal/hex/binary integer with unary sign, string with escapes, directives `.text` etc., operators `+ - * / % << >> & | ^ ~`, comma, `:`, `(`, `)`, newline, comment `#` and `//` if adopted. Do **not** make mnemonics global reserved words: recognize them in the initial instruction position, since names may appear as symbols.
```ebnf
Source          ::= Line* EOF
Line            ::= Label* (Directive | Instruction)? LineEnd
Label           ::= Symbol ":"
Directive       ::= DirectiveName OperandList?
Instruction     ::= Mnemonic OperandList?
OperandList     ::= Operand ("," Operand)*
Operand         ::= MemoryOperand | Expression | Register | RelocExpression
MemoryOperand   ::= Expression? "(" Register ")"
RelocExpression ::= "%" Symbol "(" Expression ")"
Expression      ::= ... ; /* precedence-aware AST, no evaluation in lexer */
```
This EBNF is **conceptual**; adapt it to the REx/MaiaCC dialect (`<?TOKENS?>`, priorities and whitespace) after inspecting the grammars compiled in the repository. Differentiate `addi a0,a1,4` from `lw a0,4(sp)` at the syntactic/semantic level. Lines are significant; preserve newline and allow a `;` separator if desired.
## 8. Minimum directives
`.text`, `.data`, `.rodata`, `.bss`, `.section`, `.globl`/`.global`, `.local`, `.weak`, `.type`, `.size`, `.align`, `.p2align`, `.balign`, `.byte`, `.half`, `.word`, `.zero`, `.space`, `.ascii`, `.asciz`, `.string`, `.equ`, `.set`, `.option rvc/norvc`, `.option arch`, `.attribute`, `.file`, `.ident`. Explicitly define whether `.align` means a power of two or alignment in bytes; prefer `.p2align`/`.balign` to avoid ambiguity. `.org` only with restrictions and without moving backwards. Do not implement macros/conditionals initially.
## 9. Symbols, two passes and relaxation
Pass 1: tokenization, AST, section tables, labels, offsets, constant expressions; emit placeholders and fixups. Pass 2: resolve local symbols and generate relocations for external/relative symbols. Once C compression and branch/call relaxation are enabled, sizes change: initially prefer **no relaxation** and a deterministic layout algorithm; implement iterative relaxation later.
## 10. RISC-V ELF32 and relocations
Little-endian ELF, `e_machine=EM_RISCV (243)`, `ELFCLASS32`, `ET_REL` for `.o`, `ET_EXEC`/`ET_DYN` only after defining the loader. Sections `.text/.data/.rodata/.bss/.symtab/.strtab/.shstrtab/.rela.text` etc. Use RELA when applicable; add `R_RISCV_32`, `R_RISCV_BRANCH`, `R_RISCV_JAL`, `R_RISCV_CALL`, `R_RISCV_CALL_PLT`, `R_RISCV_PCREL_HI20`, `R_RISCV_PCREL_LO12_I`, `R_RISCV_PCREL_LO12_S`, `R_RISCV_HI20`, `R_RISCV_LO12_I`, `R_RISCV_LO12_S`, `R_RISCV_RVC_BRANCH`, `R_RISCV_RVC_JUMP`, `R_RISCV_RELAX` only with official psABI rules. `PCREL_LO12` references the label of the `AUIPC` instruction, not the target symbol directly; this is a common source of bugs. For executables in RAM, take care of I-cache/D-cache coherence and execute permissions.
## 11. MaiaRTOS ABI
RV32 ILP32/ILP32F convention according to the FPU and kernel compatibility; registers a0-a7 arguments/returns, ra return, sp ABI alignment (16 bytes in the standard ABI), s0-s11 callee-saved, t0-t6 caller-saved. Check ELF attributes `Tag_RISCV_arch`, RVC/float ABI flags. Do not invoke native APIs through fixed addresses; use a versioned symbol/syscall table and resolve in the loader. If using user mode/PMP, define permissions and privilege transition.
## 12. Differential validation and test vectors
```asm
.text
.globl main
main:
  addi a0, zero, 10
  addi a1, zero, 20
  add a0, a0, a1
  ret
```
Expected little-endian bytes: `13 05 a0 00` (addi a0,x0,10); `93 05 40 01` (addi a1,x0,20); `33 05 b5 00` (add a0,a0,a1); `67 80 00 00` (ret). Confirm with GNU `riscv32-unknown-elf-as/objdump` or LLVM MC. Test immediate extremes, signs, alignment, PC-relative branches, invalid registers, invalid CSR, disabled extensions, ELF symbol/reloc and assembler→disassembler round-trip. For the C extension, add 16-bit tests and the PC+2 address.
## 13. Extensions that require an additional catalog before declaring complete coverage
- **C (RVC):** quadrants 00/01/10, CI/CIW/CL/CS/CA/CB/CJ/CR/CSS; includes c.addi4spn, c.lw, c.sw, c.addi, c.jal (RV32), c.li, c.addi16sp, c.lui, c.srli, c.srai, c.andi, c.sub, c.xor, c.or, c.and, c.j, c.beqz, c.bnez, c.slli, c.lwsp, c.jr, c.mv, c.ebreak, c.jalr, c.add, c.swsp. Exact 16-bit encodings must come from the official `riscv-opcodes`.
- **Zb:** distinguish Zba/Zbb/Zbc/Zbs, and confirm the actual ESP32-P4 subset; do not assume all sub-extensions.
- **Zc:** Zcb/Zcmp/Zcmt and interactions with C, registers and stack frames; official table mandatory.
- **XespV/XespLoop:** Espressif custom instructions, consult the TRM specific to the chip revision; do not reuse reserved opcodes without confirmation.
- **Privileged:** `mret`, `wfi`, `sfence.vma` (when applicable), `csrs` and M-mode controls; separate assembler support from execution authorization. Do not assume S-mode on the ESP32-P4.
- **D, RV64, V, extra B:** outside the initial target. The table architecture must allow future import, without contaminating RV32IMAFC.
## 14. Acceptance checklist
- [ ] Generation of `instruction_table.json` from a versioned riscv-opcodes snapshot, with hash/commit.
- [ ] Complete C/Zb/Zc table with masks, matches, restrictions and differential test.
- [ ] MaiaCC C++ parser compiled freestanding or with a compatible minimal runtime.
- [ ] RV32I/M/A/F/Zicsr/Zifencei conformance with binutils/LLVM.
- [ ] ELF32 `.o` with symbols, relocations and ABI validated by `readelf -a` and `objdump -dr`.
- [ ] MaiaRTOS linker/loader with versioned API, cache sync and failure rollback.
- [ ] Test on the device without FreeRTOS/Arduino and without hidden dependency on runtime libraries.

---
**Status:** engineering document and verifiable encoding core; specific extensions pending automated import from the official source. Never treat this edition as an exhaustive catalog of the entire ISA.
