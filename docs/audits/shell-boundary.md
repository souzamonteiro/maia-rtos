# MaiaShell Boundary Audit

## 1. Context and Objective
This audit analyzes the boundary between the portable **MaiaShell** core, the **MaiaRTOS** operating system and the **MNM-1** native modules, addressing *Milestone N1* and the engineering instructions established in `MaiaRTOS_Native_Execution_Architecture.md`.

---

## 2. Inventory of Global State and Reentrancy

| Component | Global / Static State | Location in Code | Reentrancy Risk | Mitigation Strategy |
| :--- | :--- | :--- | :--- | :--- |
| **I/O Redirection** | `s_stage` (`RedirStaging`) | `maia_shell.hpp` | High (single session) | Migrate to a pointer in the shell session context (`msh_context_t`) |
| **Console Callback** | `s_con` (`OutputFn`) | `maia_shell.hpp` | Medium | Injected via `msh_host_v1` per terminal instance |
| **Redirection Callback** | `s_cb` (`OutputFn`) | `maia_shell.hpp` | Medium | Confined to the active execution call |
| **Pipeline Staging** | `s_pipe_in` (`PipeStaging`) | `maia_shell.hpp` | High (single session) | Ephemeral buffer allocated in PSRAM, released after the pipeline |
| **Native Exec Pool** | `s_module_exec_pool[32KB]` | `elf_loader.c` | High (single module) | Guarded by `s_module_pool_in_use`; dynamic fallback to DIRAM |
| **Shell Variables** | `vars[MSH_MAX_VARS]` | `maia_shell.hpp` | Medium | Belongs to the shell process/session context |
| **CWD Directory** | `cwd[MSH_PATH_LEN]` | `maia_shell.hpp` | Medium | Managed per session or delegated to `msh_host_v1.cwd_get/set` |

---

## 3. Mapping of I/O Contact Points

MaiaShell currently interacts with its environment through the following direct I/O and File System calls:

1. **Console / Terminal:**
   - Output callback `output_cb` (`void (*)(const char *)`), decoupled and routed to the serial console and to the Tab5 ST7121 (1280x720) framebuffer.
   - Keyboard input: polling via the I2C bus Ext.Port1 (`0x6D`) in the Tab5 harness, translated into bytes fed into `shell.feed_char(c)`.

2. **File System and Storage:**
   - `fopen`, `fclose`, `fread`, `fwrite`, `fseek`, `ftell` (used in `cat`, `write`, `touch`, `cmd_runelf` and in the `>` redirection flush).
   - `opendir`, `readdir`, `closedir`, `stat`, `mkdir`, `unlink` (used in `ls`, `cd`, `rm`, `mkdir`).
   - All operate on the VFS mount point `/sd` backed by the ESP32-P4 4-bit SDMMC driver.

3. **Native Loading and Relocation:**
   - `mnm_load_and_run` keeps the API for an ELF already in memory; `mnm_load_and_run_reader` validates and reads metadata, sections and relocations by offset via callback. `runelf` on a file does not keep a full copy of the `.mobj` in the heap: only the executable image is allocated in internal SRAM, followed by cache synchronization and dispatch to `maia_module_main(&ctx)`.

---

## 4. Abstraction Layer: `MaiaShellHost v1` (`host_v1.h`)

So that the same shell parser and the same semantic evaluator can execute identically on **native MaiaRTOS**, on **MaiaOS (WASM)** and in development simulations, the interface [`include/maia_shell/host_v1.h`](file:///Volumes/External_SSD/Documentos/Projects/maia-rtos/include/maia_shell/host_v1.h) formalizes the dispatch:

```c
typedef struct msh_host_v1 {
    uint32_t struct_size;
    uint32_t version;
    void *user;
    int32_t (*read)(void *user, msh_fd_t fd, void *dst, uint32_t n);
    int32_t (*write)(void *user, msh_fd_t fd, const void *src, uint32_t n);
    int32_t (*open)(void *user, const char *path, uint32_t flags, msh_fd_t *out);
    int32_t (*close)(void *user, msh_fd_t fd);
    int32_t (*pipe_create)(void *user, msh_fd_t *read_end, msh_fd_t *write_end);
    int32_t (*fd_dup)(void *user, msh_fd_t src, msh_fd_t *dst);
    int32_t (*spawn)(void *user, const char *path, const char *const *argv,
                     msh_fd_t in, msh_fd_t out, msh_fd_t err, msh_job_t *job);
    int32_t (*wait)(void *user, msh_job_t job, int32_t *status);
    int32_t (*cwd_get)(void *user, char *dst, uint32_t cap);
    int32_t (*cwd_set)(void *user, const char *path);
    int32_t (*glob)(void *user, const char *pattern, void *sink);
} msh_host_v1;
```

---

## 5. Observed Facts vs. Unverified Assumptions

- **Observed Fact:** The command interpreter in `maia_shell.hpp` operates fully autonomously and freestanding, without any dependency on `Arduino.h` or FreeRTOS tasks.
- **Observed Fact:** Native execution of `.mobj` modules (ELF32 ET_REL) requires neither a full POSIX subsystem nor Linux emulation; it interacts exclusively with the [`maia_host_api_v1`](file:///Volumes/External_SSD/Documentos/Projects/maia-rtos/include/maia/exec/elf_loader.h) dispatch table.
- **Observed Fact:** The ESP32-P4 hardware requires explicit synchronization of dirty L1 data-cache lines before the instruction cache can execute relocatable code.
- **Assumption to Validate:** Simultaneous multi-core concurrency of multiple native modules will require synchronization via IPI (Inter-Processor Interrupt) and per-core isolation of the PMP registers.
