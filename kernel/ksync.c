#include <maia/kernel.h>
#include <maia/arch/irq.h>
#include <maia/scheduler_internal.h>

__attribute__((weak)) void maia_sync_task_wake(maia_task_id_t id) { (void)id; }

static void notify_waiters(uint32_t waiters) {
    for (uint32_t id = 0U; id < MAIA_MAX_TASKS; ++id) {
        if ((waiters & (UINT32_C(1) << id)) != 0U) {
            maia_sync_task_wake((maia_task_id_t)id);
        }
    }
}

static void copy_bytes(uint8_t *dst, const uint8_t *src, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        dst[i] = src[i];
#ifdef MAIA_QUEUE_TEST
        extern void maia_queue_test_copy_step(void);
        maia_queue_test_copy_step();
#endif
    }
}

maia_status_t maia_mutex_init(maia_mutex_t *mtx) {
    if (mtx == NULL) {
        return MAIA_ERR_INVALID;
    }
    mtx->locked        = 0U;
    mtx->owner_task_id = -1;
    mtx->lock_count    = 0U;
    mtx->waiters       = 0U;
    return MAIA_OK;
}

maia_status_t maia_mutex_trylock(maia_mutex_t *mtx, int32_t task_id) {
    if (mtx == NULL || task_id < 0) {
        return MAIA_ERR_INVALID;
    }
    uintptr_t irq = maia_arch_irq_save();
    maia_status_t status;
    if (mtx->locked == 0U) {
        mtx->locked        = 1U;
        mtx->owner_task_id = task_id;
        mtx->lock_count    = 1U;
        status = MAIA_OK;
    } else if (mtx->owner_task_id == task_id) {
        mtx->lock_count += 1U;
        status = MAIA_OK;
    } else {
        status = MAIA_ERR_BUSY;
    }
    maia_arch_irq_restore(irq);
    return status;
}

maia_status_t maia_mutex_unlock(maia_mutex_t *mtx, int32_t task_id) {
    if (mtx == NULL || task_id < 0) {
        return MAIA_ERR_INVALID;
    }
    uintptr_t irq = maia_arch_irq_save();
    maia_status_t status;
    uint32_t waiters = 0U;
    if (mtx->locked == 0U || mtx->owner_task_id != task_id) {
        status = MAIA_ERR_PERM;
    } else if (mtx->lock_count > 1U) {
        mtx->lock_count -= 1U;
        status = MAIA_OK;
    } else {
        mtx->lock_count    = 0U;
        mtx->owner_task_id = -1;
        mtx->locked        = 0U;
        waiters = mtx->waiters;
        mtx->waiters = 0U;
        status = MAIA_OK;
    }
    maia_arch_irq_restore(irq);
    notify_waiters(waiters);
    return status;
}

maia_status_t maia_sem_init(maia_sem_t *sem, uint32_t initial_count, uint32_t max_count) {
    if (sem == NULL || max_count == 0U || initial_count > max_count) {
        return MAIA_ERR_INVALID;
    }
    sem->count     = initial_count;
    sem->max_count = max_count;
    sem->waiters   = 0U;
    return MAIA_OK;
}

maia_status_t maia_sem_trywait(maia_sem_t *sem) {
    if (sem == NULL) {
        return MAIA_ERR_INVALID;
    }
    uintptr_t irq = maia_arch_irq_save();
    maia_status_t status = MAIA_OK;
    if (sem->count == 0U) status = MAIA_ERR_EMPTY;
    else sem->count -= 1U;
    maia_arch_irq_restore(irq);
    return status;
}

maia_status_t maia_sem_post(maia_sem_t *sem) {
    if (sem == NULL) {
        return MAIA_ERR_INVALID;
    }
    uintptr_t irq = maia_arch_irq_save();
    maia_status_t status = MAIA_OK;
    uint32_t waiters = 0U;
    if (sem->count >= sem->max_count) status = MAIA_ERR_FULL;
    else {
        sem->count += 1U;
        waiters = sem->waiters;
        sem->waiters = 0U;
    }
    maia_arch_irq_restore(irq);
    notify_waiters(waiters);
    return status;
}

uint32_t maia_sem_getvalue(const maia_sem_t *sem) {
    if (sem == NULL) {
        return 0U;
    }
    return sem->count;
}

/* Initialization/reinitialization requires exclusive ownership and no users.
 * Published objects/storage stay alive and immutable except through this API. */
maia_status_t maia_queue_init(maia_queue_t *q, void *storage, size_t item_size, size_t capacity) {
    if (q == NULL || storage == NULL || item_size == 0U ||
        item_size > MAIA_QUEUE_MAX_ITEM_BYTES || capacity == 0U ||
        capacity > SIZE_MAX / item_size ||
        capacity * item_size > UINTPTR_MAX - (uintptr_t)storage) {
        return MAIA_ERR_INVALID;
    }
    q->buffer    = (uint8_t *)storage;
    q->item_size = item_size;
    q->capacity  = capacity;
    q->head      = 0U;
    q->tail      = 0U;
    q->count     = 0U;
    q->send_waiters = 0U;
    q->recv_waiters = 0U;
    return MAIA_OK;
}

maia_status_t maia_queue_send(maia_queue_t *q, const void *item) {
    if (q == NULL || item == NULL) return MAIA_ERR_INVALID;
    uintptr_t irq = maia_arch_irq_save();
    maia_status_t status = MAIA_OK;
    uint32_t waiters = 0U;
    if (q->buffer == NULL) status = MAIA_ERR_INVALID;
    else if (q->count >= q->capacity) status = MAIA_ERR_FULL;
    else {
        copy_bytes(&q->buffer[q->tail * q->item_size], (const uint8_t *)item, q->item_size);
        if (++q->tail == q->capacity) q->tail = 0U;
        ++q->count;
        waiters = q->recv_waiters;
        q->recv_waiters = 0U;
    }
    maia_arch_irq_restore(irq);
    notify_waiters(waiters);
    return status;
}

maia_status_t maia_queue_recv(maia_queue_t *q, void *out_item) {
    if (q == NULL || out_item == NULL) return MAIA_ERR_INVALID;
    uintptr_t irq = maia_arch_irq_save();
    maia_status_t status = MAIA_OK;
    uint32_t waiters = 0U;
    if (q->buffer == NULL) status = MAIA_ERR_INVALID;
    else if (q->count == 0U) status = MAIA_ERR_EMPTY;
    else {
        copy_bytes((uint8_t *)out_item, &q->buffer[q->head * q->item_size], q->item_size);
        if (++q->head == q->capacity) q->head = 0U;
        --q->count;
        waiters = q->send_waiters;
        q->send_waiters = 0U;
    }
    maia_arch_irq_restore(irq);
    notify_waiters(waiters);
    return status;
}

size_t maia_queue_count(const maia_queue_t *q) {
    if (q == NULL) return 0U;
    uintptr_t irq = maia_arch_irq_save();
    size_t count = q->count;
    maia_arch_irq_restore(irq);
    return count;
}
