#include "lwip/sys.h"

#include <maia/arch/irq.h>
#include <maia/kernel.h>

#include <string.h>

#define MAIA_LWIP_DEFAULT_MBOX_SIZE 8U
#define MAIA_LWIP_MAX_THREADS 4U
#define MAIA_LWIP_DEFAULT_THREAD_STACK_BYTES 4096U
#define MAIA_LWIP_MIN_THREAD_STACK_BYTES 1024U

typedef struct maia_lwip_thread_slot {
    lwip_thread_fn entry;
    void *arg;
    void *stack;
    size_t stack_size;
    maia_task_id_t task_id;
    uint8_t in_use;
    uint8_t returned;
    char name[MAIA_TASK_NAME_MAX];
} maia_lwip_thread_slot_t;

static maia_lwip_thread_slot_t g_thread_slots[MAIA_LWIP_MAX_THREADS];
static uint8_t g_sys_initialized;

static _Noreturn void sys_arch_fail(const char *message) {
    LWIP_PLATFORM_ASSERT(message);
}

static uint32_t timeout_ms_to_ticks(uint32_t timeout_ms) {
    /* The Tab5 product runs the scheduler at 1000 Hz. */
    return timeout_ms == MAIA_TASK_WAIT_FOREVER ? timeout_ms - 1U : timeout_ms;
}

static u32_t elapsed_ms(uint64_t start_us) {
    uint64_t now_us = maia_time_us();
    uint64_t elapsed = now_us >= start_us ? now_us - start_us : 0U;
    uint64_t milliseconds = elapsed / 1000U;
    return milliseconds >= SYS_ARCH_TIMEOUT ? SYS_ARCH_TIMEOUT - 1U : (u32_t)milliseconds;
}

static int task_has_exited(const maia_lwip_thread_slot_t *slot) {
    maia_task_info_t info;
    maia_status_t status = maia_task_get_info((uint32_t)slot->task_id, &info);
    if (status == MAIA_ERR_EMPTY) return 1;
    if (status != MAIA_OK) sys_arch_fail("sys_thread_new: Maia task lookup failed");
    return info.state == MAIA_TASK_EXITED || info.stack_size != slot->stack_size ||
           strncmp(info.name, slot->name, sizeof(slot->name)) != 0;
}

static void reap_thread_slots(void) {
    for (size_t index = 0U; index < MAIA_LWIP_MAX_THREADS; ++index) {
        maia_lwip_thread_slot_t *slot = &g_thread_slots[index];
        if (slot->in_use != 0U && slot->returned != 0U &&
            slot->task_id >= 0 && task_has_exited(slot))
            slot->in_use = 0U;
    }
}

static void copy_thread_name(char destination[MAIA_TASK_NAME_MAX],
                             const char *source) {
    size_t index = 0U;
    if (source == NULL) source = "lwip";
    while (index + 1U < MAIA_TASK_NAME_MAX && source[index] != '\0') {
        destination[index] = source[index];
        ++index;
    }
    destination[index] = '\0';
}

static uint8_t map_priority(int priority) {
    if (priority >= (int)MAIA_PRIO_REALTIME) return MAIA_PRIO_REALTIME;
    if (priority >= (int)MAIA_PRIO_HIGH) return MAIA_PRIO_HIGH;
    if (priority >= (int)MAIA_PRIO_NORMAL) return MAIA_PRIO_NORMAL;
    return MAIA_PRIO_LOW;
}

static void thread_entry(void *arg) {
    maia_lwip_thread_slot_t *slot = (maia_lwip_thread_slot_t *)arg;
    lwip_thread_fn entry = slot->entry;
    void *thread_arg = slot->arg;
    entry(thread_arg);
    sys_prot_t protection = sys_arch_protect();
    slot->returned = 1U;
    sys_arch_unprotect(protection);
    maia_task_exit_current();
}

void sys_init(void) {
    sys_prot_t protection = sys_arch_protect();
    if (g_sys_initialized == 0U) {
        memset(g_thread_slots, 0, sizeof(g_thread_slots));
        for (size_t index = 0U; index < MAIA_LWIP_MAX_THREADS; ++index)
            g_thread_slots[index].task_id = -1;
        g_sys_initialized = 1U;
    }
    sys_arch_unprotect(protection);
}

err_t sys_sem_new(sys_sem_t *sem, u8_t count) {
    if (sem == NULL || count > 1U) return ERR_ARG;
    if (maia_sem_init(&sem->native, count, 1U) != MAIA_OK) return ERR_MEM;
    sem->initialized = 1U;
    return ERR_OK;
}

void sys_sem_signal(sys_sem_t *sem) {
    if (!sys_sem_valid(sem)) sys_arch_fail("sys_sem_signal: invalid semaphore");
    maia_status_t status = maia_sem_post(&sem->native);
    if (status != MAIA_OK && status != MAIA_ERR_FULL)
        sys_arch_fail("sys_sem_signal: Maia semaphore failure");
}

u32_t sys_arch_sem_wait(sys_sem_t *sem, u32_t timeout_ms) {
    if (!sys_sem_valid(sem)) sys_arch_fail("sys_arch_sem_wait: invalid semaphore");
    uint64_t start_us = maia_time_us();
    uint32_t timeout_ticks = timeout_ms == 0U
        ? MAIA_TASK_WAIT_FOREVER : timeout_ms_to_ticks(timeout_ms);
    maia_status_t status = maia_sem_wait(&sem->native, timeout_ticks);
    if (status == MAIA_ERR_TIMEOUT) return SYS_ARCH_TIMEOUT;
    if (status != MAIA_OK) sys_arch_fail("sys_arch_sem_wait: Maia semaphore failure");
    return elapsed_ms(start_us);
}

void sys_sem_free(sys_sem_t *sem) {
    if (!sys_sem_valid(sem)) return;
    sem->initialized = 0U;
}

err_t sys_mutex_new(sys_mutex_t *mutex) {
    if (mutex == NULL) return ERR_ARG;
    if (maia_mutex_init(&mutex->native) != MAIA_OK) return ERR_MEM;
    mutex->initialized = 1U;
    return ERR_OK;
}

void sys_mutex_lock(sys_mutex_t *mutex) {
    if (!sys_mutex_valid(mutex)) sys_arch_fail("sys_mutex_lock: invalid mutex");
    if (maia_mutex_lock(&mutex->native, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        sys_arch_fail("sys_mutex_lock: Maia mutex failure");
}

void sys_mutex_unlock(sys_mutex_t *mutex) {
    if (!sys_mutex_valid(mutex)) sys_arch_fail("sys_mutex_unlock: invalid mutex");
    if (maia_mutex_unlock(&mutex->native, maia_task_current_id()) != MAIA_OK)
        sys_arch_fail("sys_mutex_unlock: Maia mutex failure");
}

void sys_mutex_free(sys_mutex_t *mutex) {
    if (!sys_mutex_valid(mutex)) return;
    if (mutex->native.locked != 0U)
        sys_arch_fail("sys_mutex_free: mutex is locked");
    mutex->initialized = 0U;
}

err_t sys_mbox_new(sys_mbox_t *mbox, int size) {
    if (mbox == NULL) return ERR_ARG;
    size_t capacity = size > 0 ? (size_t)size : MAIA_LWIP_DEFAULT_MBOX_SIZE;
    if (capacity > SIZE_MAX / sizeof(void *)) return ERR_MEM;
    size_t bytes = capacity * sizeof(void *);
    void *storage = maia_mem_alloc_aligned(bytes, _Alignof(void *));
    if (storage == NULL) return ERR_MEM;
    if (maia_queue_init(&mbox->native, storage, sizeof(void *), capacity) != MAIA_OK) {
        (void)maia_mem_free(storage);
        return ERR_MEM;
    }
    mbox->storage = storage;
    mbox->capacity = capacity;
    mbox->initialized = 1U;
    return ERR_OK;
}

void sys_mbox_post(sys_mbox_t *mbox, void *message) {
    if (!sys_mbox_valid(mbox)) sys_arch_fail("sys_mbox_post: invalid mailbox");
    if (maia_queue_send_wait(&mbox->native, &message,
                             MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        sys_arch_fail("sys_mbox_post: Maia queue failure");
}

err_t sys_mbox_trypost(sys_mbox_t *mbox, void *message) {
    if (!sys_mbox_valid(mbox)) return ERR_ARG;
    maia_status_t status = maia_queue_send(&mbox->native, &message);
    if (status == MAIA_OK) return ERR_OK;
    if (status == MAIA_ERR_FULL) return ERR_MEM;
    return ERR_ARG;
}

err_t sys_mbox_trypost_fromisr(sys_mbox_t *mbox, void *message) {
    return sys_mbox_trypost(mbox, message);
}

u32_t sys_arch_mbox_fetch(sys_mbox_t *mbox, void **message, u32_t timeout_ms) {
    if (!sys_mbox_valid(mbox)) sys_arch_fail("sys_arch_mbox_fetch: invalid mailbox");
    uint64_t start_us = maia_time_us();
    uint32_t timeout_ticks = timeout_ms == 0U
        ? MAIA_TASK_WAIT_FOREVER : timeout_ms_to_ticks(timeout_ms);
    void *received = NULL;
    maia_status_t status = maia_queue_recv_wait(&mbox->native, &received,
                                                 timeout_ticks);
    if (status == MAIA_ERR_TIMEOUT) return SYS_ARCH_TIMEOUT;
    if (status != MAIA_OK) sys_arch_fail("sys_arch_mbox_fetch: Maia queue failure");
    if (message != NULL) *message = received;
    return elapsed_ms(start_us);
}

u32_t sys_arch_mbox_tryfetch(sys_mbox_t *mbox, void **message) {
    if (!sys_mbox_valid(mbox)) return SYS_MBOX_EMPTY;
    void *received = NULL;
    maia_status_t status = maia_queue_recv(&mbox->native, &received);
    if (status == MAIA_ERR_EMPTY) return SYS_MBOX_EMPTY;
    if (status != MAIA_OK) sys_arch_fail("sys_arch_mbox_tryfetch: Maia queue failure");
    if (message != NULL) *message = received;
    return 0U;
}

void sys_mbox_free(sys_mbox_t *mbox) {
    if (!sys_mbox_valid(mbox)) return;
    if (maia_queue_count(&mbox->native) != 0U)
        sys_arch_fail("sys_mbox_free: mailbox is not empty");
    if (maia_mem_free(mbox->storage) != MAIA_OK)
        sys_arch_fail("sys_mbox_free: Maia allocation failure");
    mbox->storage = NULL;
    mbox->capacity = 0U;
    mbox->initialized = 0U;
}

sys_thread_t sys_thread_new(const char *name, lwip_thread_fn entry,
                            void *arg, int stacksize, int priority) {
    if (entry == NULL) sys_arch_fail("sys_thread_new: null entry");
    size_t requested_stack = stacksize > 0
        ? (size_t)stacksize : MAIA_LWIP_DEFAULT_THREAD_STACK_BYTES;
    if (requested_stack < MAIA_LWIP_MIN_THREAD_STACK_BYTES)
        requested_stack = MAIA_LWIP_MIN_THREAD_STACK_BYTES;

    sys_init();
    sys_prot_t protection = sys_arch_protect();
    reap_thread_slots();
    maia_lwip_thread_slot_t *slot = NULL;
    for (size_t index = 0U; index < MAIA_LWIP_MAX_THREADS; ++index) {
        if (g_thread_slots[index].in_use == 0U) {
            slot = &g_thread_slots[index];
            break;
        }
    }
    if (slot == NULL) {
        sys_arch_unprotect(protection);
        sys_arch_fail("sys_thread_new: Maia thread slots exhausted");
    }

    if (slot->stack == NULL || slot->stack_size < requested_stack) {
        void *new_stack = maia_mem_alloc_aligned(requested_stack, 16U);
        if (new_stack == NULL) {
            sys_arch_unprotect(protection);
            sys_arch_fail("sys_thread_new: stack allocation failed");
        }
        if (slot->stack != NULL && maia_mem_free(slot->stack) != MAIA_OK) {
            (void)maia_mem_free(new_stack);
            sys_arch_unprotect(protection);
            sys_arch_fail("sys_thread_new: old stack release failed");
        }
        slot->stack = new_stack;
        slot->stack_size = requested_stack;
    }

    slot->entry = entry;
    slot->arg = arg;
    slot->in_use = 1U;
    slot->returned = 0U;
    slot->task_id = -1;
    copy_thread_name(slot->name, name);
    sys_arch_unprotect(protection);

    /* The reservation prevents reuse while task creation runs with IRQs enabled. */
    maia_task_id_t task_id = -1;
    maia_status_t status = maia_task_create(slot->name, thread_entry, slot,
                                             map_priority(priority), slot->stack,
                                             slot->stack_size, &task_id);
    if (status != MAIA_OK)
        sys_arch_fail("sys_thread_new: Maia task creation failed");

    protection = sys_arch_protect();
    slot->task_id = task_id;
    sys_arch_unprotect(protection);
    return task_id;
}

void sys_msleep(u32_t milliseconds) {
    maia_task_delay_ticks(timeout_ms_to_ticks(milliseconds));
}

u32_t sys_now(void) {
    return (u32_t)(maia_time_us() / 1000U);
}

u32_t sys_jiffies(void) {
    return (u32_t)maia_tick_get();
}

sys_prot_t sys_arch_protect(void) {
    return (sys_prot_t)maia_arch_irq_save();
}

void sys_arch_unprotect(sys_prot_t protection) {
    maia_arch_irq_restore((uintptr_t)protection);
}
