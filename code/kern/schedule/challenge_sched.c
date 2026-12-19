#include <assert.h>
#include <default_sched.h>
#include <defs.h>
#include <list.h>
#include <proc.h>
#include <sched.h>
#include <skew_heap.h>

#define CFS_BASE_WEIGHT 1024U
#define CFS_BASE_SLICE 1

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

static struct proc_struct *
scan_pick(struct run_queue *rq, int policy)
{
    list_entry_t *entry;
    struct proc_struct *best = NULL;
    for (entry = list_next(&rq->run_list); entry != &rq->run_list;
         entry = list_next(entry)) {
        struct proc_struct *candidate = le2proc(entry, run_link);
        rq->comparisons++;
        if (best == NULL) {
            best = candidate;
            continue;
        }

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
    if (!list_empty(&rq->run_list)) {
        rq->comparisons++;
    }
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

static void
preemptive_tick(struct run_queue *rq, struct proc_struct *proc)
{
    (void)rq;
    (void)proc;
    proc->need_resched = 1;
}

#define DEFINE_CLASS(symbol, label, picker, ticker) \
struct sched_class symbol = { \
    .name = label, .init = challenge_init, .enqueue = challenge_enqueue, \
    .dequeue = challenge_dequeue, .pick_next = picker, .proc_tick = ticker, \
}

DEFINE_CLASS(fifo_sched_class, "FIFO_scheduler", fifo_pick_next, nonpreemptive_tick);
DEFINE_CLASS(sjf_sched_class, "SJF_scheduler", sjf_pick_next, nonpreemptive_tick);
DEFINE_CLASS(priority_sched_class, "Priority_scheduler", priority_pick_next, preemptive_tick);
DEFINE_CLASS(hrrn_sched_class, "HRRN_scheduler", hrrn_pick_next, nonpreemptive_tick);

static int
cfs_comp_f(void *a, void *b)
{
    sched_count_comparison();
    struct proc_struct *left = le2proc(a, lab6_run_pool);
    struct proc_struct *right = le2proc(b, lab6_run_pool);
    int64_t difference = (int64_t)(left->lab6_vruntime - right->lab6_vruntime);
    return difference < 0 ? -1 : difference > 0 ? 1 : 0;
}

static void
cfs_init(struct run_queue *rq)
{
    challenge_init(rq);
    rq->min_vruntime = 0;
}

static void
cfs_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == NULL);
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice) {
        proc->time_slice = CFS_BASE_SLICE;
    }
    if (proc->lab6_vruntime < rq->min_vruntime) {
        proc->lab6_vruntime = rq->min_vruntime;
    }
    proc->rq = rq;
    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool,
                                        &proc->lab6_run_pool, cfs_comp_f);
    rq->proc_num++;
}

static void
cfs_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq);
    assert(rq->proc_num > 0);
    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool,
                                        &proc->lab6_run_pool, cfs_comp_f);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *
cfs_pick_next(struct run_queue *rq)
{
    if (rq->lab6_run_pool == NULL) {
        return NULL;
    }
    return le2proc(rq->lab6_run_pool, lab6_run_pool);
}

static void
cfs_tick(struct run_queue *rq, struct proc_struct *proc)
{
    uint32_t weight = proc->lab6_priority;
    if (weight == 0) {
        weight = 1;
    }
    proc->lab6_vruntime += CFS_BASE_WEIGHT / weight;
    uint64_t minimum = proc->lab6_vruntime;
    if (rq->lab6_run_pool != NULL) {
        struct proc_struct *queued = le2proc(rq->lab6_run_pool, lab6_run_pool);
        if (queued->lab6_vruntime < minimum) {
            minimum = queued->lab6_vruntime;
        }
    }
    if (minimum > rq->min_vruntime) {
        rq->min_vruntime = minimum;
    }
    proc->need_resched = 1;
}

struct sched_class cfs_sched_class = {
    .name = "CFS_scheduler",
    .init = cfs_init,
    .enqueue = cfs_enqueue,
    .dequeue = cfs_dequeue,
    .pick_next = cfs_pick_next,
    .proc_tick = cfs_tick,
};
