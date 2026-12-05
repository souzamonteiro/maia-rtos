/* MaiaRTOS product hooks for lwIP: assertion stop and kernel-heap memory. */

#include "lwip/opt.h"

#include <maia/arch/irq.h>
#include <maia/console.h>
#include <maia/kernel.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

void maia_lwip_platform_assert(const char *message) {
    maia_console_puts("[NET] lwIP assertion failed: ");
    maia_console_puts(message != NULL ? message : "(null)");
    maia_console_puts("\n");
    (void)maia_arch_irq_save_local();
    for (;;) __asm__ volatile("wfi");
}

#ifdef MAIA_LWIP_KERNEL_HEAP
void *maia_lwip_mem_malloc(size_t size) {
    return maia_mem_alloc_aligned(size, MEM_ALIGNMENT);
}

void *maia_lwip_mem_calloc(size_t count, size_t size) {
    if (size != 0U && count > SIZE_MAX / size) return NULL;
    void *pointer = maia_lwip_mem_malloc(count * size);
    if (pointer != NULL) memset(pointer, 0, count * size);
    return pointer;
}

void maia_lwip_mem_free(void *pointer) {
    if (pointer != NULL && maia_mem_free(pointer) != MAIA_OK)
        maia_lwip_platform_assert("maia_mem_free rejected an lwIP block");
}
#endif
