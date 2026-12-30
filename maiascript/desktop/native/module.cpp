// Load the little-endian relocatable subset emitted by the MaiaScript assembler.
#include "module.hpp"
#include "emulator_rv32.hpp"
#include <maia/exec/elf_validator.h>
#include <fstream>

namespace {
using Bytes = std::vector<uint8_t>;
void require(bool ok, const char *message) {
    if (!ok) throw std::runtime_error(message);
}

template<class T> T read(const Bytes &file, size_t offset) {
    require(offset <= file.size() && sizeof(T) <= file.size()-offset, "Truncated ELF record");
    T value;
    std::memcpy(&value, file.data()+offset, sizeof value);
    return value;
}
}

desktop::Image loadModule(const char *path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    require(bool(in), "Cannot open module");
    const auto size = in.tellg();
    require(size >= std::streamoff(sizeof(Elf32_Ehdr)) && size <= 1024*1024, "Invalid module size");
    Bytes file(static_cast<size_t>(size));
    in.seekg(0);
    require(bool(in.read(reinterpret_cast<char *>(file.data()), size)), "Cannot read module");
    return parseModule(file);
}

desktop::Image parseModule(const Bytes &file) {
    char reason[256]{};
    require(elf_validate_relocatable(file.data(), file.size(), reason, sizeof reason) == 0, reason);
    auto h = read<Elf32_Ehdr>(file, 0);
    require(h.e_shentsize == sizeof(Elf32_Shdr) && h.e_shnum <= 256, "Unsupported section table");
    std::vector<Elf32_Shdr> sections;
    desktop::Image image{};
    unsigned code = 0, symbols = 0;
    // Preserve the assembler's section order and alignment for PC-relative data.
    for (unsigned i=0; i<h.e_shnum; ++i) {
        auto s = read<Elf32_Shdr>(file, h.e_shoff + i*sizeof(Elf32_Shdr));
        sections.push_back(s);
        require(s.sh_offset <= file.size() && s.sh_size <= file.size()-s.sh_offset,
                "Invalid section range");
        require(s.sh_type != SHT_REL, "Unsupported REL section");
        if (s.sh_type == SHT_SYMTAB) {
            require(!symbols && s.sh_entsize == sizeof(Elf32_Sym) &&
                    s.sh_size % sizeof(Elf32_Sym) == 0, "Invalid symbol table");
            symbols = i;
        }
        if (!(s.sh_flags & SHF_ALLOC)) continue;
        unsigned align = s.sh_addralign ? s.sh_addralign : 4;
        require(s.sh_type == SHT_PROGBITS && align <= 4096 && !(align & (align-1)),
                "Unsupported allocated section");
        if (s.sh_flags & SHF_EXECINSTR) {
            require(!code && image.bytes.empty() && s.sh_size && s.sh_size%4 == 0,
                    "Expected one leading RV32 code section");
            code = i;
        }
        size_t base = (image.bytes.size()+align-1) & ~(size_t(align)-1);
        require(base+s.sh_size <= maiascript::EmulatorRV32::MEM_SIZE, "Module exceeds RV32 memory");
        image.bytes.resize(base);
        image.bytes.insert(image.bytes.end(),file.begin()+s.sh_offset,file.begin()+s.sh_offset+s.sh_size);
    }
    require(code && symbols, "Missing code or symbol table");
    const auto &table = sections[symbols];
    require(table.sh_link < sections.size() && sections[table.sh_link].sh_type == SHT_STRTAB,
            "Invalid symbol string table");
    const auto &strings = sections[table.sh_link];
    const auto count = table.sh_size/sizeof(Elf32_Sym);
    auto symbol = [&](unsigned i) {
        require(i<count, "Invalid symbol index");
        return read<Elf32_Sym>(file,table.sh_offset+i*sizeof(Elf32_Sym));
    };
    auto name = [&](Elf32_Sym sym) {
        require(sym.st_name < strings.sh_size, "Invalid name offset");
        auto p = reinterpret_cast<const char *>(file.data()+strings.sh_offset+sym.st_name);
        require(std::memchr(p,0,strings.sh_size-sym.st_name), "Unterminated symbol name");
        return std::string(p);
    };
    bool found = false;
    for (unsigned i=0; i<count; ++i) {
        auto sym = symbol(i);
        if (name(sym) != "maia_module_main") continue;
        require(!found && sym.st_shndx == code && sym.st_value < sections[code].sh_size &&
                sym.st_value%4 == 0, "Invalid module entry");
        image.entry = sym.st_value;
        found = true;
    }
    require(found, "Missing maia_module_main");
    for (const auto &s : sections) {
        if (s.sh_type != SHT_RELA) continue;
        require(s.sh_info == code && s.sh_link == symbols && s.sh_entsize == sizeof(Elf32_Rela)
                && s.sh_size%sizeof(Elf32_Rela) == 0, "Invalid call table");
        for (unsigned i=0; i<s.sh_size; i+=sizeof(Elf32_Rela)) {
            auto r = read<Elf32_Rela>(file,s.sh_offset+i);
            auto type = ELF32_R_TYPE(r.r_info);
            require((type == R_RISCV_CALL_PLT || type == R_RISCV_CALL) && !r.r_addend,
                    "Unsupported relocation");
            auto sym = symbol(ELF32_R_SYM(r.r_info));
            auto off = r.r_offset;
            require(!sym.st_shndx && off%4 == 0 && off <= sections[code].sh_size &&
                    sections[code].sh_size-off >= 8 &&
                    read<uint32_t>(image.bytes,off) == 0x97 &&
                    read<uint32_t>(image.bytes,off+4) == 0x80e7, "Invalid external call");
            image.calls.push_back({off,name(sym)});
        }
    }
    return image;
}
