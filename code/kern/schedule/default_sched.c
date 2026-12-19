#include <assert.h>
#include <defs.h>
#include <default_sched.h>
#include <list.h>
#include <proc.h>

/*
 * Round Robin: ready processes form one FIFO list.  Every enqueue is at the
 * tail, every selection is from the head, and a process that consumes its
 * slice is put back at the tail by schedule().  The remaining slice is kept
 * when a process voluntarily yields, so a yield cannot reset its budget.
 */

// lab6 function2 2410665
static void
RR_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
}

// lab6 function2 2410665
static void
RR_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == NULL);

    /* A fresh proc has time_slice == 0; a proc that just used up its slice
     * also arrives here with 0.  A voluntarily yielding proc keeps the
     * positive remainder, which is the intended "no free refill" rule. */
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice) {
        proc->time_slice = rq->max_time_slice;
    }

    list_add_before(&rq->run_list, &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;
}

// lab6 function2 2410665
static void
RR_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq);
    assert(rq->proc_num > 0);

    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

// lab6 function2 2410665
static struct proc_struct *
RR_pick_next(struct run_queue *rq)
{
    if (list_empty(&rq->run_list)) {
        return NULL;
    }
    sched_count_comparison();
    return le2proc(list_next(&rq->run_list), run_link);
}

// lab6 function2 2410665
static void
RR_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    (void)rq;
    if (proc->time_slice > 0) {
        proc->time_slice--;
    }
    if (proc->time_slice == 0) {
        proc->need_resched = 1;
    }
}

struct sched_class default_sched_class = {
    .name = "RR_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = RR_pick_next,
    .proc_tick = RR_proc_tick,
};
