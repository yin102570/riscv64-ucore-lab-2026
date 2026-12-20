#include <assert.h>
#include <default_sched.h>
#include <defs.h>
#include <list.h>
#include <proc.h>
#include <sched.h>

static void
challenge_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
}

static void
challenge_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == NULL);
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice) {
        proc->time_slice = rq->max_time_slice;
    }
    proc->rq = rq;
    list_add_before(&rq->run_list, &proc->run_link);
    rq->proc_num++;
}

static void
challenge_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq);
    assert(rq->proc_num > 0);
    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

/* 将进程入队，若新入队进程优先级高于当前运行进程则立即请求抢占。 */
static void
priority_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    challenge_enqueue(rq, proc);
    if (current != NULL && current != proc &&
        (current == idleproc ||
         proc->lab6_priority > current->lab6_priority)) {
        current->need_resched = 1;
    }
}

static struct proc_struct *
scan_pick(struct run_queue *rq, int policy)
{
    list_entry_t *entry;
    struct proc_struct *best = NULL;
    for (entry = list_next(&rq->run_list); entry != &rq->run_list;
         entry = list_next(entry)) {
        struct proc_struct *candidate = le2proc(entry, run_link);
        if (best == NULL) {
            best = candidate;
            continue;
        }

#if SCHED_METRICS
        /* 仅在实际发生两两候选比较时累加比较次数。 */
        rq->comparisons++;
#endif
        bool replace = 0;
        if (policy == 1) {
            if (candidate->lab6_sched_hint < best->lab6_sched_hint) {
                replace = 1;
            }
        } else if (policy == 2) {
            if (candidate->lab6_priority > best->lab6_priority) {
                replace = 1;
            }
        } else if (policy == 3) {
            uint64_t candidate_wait = rq->clock - candidate->sched_enqueue_tick;
            uint64_t best_wait = rq->clock - best->sched_enqueue_tick;
            uint64_t candidate_service = candidate->lab6_sched_hint ?: 1;
            uint64_t best_service = best->lab6_sched_hint ?: 1;
            uint64_t candidate_num = candidate_wait + candidate_service;
            uint64_t best_num = best_wait + best_service;
            if (candidate_num * best_service > best_num * candidate_service) {
                replace = 1;
            }
        }
        if (replace) {
            best = candidate;
        }
    }
    return best;
}

static struct proc_struct *fifo_pick_next(struct run_queue *rq)
{
    return list_empty(&rq->run_list) ? NULL :
        le2proc(list_next(&rq->run_list), run_link);
}

static struct proc_struct *sjf_pick_next(struct run_queue *rq)
{
    return scan_pick(rq, 1);
}

static struct proc_struct *priority_pick_next(struct run_queue *rq)
{
    return scan_pick(rq, 2);
}

static struct proc_struct *hrrn_pick_next(struct run_queue *rq)
{
    return scan_pick(rq, 3);
}

static void
nonpreemptive_tick(struct run_queue *rq, struct proc_struct *proc)
{
    (void)rq;
    (void)proc;
}

/* 递减当前进程时间片，耗尽时置位 need_resched 实现同优先级轮转。 */
static void
priority_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    (void)rq;
    if (proc->time_slice > 0) {
        proc->time_slice--;
    }
    if (proc->time_slice == 0) {
        proc->need_resched = 1;
    }
}

#define DEFINE_CLASS(symbol, label, enqueuer, picker, ticker) \
struct sched_class symbol = { \
    .name = label, .init = challenge_init, .enqueue = enqueuer, \
    .dequeue = challenge_dequeue, .pick_next = picker, .proc_tick = ticker, \
}

DEFINE_CLASS(fifo_sched_class, "FIFO_scheduler", challenge_enqueue, fifo_pick_next, nonpreemptive_tick);
DEFINE_CLASS(sjf_sched_class, "SJF_scheduler", challenge_enqueue, sjf_pick_next, nonpreemptive_tick);
DEFINE_CLASS(priority_sched_class, "Priority_scheduler", priority_enqueue, priority_pick_next, priority_proc_tick);
DEFINE_CLASS(hrrn_sched_class, "HRRN_scheduler", challenge_enqueue, hrrn_pick_next, nonpreemptive_tick);
