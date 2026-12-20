#include <assert.h>
#include <default_sched.h>
#include <list.h>
#include <proc.h>
#include <sched.h>
#include <stdio.h>
#include <sync.h>

#define SCHED_RR 0
#define SCHED_STRIDE 1
#define SCHED_FIFO 2
#define SCHED_SJF 3
#define SCHED_PRIORITY 4
#define SCHED_HRRN 5

#ifndef SCHED_CLASS
#define SCHED_CLASS SCHED_STRIDE
#endif

/*
 * Mechanism layer.  This file owns the only run queue and the state
 * transitions around it; it must not contain any RR/Stride-specific test.
 */
static struct sched_class *sched_class;
static struct run_queue *rq;
static struct run_queue __rq;

static inline void
sched_class_enqueue(struct proc_struct *proc)
{
    /* idleproc is the fallback, never a member of a runnable queue. */
    if (proc != idleproc) {
        proc->sched_enqueue_tick = rq->clock;
#if SCHED_METRICS
        if (!proc->sched_has_arrived) {
            proc->sched_arrival_tick = rq->clock;
            proc->sched_comparisons_at_arrival = rq->comparisons;
            proc->sched_has_arrived = 1;
        }
#endif
        sched_class->enqueue(rq, proc);
    }
}

static inline void
sched_class_dequeue(struct proc_struct *proc)
{
#if SCHED_METRICS
    if (proc != idleproc && proc->sched_enqueue_tick <= rq->clock) {
        proc->sched_wait_ticks += rq->clock - proc->sched_enqueue_tick;
    }
#endif
    sched_class->dequeue(rq, proc);
}

static inline struct proc_struct *
sched_class_pick_next(void)
{
    struct proc_struct *proc = sched_class->pick_next(rq);
#if SCHED_METRICS
    if (proc != NULL) {
        /* 仅将非空就绪队列的有效选择计入 decisions，空队列回退单列。 */
        rq->decisions++;
        if (!proc->sched_has_dispatched) {
            proc->sched_first_dispatch_tick = rq->clock;
            proc->sched_has_dispatched = 1;
        }
    } else {
        rq->idle_decisions++;
    }
#endif
    return proc;
}

void
sched_class_proc_tick(struct proc_struct *proc)
{
    rq->clock++;
    if (proc != idleproc) {
        proc->sched_run_ticks++;
        sched_class->proc_tick(rq, proc);
    } else {
        /* An idle CPU should look for work on the next trap return. */
        proc->need_resched = 1;
    }
}

void
sched_init(void)
{
#if SCHED_CLASS == SCHED_RR
    sched_class = &default_sched_class;
#elif SCHED_CLASS == SCHED_STRIDE
    sched_class = &stride_sched_class;
#elif SCHED_CLASS == SCHED_FIFO
    sched_class = &fifo_sched_class;
#elif SCHED_CLASS == SCHED_SJF
    sched_class = &sjf_sched_class;
#elif SCHED_CLASS == SCHED_PRIORITY
    sched_class = &priority_sched_class;
#elif SCHED_CLASS == SCHED_HRRN
    sched_class = &hrrn_sched_class;
#else
#error "Unsupported SCHED_CLASS"
#endif

    rq = &__rq;
    rq->max_time_slice = MAX_TIME_SLICE;
    rq->clock = 0;
    rq->comparisons = 0;
    rq->decisions = 0;
    rq->idle_decisions = 0;
    rq->metrics_enabled = (SCHED_METRICS != 0);
    sched_class->init(rq);

    cprintf("sched class: %s\n", sched_class->name);
}

#if SCHED_METRICS
void
sched_count_comparison(void)
{
    if (rq != NULL) {
        rq->comparisons++;
    }
}

void
sched_print_exit_metrics(struct proc_struct *proc)
{
    if (!rq->metrics_enabled || !proc->sched_metrics_enabled ||
        !proc->sched_has_arrived || proc->mm == NULL) {
        return;
    }
    uint32_t response = proc->sched_first_dispatch_tick - proc->sched_arrival_tick;
    uint32_t turnaround = rq->clock - proc->sched_arrival_tick;
    cprintf("SCHED_METRIC pid=%d name=%s hint=%d weight=%d response=%d wait=%d run=%d turnaround=%d global_comparisons_delta=%d\n",
            proc->pid, proc->name, proc->lab6_sched_hint, proc->lab6_priority,
            response, proc->sched_wait_ticks, proc->sched_run_ticks, turnaround,
            (uint32_t)(rq->comparisons - proc->sched_comparisons_at_arrival));
}

void
sched_print_summary(void)
{
    if (rq->metrics_enabled) {
        /* 放大 100 倍保留两位小数，避免整数除法截断为 0。 */
        uint32_t avg_x100 = rq->decisions == 0
            ? 0
            : (uint32_t)(rq->comparisons * 100 / rq->decisions);
        cprintf("SCHED_TOTAL policy=%s ticks=%d decisions=%d idle_decisions=%d comparisons=%d comparisons_per_decision_x100=%d\n",
                sched_class->name, rq->clock, (uint32_t)rq->decisions,
                (uint32_t)rq->idle_decisions, (uint32_t)rq->comparisons, avg_x100);
    }
}

#endif /* SCHED_METRICS */

void
wakeup_proc(struct proc_struct *proc)
{
    assert(proc->state != PROC_ZOMBIE);

    bool intr_flag;
    local_intr_save(intr_flag);
    {
        if (proc->state != PROC_RUNNABLE) {
            proc->state = PROC_RUNNABLE;
            proc->wait_state = 0;
            /* The running proc is already on the CPU, not in the queue. */
            if (proc != current) {
                sched_class_enqueue(proc);
            }
        }
    }
    local_intr_restore(intr_flag);
}

void
schedule(void)
{
    bool intr_flag;
    struct proc_struct *next;

    local_intr_save(intr_flag);
    {
        current->need_resched = 0;

        /* A runnable proc gives up the CPU but stays eligible. */
        if (current->state == PROC_RUNNABLE) {
            sched_class_enqueue(current);
        }

        if ((next = sched_class_pick_next()) != NULL) {
            sched_class_dequeue(next);
        }
        if (next == NULL) {
            next = idleproc;
        }

        next->runs++;
        if (next != current) {
            proc_run(next);
        }
    }
    local_intr_restore(intr_flag);
}
