#ifndef __KERN_SCHEDULE_SCHED_H__
#define __KERN_SCHEDULE_SCHED_H__

#include <defs.h>
#include <list.h>
#include <skew_heap.h>

#define MAX_TIME_SLICE 5

#ifndef SCHED_METRICS
#define SCHED_METRICS 0
#endif

struct proc_struct;
struct run_queue;

/*
 * The scheduling framework keeps policy behind five function pointers.
 * sched.c only knows this interface; RR, Stride and any later algorithm
 * provide their own table and never appear in schedule()'s control flow.
 */
struct sched_class
{
    const char *name;
    void (*init)(struct run_queue *rq);
    void (*enqueue)(struct run_queue *rq, struct proc_struct *proc);
    void (*dequeue)(struct run_queue *rq, struct proc_struct *proc);
    struct proc_struct *(*pick_next)(struct run_queue *rq);
    void (*proc_tick)(struct run_queue *rq, struct proc_struct *proc);
};

/*
 * One global run queue (ucore is single-core here).  RR uses run_list;
 * Stride uses lab6_run_pool.  Both are kept so a scheduler can be replaced
 * without changing the queue type seen by the framework.
 */
struct run_queue
{
    list_entry_t run_list;
    unsigned int proc_num;
    int max_time_slice;
    skew_heap_entry_t *lab6_run_pool;
    uint32_t clock;
    uint64_t comparisons;
    uint64_t decisions;
    uint64_t idle_decisions;
    bool metrics_enabled;
};

void sched_init(void);
void wakeup_proc(struct proc_struct *proc);
void schedule(void);
void sched_class_proc_tick(struct proc_struct *proc);
#if SCHED_METRICS
void sched_print_exit_metrics(struct proc_struct *proc);
void sched_print_summary(void);
void sched_count_comparison(void);
#else
static inline void sched_print_exit_metrics(struct proc_struct *proc) { (void)proc; }
static inline void sched_print_summary(void) {}
static inline void sched_count_comparison(void) {}
#endif

#endif /* !__KERN_SCHEDULE_SCHED_H__ */
