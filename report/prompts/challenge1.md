# Challenge 1：FIFO、SJF、Priority、HRRN

负责人：2412090 兰雨杉

## Spec

在统一 `sched_class` 接口下增加四种策略，不修改 RR、Stride 和通用 `schedule()`。使用同一个链表运行队列，区别只放在 `pick_next()` 和 tick 行为中。

- FIFO：取队首，保持到达顺序，运行期间不因时钟主动抢占。
- SJF：用用户设置的估计服务 tick 作为 burst，扫描队列选择最短任务，同长度保持到达顺序。
- Priority：选择 `lab6_priority` 最大者，同优先级保持队列顺序，并在每个 tick 后触发重新选择。
- HRRN：计算 `(等待时间 + 服务时间) / 服务时间`，用交叉相乘避免浮点数；相等时保持到达顺序。

测试程序需要以长、短、中三种服务时间创建三个子进程，记录首次运行、等待、运行和周转 tick，并记录调度比较次数。用户态只使用 Lab6 新增的 hint/runtime 接口，不能直接读内核结构。

## 最终提示词

```text
在当前 ucore Lab6 调度框架中新增 Challenge 1 的四个调度类：FIFO、SJF、
Priority Scheduling、HRRN。新建 kern/schedule/challenge_sched.c，并在
default_sched.h 声明 fifo_sched_class、sjf_sched_class、priority_sched_class、
hrrn_sched_class。不要修改 RR、Stride 的实现，不要把算法逻辑写入 schedule()。

所有类使用同一组链表接口：init 初始化 run_list，enqueue 加入队尾并维护
rq/proc_num，dequeue 删除节点并清空 rq。FIFO 的 pick_next 取队首且 tick
不主动抢占；SJF 按 proc->lab6_sched_hint 的估计服务时间选择最小值；Priority
按 lab6_priority 选择最大值，同级按到达顺序；HRRN 使用
(wait + service) / service，使用整数交叉相乘比较，避免浮点数。

为 sched_class 增加 FIFO=2、SJF=3、Priority=4、HRRN=5 的唯一选择分支，
保留 SCHED_CLASS=1 的 Stride 正式默认值和 SCHED_CLASS=0 的 RR 对照值。为测试增加 schedbench.c：创建服务时间
18、6、12 tick 的任务，打印完成顺序和结果。增加用户接口设置 hint 与读取
当前运行 tick；内核统计 response、wait、run、turnaround 和调度比较次数。

所有新文件属于 Challenge，可自行创建；原有 Lab6 标记区域保留不动。每个
策略必须能单独 make，QEMU 必须出现调度器名字、三个任务的 SCHED_METRIC、
schedbench pass、all user-mode processes have quit 和 init check memory pass。
```

## 结果

固定负载实际观察到：FIFO 的完成顺序为 18、6、12；SJF 的完成顺序为 6、12、18；Priority 先运行权重 4、再权重 2、最后权重 1；HRRN 初始响应比相同时保持 FIFO，长任务先完成。日志中的 `response/wait/run/turnaround` 与这些顺序一致。
