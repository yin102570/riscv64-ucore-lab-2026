#include <assert.h>
#include <default_sched.h>
#include <defs.h>
#include <list.h>
#include <proc.h>
#include <skew_heap.h>

/* 定义 Stride 调度步长常数，取 32 位有符号整数最大值以保证溢出比较正确。 */
#define BIG_STRIDE 0x7FFFFFFF

// lab6 function3 2410749
/* 比较两个进程节点的 stride 大小，利用 32 位有符号差值处理无符号回绕。 */
static int
proc_stride_comp_f(void *a, void *b)
{
    sched_count_comparison();
    struct proc_struct *p = le2proc(a, lab6_run_pool);
    struct proc_struct *q = le2proc(b, lab6_run_pool);
    int32_t c = p->lab6_stride - q->lab6_stride;
    if (c > 0) {
        return 1;
    } else if (c == 0) {
        return 0;
    } else {
        return -1;
    }
}

// lab6 function3 2410749
/* 初始化运行队列的链表、斜堆根节点、进程计数与默认时间片上限。 */
static void
stride_init(struct run_queue *rq)
{
    list_init(&(rq->run_list));
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
    if (rq->max_time_slice <= 0) {
        rq->max_time_slice = MAX_TIME_SLICE;
    }
}

// lab6 function3 2410749
/* 将可运行进程插入斜堆运行池，规范化时间片与优先级并更新队列归属与计数。 */
static void
stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == NULL);
    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool, &(proc->lab6_run_pool), proc_stride_comp_f);
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice) {
        proc->time_slice = rq->max_time_slice;
    }
    if (proc->lab6_priority == 0) {
        proc->lab6_priority = 1;
    }
    proc->rq = rq;
    rq->proc_num++;
}

// lab6 function3 2410749
/* 从斜堆运行池移除指定进程，清空所属队列指针并递减计数。 */
static void
stride_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq);
    assert(rq->proc_num > 0);
    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool, &(proc->lab6_run_pool), proc_stride_comp_f);
    proc->rq = NULL;
    rq->proc_num--;
}

// lab6 function3 2410749
/* 选取当前 stride 最小的进程，并按优先级累加对应步长。 */
static struct proc_struct *
stride_pick_next(struct run_queue *rq)
{
    if (rq->lab6_run_pool == NULL) {
        return NULL;
    }
    struct proc_struct *p = le2proc(rq->lab6_run_pool, lab6_run_pool);
    uint32_t priority = (p->lab6_priority == 0) ? 1 : p->lab6_priority;
    p->lab6_stride += BIG_STRIDE / priority;
    return p;
}

// lab6 function3 2410749
/* 递减当前进程剩余时间片，耗尽时置位 need_resched 触发调度。 */
static void
stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    (void)rq;
    if (proc->time_slice > 0) {
        proc->time_slice--;
    }
    if (proc->time_slice == 0) {
        proc->need_resched = 1;
    }
}

struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
};
