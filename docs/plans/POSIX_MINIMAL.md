# Future project: minimal POSIX layer for MaiaRTOS

Status: **DESIGN — not implemented**. Record of the owner's intent on
2026-11-11. This document plans a stage after the functional migration without
FreeRTOS; it does not start its implementation nor change the next driver stage.

## Goal and model

Provide a POSIX subset useful for porting C/C++ libraries and applications,
with **minimal changes to whatever system is ready when this stage begins**.
The native MaiaRTOS API remains the foundation and stays directly usable.

The initial model is a single implicit process, with multiple threads that
share memory. This preserves the multitasking nature of MaiaRTOS: each
thread has its own execution, stack, context and priority. It does not require introducing
isolated processes, virtual memory or a second scheduler.

PSE51 (Minimal Realtime System Profile), associated with the historical IEEE 1003.13,
is a scope reference, not a conformance claim. The initial subset
will be identified by a matrix of interfaces and limitations. Certification
or full conformance with any profile requires separate design and validation.
Full POSIX remains outside the scope of the v0.1 architecture.

## Preservation rule and dependencies

```text
Applications that opt into POSIX
             |
Optional POSIX layer and adaptation library
             |
Native MaiaRTOS public service and kernel APIs
             |
Architecture / SoC / BSP
```

- Prefer adaptation at the edge: kernel and drivers do not include POSIX headers,
  do not call the adaptation layer and do not come to depend on it.
- Keep native APIs/ABI, application behavior, module format and
  existing stack/context contracts. An unavoidable change will have justification,
  scope, regression test and its own commit before being used by the adapter.
- Do not access TCBs, private queues or trap details directly from the adapter.
  A missing capability must become a small reusable native primitive.
- Do not replace working mechanisms to internally imitate a Unix.
  Also do not simulate blocking with polling loops or repeated yields.
- Do not introduce FreeRTOS, Arduino, ESP-IDF runtime or implementations copied
  from those projects. The POSIX layer is not a FreeRTOS compatibility layer.
- Be optional in the build, initially disabled. Its headers and symbols
  must not override those of the libc nor contaminate native builds by default.
  Final directories/names will be defined after the future audit.

## Preconditions and audit at implementation time

Before writing the adapter, record the reference functional commit,
recovery artifacts and full-system regressions. Confirm the absence
of the FreeRTOS runtime in the equivalent firmware, and not only in a diagnostic.
SMP is not a requirement to start POSIX; if it already exists, the adapter must use
the native synchronization contracts validated at that time.

Re-inventory public APIs, libc/libstdc++, linker and services actually
implemented. For each candidate interface, record: required semantics,
available native primitive, gap, RAM/time cost, permitted context,
limits, test and proposed minimal change. Prioritize a real consumer.

The current checkpoint is only a reference, not a mandatory design for the future:
`include/maia/kernel.h` exposes tasks with a `void (*)(void *)` entry point, identification,
delay and try-style synchronization primitives; it does not publicly offer the whole
POSIX return/join/detach lifecycle, atomic wait or TLS. Preserving `tp` in the
context does not, by itself, constitute a TLS runtime. Declarations in headers also
do not prove that each service has been validated on hardware.

## Candidate scope, to be confirmed by the gap matrix

| Group | Candidate interfaces | Condition for offering support |
|---|---|---|
| Time | `clock_gettime`, `clock_getres`, `nanosleep` | Safe conversions, declared resolution and deadline-based blocking; monotonic first. Civil clock only with a corresponding service |
| Threads | `pthread_create`, `pthread_self`, `pthread_equal`, `pthread_exit`, `pthread_join`, `pthread_detach` and required attributes | Adapt the `void *` return, stack ownership, termination, resource reclamation and stable identity during the object's lifetime |
| Synchronization | Mutexes, semaphores and condition variables | Atomic native waits, correct wakeup, timeout and defined lifecycle |
| Per-thread state | `errno`, `pthread_key_create`, `pthread_getspecific`, `pthread_setspecific` and required related functions | Integration with the libc and cleanup at termination; independent state for participating tasks |
| Files/devices | `open`, `read`, `write`, `close`, `lseek`, `fstat` | Adapt existing VFS/devices, descriptors, concurrent access and partial operations; do not create another filesystem |

The table is a set of candidates, not a promise to deliver everything in the
first version. Each group is announced only after its contracts and tests.
A consumer may require auxiliary functions or semantics beyond the list.
Do not promise binary compatibility with Linux; the initial goal is to port
sources recompiled with headers, libc and ABI defined for MaiaRTOS.

## Contracts that cannot be reduced to renaming functions

- Errors: document each function's specific return and the use of `errno`;
  pthread functions normally return the error number directly. Do not use
  a single generic conversion of native codes for all families.
- Threads: do not treat a reusable task index as an eternal identity.
  Control termination versus join/detach, result, stack lifetime and slot reuse,
  including coexistence between POSIX threads and native tasks.
- Waits: atomically resolve signaling versus blocking/timeout. For
  conditions, release the mutex and enter the wait without losing notifications;
  reacquire the mutex on return and allow the caller to re-evaluate the predicate.
- Priorities: map real ranges and policies. Priority inheritance/protection
  will only be announced when implemented and validated; do not accept attributes without
  fulfilling their semantics. Do not infer `SCHED_FIFO`/`SCHED_RR` from the scheduler's name.
- Time: define each wait's clock, rounding, limits and overflow;
  a monotonic clock must not be presented as civil time.
- Files: distinguish opening without truncation, exclusive creation and truncation.
  The adapter must not inherit the no-overwrite policy of `http-download`.
  See [the opening contract below](#files-opening-and-replacement).
- Resources: define configurable limits and failure on exhaustion. Allocation
  must occur in a permitted context, with explicit ownership and release;
  no implicit allocation in ISR or latency promise without measurement.
- Missing features: do not return fictitious success nor announce improper
  conformance macros. Document the absence and use errors permitted by the
  interface specification when it is exposed. An ISR is not a POSIX thread;
  ISR permissions of native APIs are not automatically transferred.
- Libc/C++: audit headers, `errno`, TLS, allocator and thread support before
  linking libraries. Prevent accidental linking with host pthread or legacy
  firmware shims. A partial pthread API does not guarantee `std::thread` support.

<a id="arquivos-abertura-e-substituição"></a>

### Files: opening and replacement

For regular files, audit the flag combinations of
[`open()` in POSIX.1-2024](https://pubs.opengroup.org/onlinepubs/9799919799/functions/open.html)
against the [MaiaVFS contract](../../include/maia/services/vfs.h):

| POSIX open (with write access) | Candidate native operation |
|---|---|
| Neither `O_CREAT` nor `O_TRUNC` | Opens only the existing file, without changing its length at open |
| `O_CREAT` without `O_EXCL` or `O_TRUNC` | `CREATE`: creates if absent, preserves the content if existing |
| `O_CREAT \| O_EXCL` | `CREATE_NEW`: exclusive creation; an existing destination results in `EEXIST` |
| `O_CREAT \| O_TRUNC` without `O_EXCL` | `CREATE \| TRUNCATE`: creates if absent or zeroes the length on open |
| `O_TRUNC` without `O_CREAT` | Gap: the VFS currently requires `CREATE` to truncate on open. If included, it must truncate only an existing file; an absent path must fail with `ENOENT`, without creating a file |

Validate these semantics with before/after content tests, absent destination and
concurrent exclusive creation. Do not simulate exclusive opening or truncation
without creation with an existence check separate from the operation.

`http-download` continues to use `CREATE_NEW` by default: truncating on open
would lose the previous content if the transfer failed. If explicit
overwriting is offered in the future, evaluate writing, syncing and closing a
temporary file on the same volume before replacing the destination. This is separate
from `open()` and depends on a native replace operation: MaiaVFS does not yet
expose it and [FatFs `f_rename()`](../../third_party/fatfs/src/ff.c)
refuses an existing destination. Do not use `unlink` followed by `rename` as
equivalent to [POSIX `rename()`](https://pubs.opengroup.org/onlinepubs/9799919799/functions/rename.html):
the destination could become absent. Separately validate visibility for
concurrent readers and recovery after power failure; do not infer one
guarantee from the other. `rename()` is not part of the initial subset per this record.

## Incremental delivery and acceptance

1. **Inventory and contract:** choose the normative POSIX version, first consumer
   and support matrix. Estimate changes; if there is a broad refactor, reduce
   the subset or postpone the interface, instead of rewriting the functional base.
2. **First small group:** isolated optional build and one useful API family.
   Create missing native primitives in separate, reusable increments.
3. **Expand as needed:** add matrix groups only after testing
   the previous ones. Do not modify shell/MaiaScript to force the use of POSIX.
4. **Validate each increment:** return/error contracts, exhaustion, unsupported
   attributes, deadlines, contention, termination/reuse and absence of leaks.
   Use host/sanitizers for algorithms and hardware for real concurrency.
5. **Regress the full system:** POSIX disabled and enabled; native tasks
   coexisting with POSIX threads; desktop, shell, MaiaScript/apps and drivers.
   Check map/symbols/link dependencies and memory cost. SMP will be
   tested if supported, without using local IRQ exclusion as a cross-core lock.
6. **Publish a rollback point:** logs, configuration, limits, documentation,
   descriptive commit and push after each verified unit, maintaining recovery.

Acceptance of the first delivery: a recompiled C program using only the
declared subset runs on the target; negative cases fail correctly;
native regressions pass; the disabled build does not require the layer; the final image
remains free of prohibited runtimes. Compiling wrappers or passing mocks is not enough.

Outside the first stage: `fork`, `exec`, isolated processes, virtual memory,
complex signals, asynchronous cancellation, sockets/networking and full conformance.
Any expansion needs its own scope and tests.

## References and status of this record

- [Native architecture and non-goals](../architecture/OVERVIEW.md).
- [Requirements, especially R-002](../requirements/REQUIREMENTS.md).
- [Currently validated context/stacks](../audits/native-stack-protection.md).
- [Zephyr: POSIX profiles and historical status of IEEE 1003.13](https://docs.zephyrproject.org/latest/services/portability/posix/aep/index.html).
  Profile reference, not a source of code nor a definition of our subset.
- [The Open Group: POSIX.1-2024, pthread_create](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_create.html)
  and [general interface conventions](https://pubs.opengroup.org/onlinepubs/9799919799/functions/V2_chap02.html).
  Revalidate the chosen edition and each contract at the inventory stage; automated
  access to these two pages returned HTTP 403 in this lookup.

This increment adds only planning and references in the roadmap/status/
handoff. POSIX implementation and execution tests: **NOT RUN — they do not exist at this
stage**. No change to firmware, parser, ABI, configuration or device access.
Validation of this record: local links and diff consistency. Main future
risk: semantic gaps requiring more primitives than expected; the prior
inventory and separate increments limit that impact. The next immediate task
remains the incremental audit/integration of the native drivers.
