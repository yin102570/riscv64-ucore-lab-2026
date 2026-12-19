#ifndef __KERN_PROCESS_PROC_H__
#define __KERN_PROCESS_PROC_H__

#include <defs.h>
#include <list.h>
#include <trap.h>
#include <memlayout.h>
#include <skew_heap.h>

// process's state in his life cycle
enum proc_state
{
    PROC_UNINIT = 0, // uninitialized
    PROC_SLEEPING,   // sleeping
    PROC_RUNNABLE,   // runnable(maybe running)
    PROC_ZOMBIE,     // almost dead, and wait parent proc to reclaim his resource
};

struct context
{
    uintptr_t ra;
    uintptr_t sp;
    uintptr_t s0;
    uintptr_t s1;
    uintptr_t s2;
    uintptr_t s3;
    uintptr_t s4;
    uintptr_t s5;
    uintptr_t s6;
    uintptr_t s7;
    uintptr_t s8;
    uintptr_t s9;
    uintptr_t s10;
    uintptr_t s11;
};

#define PROC_NAME_LEN 15
#define MAX_PROCESS 4096
#define MAX_PID (MAX_PROCESS * 2)

extern list_entry_t proc_list;

struct proc_struct
{
    enum proc_state state;        // Process state
    int pid;                      // Process ID
    int runs;                     // the running times of Proces
    uintptr_t kstack;             // Process kernel stack
    volatile bool need_resched;   // bool value: need to be rescheduled to release CPU?
    struct proc_struct *parent;   // the parent process
    struct mm_struct *mm;         // Process's memory management field
    struct context context;       // Switch here to run process
    struct trapframe *tf;         // Trap frame for current interrupt
    uintptr_t pgdir;              // the base addr of Page Directroy Table(PDT)
    uint32_t flags;               // Process flag
    char name[PROC_NAME_LEN + 1]; // Process name
    list_entry_t list_link;       // Process link list
    list_entry_t hash_link;       // Process hash list
    int exit_code;                          // exit code passed to the parent
    uint32_t wait_state;                    // what the process is waiting for
    struct proc_struct *cptr, *yptr, *optr; // children and sibling links

    // LAB6 scheduling state.  A proc is in exactly one run queue while
    // rq != NULL; run_link is the list node used by RR and lab6_run_pool is
    // the skew-heap node used by Stride.
    struct run_queue *rq;                   // run queue containing this proc
    list_entry_t run_link;                  // entry linked in run queue
    int time_slice;                         // remaining time slice
    skew_heap_entry_t lab6_run_pool;        // entry in the Stride run pool
    uint32_t lab6_stride;                   // Stride value
    uint32_t lab6_priority;                 // Stride priority (>= 1)
    uint32_t lab6_sched_hint;
    uint32_t sched_enqueue_tick;
    uint32_t sched_arrival_tick;
    uint32_t sched_first_dispatch_tick;
    uint32_t sched_wait_ticks;
    uint32_t sched_run_ticks;
    uint64_t lab6_vruntime;
    uint64_t sched_comparisons_at_arrival;
    bool sched_has_arrived;
    bool sched_has_dispatched;
    bool sched_metrics_enabled;
};

#define PF_EXITING 0x00000001 // the process should exit as soon as possible

#define WT_INTERRUPTED 0x80000000 // the wait can be interrupted by a kill
#define WT_CHILD (0x00000001 | WT_INTERRUPTED)

#define le2proc(le, member) \
    to_struct((le), struct proc_struct, member)

extern struct proc_struct *idleproc, *initproc, *current;

void proc_init(void);
void proc_run(struct proc_struct *proc);
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags);

char *set_proc_name(struct proc_struct *proc, const char *name);
char *get_proc_name(struct proc_struct *proc);
void cpu_idle(void) __attribute__((noreturn));

// LAB6: larger priority means a larger CPU share in Stride scheduling.
void lab6_set_priority(uint32_t priority);
void lab6_set_sched_hint(uint32_t hint);
uint32_t lab6_get_runtime_ticks(void);

struct proc_struct *find_proc(int pid);
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf);
int do_exit(int error_code);
int do_yield(void);
int do_execve(const char *name, size_t len, unsigned char *binary, size_t size);
int do_wait(int pid, int *code_store);
int do_kill(int pid);

#endif /* !__KERN_PROCESS_PROC_H__ */
