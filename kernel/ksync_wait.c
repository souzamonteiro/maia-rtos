#include <maia/kernel.h>
#include <maia/arch/irq.h>

static uint32_t current_waiter_bit(maia_task_id_t *task_id) {
    uintptr_t irq = maia_arch_irq_save();
    int interrupts_enabled = irq != 0U;
    maia_arch_irq_restore(irq);
    maia_task_id_t current = maia_task_current_id();
    if (task_id != NULL) *task_id = current;
    if (!interrupts_enabled || current < 0 || (uint32_t)current >= MAIA_MAX_TASKS) return 0U;
    return UINT32_C(1) << (uint32_t)current;
}

static void clear_mutex_waiter(maia_mutex_t *mtx, uint32_t bit) {
    uintptr_t irq = maia_arch_irq_save();
    mtx->waiters &= ~bit;
    maia_arch_irq_restore(irq);
}

static void clear_sem_waiter(maia_sem_t *sem, uint32_t bit) {
    uintptr_t irq = maia_arch_irq_save();
    sem->waiters &= ~bit;
    maia_arch_irq_restore(irq);
}

static void clear_queue_waiter(maia_queue_t *q, uint32_t bit, int sender) {
    uintptr_t irq = maia_arch_irq_save();
    if (sender) q->send_waiters &= ~bit;
    else q->recv_waiters &= ~bit;
    maia_arch_irq_restore(irq);
}

static uint32_t remaining_timeout(uint64_t start_tick, uint32_t timeout_ticks) {
    if (timeout_ticks == MAIA_TASK_WAIT_FOREVER) return MAIA_TASK_WAIT_FOREVER;
    uint64_t elapsed = maia_tick_get() - start_tick;
    if (elapsed >= timeout_ticks) return 0U;
    return timeout_ticks - (uint32_t)elapsed;
}

maia_status_t maia_mutex_lock(maia_mutex_t *mtx, uint32_t timeout_ticks) {
    if (mtx == NULL) return MAIA_ERR_INVALID;
    maia_task_id_t task_id;
    uint32_t bit = current_waiter_bit(&task_id);
    if (bit == 0U) return MAIA_ERR_PERM;

    uint64_t start_tick = maia_tick_get();
    for (;;) {
        maia_status_t status = maia_mutex_trylock(mtx, task_id);
        if (status == MAIA_OK) {
            clear_mutex_waiter(mtx, bit);
            return MAIA_OK;
        }
        if (status != MAIA_ERR_BUSY) {
            clear_mutex_waiter(mtx, bit);
            return status;
        }
        if (timeout_ticks == 0U) return MAIA_ERR_BUSY;

        uintptr_t irq = maia_arch_irq_save();
        mtx->waiters |= bit;
        maia_arch_irq_restore(irq);

        status = maia_mutex_trylock(mtx, task_id);
        if (status == MAIA_OK) {
            clear_mutex_waiter(mtx, bit);
            return MAIA_OK;
        }
        if (status != MAIA_ERR_BUSY) {
            clear_mutex_waiter(mtx, bit);
            return status;
        }

        uint32_t remaining = remaining_timeout(start_tick, timeout_ticks);
        if (remaining == 0U) {
            clear_mutex_waiter(mtx, bit);
            return MAIA_ERR_TIMEOUT;
        }
        status = maia_task_wait_notification(remaining);
        if (status != MAIA_OK && status != MAIA_ERR_TIMEOUT) {
            clear_mutex_waiter(mtx, bit);
            return status;
        }
    }
}

maia_status_t maia_sem_wait(maia_sem_t *sem, uint32_t timeout_ticks) {
    if (sem == NULL) return MAIA_ERR_INVALID;
    uint32_t bit = current_waiter_bit(NULL);
    if (bit == 0U) return MAIA_ERR_PERM;

    uint64_t start_tick = maia_tick_get();
    for (;;) {
        maia_status_t status = maia_sem_trywait(sem);
        if (status == MAIA_OK) {
            clear_sem_waiter(sem, bit);
            return MAIA_OK;
        }
        if (status != MAIA_ERR_EMPTY) {
            clear_sem_waiter(sem, bit);
            return status;
        }
        if (timeout_ticks == 0U) return MAIA_ERR_EMPTY;

        uintptr_t irq = maia_arch_irq_save();
        sem->waiters |= bit;
        maia_arch_irq_restore(irq);

        status = maia_sem_trywait(sem);
        if (status == MAIA_OK) {
            clear_sem_waiter(sem, bit);
            return MAIA_OK;
        }
        if (status != MAIA_ERR_EMPTY) {
            clear_sem_waiter(sem, bit);
            return status;
        }

        uint32_t remaining = remaining_timeout(start_tick, timeout_ticks);
        if (remaining == 0U) {
            clear_sem_waiter(sem, bit);
            return MAIA_ERR_TIMEOUT;
        }
        status = maia_task_wait_notification(remaining);
        if (status != MAIA_OK && status != MAIA_ERR_TIMEOUT) {
            clear_sem_waiter(sem, bit);
            return status;
        }
    }
}

maia_status_t maia_queue_send_wait(maia_queue_t *q, const void *item, uint32_t timeout_ticks) {
    if (q == NULL || item == NULL) return MAIA_ERR_INVALID;
    uint32_t bit = current_waiter_bit(NULL);
    if (bit == 0U) return MAIA_ERR_PERM;

    uint64_t start_tick = maia_tick_get();
    int registered = 0;
    for (;;) {
        maia_status_t status = maia_queue_send(q, item);
        if (status == MAIA_OK) {
            if (registered) clear_queue_waiter(q, bit, 1);
            return MAIA_OK;
        }
        if (status != MAIA_ERR_FULL) {
            if (registered) clear_queue_waiter(q, bit, 1);
            return status;
        }
        if (timeout_ticks == 0U) return MAIA_ERR_FULL;

        uintptr_t irq = maia_arch_irq_save();
        q->send_waiters |= bit;
        maia_arch_irq_restore(irq);
        registered = 1;

        status = maia_queue_send(q, item);
        if (status == MAIA_OK) {
            clear_queue_waiter(q, bit, 1);
            return MAIA_OK;
        }
        if (status != MAIA_ERR_FULL) {
            clear_queue_waiter(q, bit, 1);
            return status;
        }

        uint32_t remaining = remaining_timeout(start_tick, timeout_ticks);
        if (remaining == 0U) {
            clear_queue_waiter(q, bit, 1);
            return MAIA_ERR_TIMEOUT;
        }
        status = maia_task_wait_notification(remaining);
        if (status != MAIA_OK && status != MAIA_ERR_TIMEOUT) {
            clear_queue_waiter(q, bit, 1);
            return status;
        }
    }
}

maia_status_t maia_queue_recv_wait(maia_queue_t *q, void *out_item, uint32_t timeout_ticks) {
    if (q == NULL || out_item == NULL) return MAIA_ERR_INVALID;
    uint32_t bit = current_waiter_bit(NULL);
    if (bit == 0U) return MAIA_ERR_PERM;

    uint64_t start_tick = maia_tick_get();
    int registered = 0;
    for (;;) {
        maia_status_t status = maia_queue_recv(q, out_item);
        if (status == MAIA_OK) {
            if (registered) clear_queue_waiter(q, bit, 0);
            return MAIA_OK;
        }
        if (status != MAIA_ERR_EMPTY) {
            if (registered) clear_queue_waiter(q, bit, 0);
            return status;
        }
        if (timeout_ticks == 0U) return MAIA_ERR_EMPTY;

        uintptr_t irq = maia_arch_irq_save();
        q->recv_waiters |= bit;
        maia_arch_irq_restore(irq);
        registered = 1;

        status = maia_queue_recv(q, out_item);
        if (status == MAIA_OK) {
            clear_queue_waiter(q, bit, 0);
            return MAIA_OK;
        }
        if (status != MAIA_ERR_EMPTY) {
            clear_queue_waiter(q, bit, 0);
            return status;
        }

        uint32_t remaining = remaining_timeout(start_tick, timeout_ticks);
        if (remaining == 0U) {
            clear_queue_waiter(q, bit, 0);
            return MAIA_ERR_TIMEOUT;
        }
        status = maia_task_wait_notification(remaining);
        if (status != MAIA_OK && status != MAIA_ERR_TIMEOUT) {
            clear_queue_waiter(q, bit, 0);
            return status;
        }
    }
}
