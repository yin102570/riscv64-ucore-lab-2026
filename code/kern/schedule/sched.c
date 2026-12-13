#include <assert.h>
#include <default_sched.h>
#include <list.h>
#include <proc.h>
#include <sched.h>
#include <stdio.h>
#include <sync.h>

// lab6 function3 2410749
/* 定义调度类选择宏，默认使用 RR 以通过 make grade，传入 -DSCHED_CLASS=1 切换为 Stride。 */
#define SCHED_RR     0
#define SCHED_STRIDE 1

#ifndef SCHED_CLASS
#define SCHED_CLASS SCHED_RR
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
        sched_class->enqueue(rq, proc);
    }
}

static inline void
sched_class_dequeue(struct proc_struct *proc)
{
    sched_class->dequeue(rq, proc);
}

static inline struct proc_struct *
sched_class_pick_next(void)
{
    return sched_class->pick_next(rq);
}

void
sched_class_proc_tick(struct proc_struct *proc)
{
    if (proc != idleproc) {
        sched_class->proc_tick(rq, proc);
    } else {
        /* An idle CPU should look for work on the next trap return. */
        proc->need_resched = 1;
    }
}

void
sched_init(void)
{
    // lab6 function3 2410749
    /* 按编译宏在唯一选择点绑定调度类，后续 Challenge 算法可直接在此扩展分支。 */
#if SCHED_CLASS == SCHED_STRIDE
    sched_class = &stride_sched_class;
#else
    sched_class = &default_sched_class;
#endif

    rq = &__rq;
    rq->max_time_slice = MAX_TIME_SLICE;
    sched_class->init(rq);

    cprintf("sched class: %s\n", sched_class->name);
}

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
