# 模块一：调度器框架准备

负责人：2410665 殷佳仪

## Spec

在 Lab5 进程机制的基础上补齐 Lab6 调度状态。只修改 `alloc_proc()` 和 `interrupt_handler()` 的 Lab6 标记区域，并在 `init.c` 保留一次 `sched_init()` 调用。

`alloc_proc()` 的后置条件是：`rq == NULL`，`run_link` 和 `lab6_run_pool` 已初始化，`time_slice == 0`，`lab6_stride == 0`，`lab6_priority == 1`。不能提前把进程放入运行队列，也不能覆盖 Lab5 已有的地址空间、内核栈、父子链和陷阱帧初始化。

定时器分支必须按“设置下一次事件、递增 `ticks`、必要时打印时钟、调用 `sched_class_proc_tick(current)`”的顺序工作。中断处理函数不能选择 RR 或 Stride，也不能把某个调度算法写死在陷阱层。

## 最终提示词

```text
在当前 RISC-V ucore Lab6 工程中完成调度框架准备，只修改以下 Lab6 标记区域：
1. kern/process/proc.c 的 alloc_proc；
2. kern/trap/trap.c 的 interrupt_handler 中 IRQ_S_TIMER 分支；
3. 如框架尚未接入，在 kern/init/init.c 调用 sched_init 一次。

先阅读 proc.h、sched.h、sched.c、trap.c、clock.c 和 Lab5 的进程初始化，
不要凭经验重写已有代码。

alloc_proc 必须保留 Lab5 对所有字段的初始化，并初始化 rq、run_link、
time_slice、lab6_run_pool、lab6_stride、lab6_priority。rq 必须为 NULL，
链表节点和斜堆节点必须用已有初始化函数，不能在 alloc_proc 中入队。

IRQ_S_TIMER 必须保留原有 clock_set_next_event、ticks 更新和 print_ticks
逻辑，并在 current 非空时调用 sched_class_proc_tick(current)。中断层只
传递 tick，不直接操作运行队列，不选择具体调度算法。

保留课程中的 lab6 注释标记，用 2410665 替换 YOUR CODE。只修改指定区域，
不要重写 Lab5 的进程、陷阱和内存管理逻辑。完成后检查头文件声明、调用时机、
空 current 情况，并给出 make 编译结果。
```

## 结果与问题

字段初始化和时钟节拍接入后，RR、Stride 以及 Challenge 调度类都可以复用同一个时钟入口。我们人工检查了空闲进程分支，确保 idleproc 不被当成普通进程交给策略层。定时器逻辑没有再加入算法判断，调度策略因此保持在 `sched_class` 层。

## 实际调试记录

早期评分脚本在 WSL 中出现过 shell 文件格式和 QEMU 启动参数问题，表现为脚本找不到命令或内核没有进入预期入口。我们统一用 Unix 换行保存脚本，并把 QEMU 启动方式固定为 `-machine virt -bios default -kernel bin/ucore.img`。之后 `make grade` 可以稳定进入内核并完成检查。
