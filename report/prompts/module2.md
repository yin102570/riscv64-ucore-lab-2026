# 模块二：Round Robin 调度

负责人：2410665 殷佳仪

## Spec

实现 `default_sched.c` 中的 `RR_init`、`RR_enqueue`、`RR_dequeue`、`RR_pick_next` 和 `RR_proc_tick`，并导出 `default_sched_class`。

RR 使用 `run_list` 维护就绪进程。入队只能加入队尾，选择只能取队首；`pick_next()` 不负责出队。出队后 `proc->rq` 必须为 NULL，`proc_num` 减一。新进程或用完时间片的进程获得完整时间片；主动 `yield` 时保留尚未用完的时间片。时间片减到零时置 `need_resched`。

## 最终提示词

```text
请在当前 ucore Lab6 工程的 kern/schedule/default_sched.c 中完成标记为
lab6 function2 YOUR CODE 的 Round Robin 调度模块，只实现 RR_init、
RR_enqueue、RR_dequeue、RR_pick_next、RR_proc_tick，并定义
default_sched_class。

依赖：sched.h 的 sched_class/run_queue、proc.h 的 proc_struct、libs/list.h
的 list_init/list_add_before/list_del_init/list_next/list_empty/le2proc。

要求：
1. RR_init 初始化 run_list、lab6_run_pool 和 proc_num；
2. RR_enqueue 断言 proc->rq == NULL，把 proc 加到 run_list 尾部，设置
   proc->rq，并增加 proc_num；time_slice <= 0 或超过 max_time_slice 时
   重置为 max_time_slice；
3. RR_dequeue 断言队列归属正确，删除并重新初始化 run_link，清空 rq，
   减少 proc_num；
4. RR_pick_next 返回队首进程，空队列返回 NULL，不在此函数出队；
5. RR_proc_tick 每个时钟减少一次 time_slice，耗尽后置 need_resched；
6. idleproc 不进入普通队列；不要在 default_sched.c 中实现 schedule 或
   switch_to；
7. 保留 lab6 function2 注释并将 YOUR CODE 换成 2410665。

先说明每个接口的前置条件和不变量，再生成最小改动代码，最后运行 make
grade 和 priority、yield、spin、forktree 回归。
```

## 结果与问题

RR 的核心不在“按顺序遍历进程表”，而在于每次重新获得 CPU 后都从队尾排队。我们重点检查了 `schedule()` 中“当前进程重新入队、选中进程出队”的配对关系。若在 `pick_next()` 中提前删除节点，框架的 `dequeue()` 会再次删除同一个节点，`proc_num` 和链表都会失真。

时间片重置也有边界：只有新进程或时间片已经耗尽时重置；主动让出 CPU 的进程保留剩余时间片。这样 `yield` 不会意外获得额外预算，RR 的行为才与时间片定义一致。
