# Challenge 2：简化 CFS

负责人：2412090 兰雨杉

## Spec

在统一调度框架下实现简化 CFS，新增 `cfs_sched_class`。使用斜堆维护最小 `vruntime`，用 `lab6_vruntime` 代替 Linux CFS 的完整红黑树 vruntime。任务权重取 `lab6_priority`，每个 tick 增加 `1024 / weight`，每次 tick 触发重新选择。新进程的 vruntime 不能低于运行队列的 `min_vruntime`，防止重新加入时获得不合理的历史优势。

实现只覆盖单核、固定权重、无睡眠补偿的教学版 CFS；不把它描述成 Linux CFS 的完整复刻。

## 最终提示词

```text
在当前 ucore Lab6 框架中新增 Challenge 2 的简化 CFS 调度类，文件为
kern/schedule/challenge_sched.c，导出 cfs_sched_class，并在 default_sched.h
声明它。不要修改 RR、Stride 的数据结构和函数，不要修改 schedule() 的通用
流程。

使用 proc->lab6_run_pool 和 run_queue->lab6_run_pool 组成斜堆，以
proc->lab6_vruntime 为键选择最小节点。比较函数使用有符号差值处理无符号
回绕；入队时将小于 rq->min_vruntime 的 vruntime 拉回 min_vruntime；出队
维护 proc->rq 和 proc_num。每个 tick 按 1024 / max(priority,1) 增加
vruntime，并置 need_resched，让下一次调度重新选择最小 vruntime。

保持与 struct sched_class 五个接口完全一致，空堆返回 NULL，重复入队和
错误出队使用断言。明确这是单核教学实现，不添加多核锁、睡眠唤醒补偿或
Linux 的完整红黑树细节。提供 SCHED_CLASS=6 的切换，并用 schedbench 与
Stride 使用同一负载比较响应、等待、周转和运行时间。
```

## 结果与边界

CFS 的日志显示三个任务都能完成，且高权重任务的首次响应更早。它与 Stride 都使用“低虚拟运行量优先”的思想，但 CFS 以连续的 vruntime 近似公平服务，Stride 以离散步长和优先级比例推进；本实现只验证了教学场景，不将结果外推到多核 Linux 调度器。
