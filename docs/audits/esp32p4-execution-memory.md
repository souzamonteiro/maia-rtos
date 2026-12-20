# Audit of Memory and Native RISC-V Execution on the ESP32-P4 (M5Stack Tab5)

## 1. Memory Architecture Overview

The **ESP32-P4NRW32** microcontroller (revision v1.3) has a multi-layer memory topology with explicit separation between internal and external data/instruction regions:

| Region | Base Address | Size | Hardware Attributes | Primary Purpose |
| :--- | :--- | :--- | :--- | :--- |
| **`sram_low` (DIRAM)** | `0x4FF00000` | ~179 KB - 236 KB | **`xrw`** (Exec / Read / Write) | IRAM code, CLIC vectors, critical stacks, **ELF executable modules (`.mobj`)** |
| **`sram_high`** | `0x4FF40000` | 256 KB | **`rw`** (Read / Write only) | DRAM data, peripheral buffers, communication pools (NO CPU execution) |
| **`tcm_idram_seg`** | `0x30100000` | 8 KB | `xr` / `rw` | Tightly-Coupled Memory for ultra-fast single-core routines |
| **`extern_ram_seg` (PSRAM)** | `0x48000000` | 32 MB Octal @ 200 MHz | **`xrw`** (Cache L1/L2) | Video framebuffers (ST7121 1280x720), I/O staging buffers, extended heap |

---

## 2. Diagnosis of Execution Failures and Fixes

### 2.1. Conflict between the Heap Allocator and the Instruction Bus (`sram_high`)
* **Identified Root Cause:** In the ESP-IDF file `components/heap/port/esp32p4/memory_layout.c`, when `CONFIG_ESP_SYSTEM_PMP_IDRAM_SPLIT=n`, both the `sram_low` and `sram_high` regions receive the `MALLOC_CAP_EXEC` flag. The generic heap allocator could allocate a native module's buffer at addresses above `0x4FF40000` (e.g. `0x4FF5A580`).
* **Symptom:** When branching execution to the `maia_module_main` function via `jalr`, the RISC-V core bus hardware aborted the instruction fetch with an `Illegal instruction` exception (`MCAUSE = 0x00000002`).
* **MaiaRTOS Engineering Solution:**
  1. Creation of a dedicated static 32 KB execution slot in the `.iram.data` segment (`0x4FF12B80`), guaranteeing permanent placement in `sram_low` (`xrw`).
  2. Implementation of a dynamic fallback allocator that rejects blocks `>= 0x4FF40000`, preserving operating-system integrity if multiple modules are loaded.

### 2.2. L1 Data Write-Back Cache Coherence on the ESP32-P4
* **Identified Root Cause:** The ESP32-P4 uses a data-cache architecture with a *Write-Back* policy (`SOC_CACHE_INTERNAL_MEM_VIA_L1CACHE`). During ELF loading and relocation:
  - The loader copied the sections via `memcpy` and cleared space with `memset(0)`.
  - The changes stayed *dirty* in the L1 data-cache lines and were not immediately propagated to physical SRAM.
  - The standard RISC-V `fence.i` instruction invalidates the pipeline and the instruction cache, but does **not** write back the data cache on non-snooped buses.
  - The instruction core performed the physical fetch and read zeros (`MTVAL = 0x00000000`), triggering an illegal-instruction panic.
* **MaiaRTOS Engineering Solution:**
  - Application of explicit synchronization with 64-byte alignment via `esp_cache_msync`:
    ```c
    uintptr_t sync_start = (uintptr_t)module_base & ~63;
    size_t sync_size = ((total_alloc + 63) & ~63) + ((uintptr_t)module_base & 63);
    esp_cache_msync((void *)sync_start, sync_size, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_TYPE_DATA);
    esp_cache_msync((void *)sync_start, sync_size, ESP_CACHE_MSYNC_FLAG_DIR_M2C | ESP_CACHE_MSYNC_FLAG_TYPE_INST);
    asm volatile("fence rw, rw" ::: "memory");
    asm volatile("fence.i" ::: "memory");
    ```

### 2.3. Decoupling I/O Redirection via a PSRAM Staging Buffer
* **Problem with Active FatFS Handles:** Keeping SDMMC files open (`fopen(..., "w")`) concurrently with relocation and execution operations in L2 SRAM induced DMA contention and potential cache-line corruption.
* **Adopted Architecture (`RedirStaging`):**
  - The shell allocates a 64 KB staging buffer in external PSRAM (`MALLOC_CAP_SPIRAM`).
  - During execution of any internal command or native ELF module (`calc.mobj`, `hello.mobj`), the syscall output (`host_api.write_fd`) is accumulated in the buffer.
  - The destination file on the SD medium (`FATFS`) is opened and written in a single atomic transaction (`fwrite`) after the module finishes, guaranteeing zero bus interference.

---

## 3. Validation Matrix on Real Hardware

All of the following scenarios were executed and validated on **M5Stack Tab5** hardware connected via port `/dev/cu.usbmodem1301`:

```bash
# 1. Packaging and integrity inspection of a relocatable ELF32
python3 tools/mnm-pack/mnm_pack.py examples/modules/calc/calc.mobj --entry maia_module_main --name calc --version 1.0.0
# [SUCCESS] Manifest generated: examples/modules/calc/calc.mnm.json

# 2. Direct native execution with a multiplication calculation and output redirection (Overwrite >)
calc.mobj 125 * 8 > /sd/res.txt
cat /sd/res.txt
# Output: Native Calc [RISC-V @ L2MEM]: 125 * 8 = 1000

# 3. Direct native execution with a subtraction calculation and concatenation (Append >>)
calc.mobj 999 - 111 >> /sd/res.txt
cat /sd/res.txt
# Output:
# Native Calc [RISC-V @ L2MEM]: 125 * 8 = 1000
# Native Calc [RISC-V @ L2MEM]: 999 - 111 = 888

# 4. Native execution via runelf of a text module to a dedicated file
runelf /sd/hello.mobj > /sd/hello_out.txt
cat /sd/hello_out.txt
# Output: Hello from Native ELF module running on ESP32-P4 RISC-V!
```
