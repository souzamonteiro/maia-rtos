#ifndef MAIA_LWIP_ARCH_SYS_ARCH_H
#define MAIA_LWIP_ARCH_SYS_ARCH_H

#include <maia/kernel.h>

#include <stddef.h>
#include <stdint.h>

typedef struct sys_sem_s {
    maia_sem_t native;
    uint8_t initialized;
} sys_sem_t;

typedef struct sys_mutex_s {
    maia_mutex_t native;
    uint8_t initialized;
} sys_mutex_t;

typedef struct sys_mbox_s {
    maia_queue_t native;
    void *storage;
    size_t capacity;
    uint8_t initialized;
} sys_mbox_t;

typedef maia_task_id_t sys_thread_t;
typedef uintptr_t sys_prot_t;

#define LWIP_COMPAT_MUTEX 0

#define sys_sem_valid(sem) ((sem) != NULL && (sem)->initialized != 0U)
#define sys_sem_valid_val(sem) sys_sem_valid(&(sem))
#define sys_sem_set_invalid(sem) ((sem)->initialized = 0U)
#define sys_sem_set_invalid_val(sem) sys_sem_set_invalid(&(sem))

#define sys_mutex_valid(mutex) ((mutex) != NULL && (mutex)->initialized != 0U)
#define sys_mutex_valid_val(mutex) sys_mutex_valid(&(mutex))
#define sys_mutex_set_invalid(mutex) ((mutex)->initialized = 0U)
#define sys_mutex_set_invalid_val(mutex) sys_mutex_set_invalid(&(mutex))

#define sys_mbox_valid(mbox) ((mbox) != NULL && (mbox)->initialized != 0U)
#define sys_mbox_valid_val(mbox) sys_mbox_valid(&(mbox))
#define sys_mbox_set_invalid(mbox) ((mbox)->initialized = 0U)
#define sys_mbox_set_invalid_val(mbox) sys_mbox_set_invalid(&(mbox))

sys_prot_t sys_arch_protect(void);
void sys_arch_unprotect(sys_prot_t protection);

/* The port sleeps through the Maia scheduler; suppress lwIP's semaphore fallback. */
#define sys_msleep sys_msleep
void sys_msleep(uint32_t milliseconds);

#endif
