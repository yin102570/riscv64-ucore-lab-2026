# 操作系统实验报告 · Lab 6 进程调度

## 实验基本信息

| 项目 | 内容 |
|---|---|
| 实验名称 | Lab 6 进程调度 |
| 交付代码 | `lab6/code` |
| 运行环境 | WSL2 Ubuntu 22.04、`riscv64-unknown-elf-gcc`、`qemu-system-riscv64`、OpenSBI |
| 小组成员 | 2410665 殷佳仪、2410749 宋秋实、2412090 兰雨杉 |

## 一、整体逻辑

Lab5 的 `schedule()` 直接扫描进程链表，调度规则和进程机制耦合在一起。Lab6 的核心改动是把调度机制和调度策略分开：`sched.c` 负责运行队列、进程状态转换和上下文切换，`struct sched_class` 只规定初始化、入队、出队、选择和时钟节拍五个接口。这样新增算法时只提供新的接口表，通用调度流程不需要重写。

我们按依赖关系完成本章。第一步在 PCB 中补齐运行队列、时间片、Stride 节点和优先级字段，并把时钟中断交给 `sched_class_proc_tick()`。第二步实现 RR，先验证链表操作、时间片消耗和 `need_resched` 能形成闭环。第三步实现 Stride，使用斜堆直接取得 stride 最小的进程。第四步在相同框架下加入 FIFO、SJF、Priority、HRRN 和简化 CFS，并用同一个用户负载记录调度指标。

整个运行链路是：

```text
时钟中断
  -> clock_set_next_event / ticks++
  -> sched_class_proc_tick(current)
  -> 策略消耗时间片并设置 need_resched
  -> schedule()
  -> 当前进程重新入队
  -> 当前策略 pick_next()
  -> dequeue(next)
  -> proc_run(next) / switch_to()
```

`need_resched` 只表示需要重新选择进程，不负责选择，也不直接切换上下文。主动 `yield`、等待子进程和时钟抢占最终都进入同一条 `schedule()` 路径，这正是框架化之后最清楚的地方。

## 二、模块实现

### 1. 调度器框架准备

模块一涉及 `alloc_proc()` 和 `interrupt_handler()`。

`alloc_proc()` 将 `rq` 置空，初始化 `run_link` 和 `lab6_run_pool`，并把 `time_slice`、`lab6_stride`、`lab6_priority` 设置为确定值。进程此时还没有完成父子关系、内核栈和地址空间初始化，因此这里只能准备调度字段，不能提前入队。

定时器分支保留原有的事件续订、`ticks` 更新和整秒打印逻辑，只在 `current` 有效时调用 `sched_class_proc_tick(current)`。中断层不判断当前策略是 RR 还是 Stride，策略选择仍由 `sched_init()` 完成。这样时钟中断只负责提供节拍，不会把某种调度算法写死在陷阱处理里。

`sched_init()` 初始化全局 `run_queue`，在唯一选择点绑定调度类。正式构建默认使用 `SCHED_CLASS=1` 的 Stride，`SCHED_CLASS=0` 保留 RR 对照；Challenge 使用 `SCHED_CLASS=2..6` 切换。评分脚本与正式默认策略保持一致，避免代码实际运行的策略和验收条件不一致。

模块一的 spec 和完整 prompt 记录在 [`prompts/module1.md`](./prompts/module1.md)。

### 2. Round Robin

RR 的五个接口位于 `kern/schedule/default_sched.c`：

| 函数 | 实现 |
|---|---|
| `RR_init` | 初始化 `run_list`、斜堆根指针和进程计数 |
| `RR_enqueue` | 断言进程没有入队，加入链表尾部，设置 `rq`，必要时补满时间片 |
| `RR_dequeue` | 删除并重新初始化 `run_link`，清空 `rq`，减少 `proc_num` |
| `RR_pick_next` | 返回队首但不出队，空队列返回 `NULL` |
| `RR_proc_tick` | 每个 tick 减少时间片，耗尽时置 `need_resched` |

Lab5 的扫描式调度只依赖 `proc_list` 的相对位置，Lab6 的 RR 使用专门的 `run_list`。当前进程在 `schedule()` 中重新入队，选中的进程由框架统一出队。若 `pick_next()` 自己删除节点，框架后续的 `dequeue()` 会再次删除同一节点，`proc_num` 和链表就会失真。

我们保留主动 `yield` 时的剩余时间片，只有新进程或时间片耗尽时才重置。这样让出 CPU 不会凭空获得新的时间预算。RR 的完整 prompt 记录在 [`prompts/module2.md`](./prompts/module2.md)。

### 3. Stride Scheduling

Stride 使用 `lab6_run_pool` 斜堆维护就绪进程，堆顶是 stride 最小的进程。`proc_stride_comp_f()` 用两个 `uint32_t` stride 的差值转换为 `int32_t`，处理计数回绕；`stride_enqueue()`、`stride_dequeue()` 保持斜堆、`proc->rq` 和 `proc_num` 同步；`stride_pick_next()` 取堆顶并增加：

```text
stride += BIG_STRIDE / priority
```

我们取 `BIG_STRIDE = 0x7fffffff`。比较函数使用有符号差值，因此两个有效 stride 的数学差值必须落在有符号 32 位范围内。取 `2^31-1` 既保留整数分辨率，也给无符号回绕比较留下边界。初始化和设置接口保证优先级至少为 1，`stride_pick_next()` 仍保留零值防御，避免除零。

若进程 `i` 的优先级为 `w_i`，每次得到服务后 stride 增加 `BIG_STRIDE / w_i`。调度器总是选择当前 stride 最小者，所以各进程 stride 的差值保持有界。经过总共 `T` 个时间片后，进程 `i` 的 stride 近似为：

```text
s_i(0) + k_i * BIG_STRIDE / w_i
```

其中 `k_i` 是它得到的时间片数。由于不同进程的 stride 差值不会随时间无限扩大，`k_i / w_i` 的差异相对于总服务量会逐渐变小，因此长期服务量趋近于优先级比例。短时间运行会受初始 stride、进程创建顺序和启动开销影响，不能把一次短跑结果当成精确极限。

完整 spec、prompt、溢出分析和比例证明见 [`prompts/module3.md`](./prompts/module3.md)。

### 4. Challenge 1：FIFO、SJF、Priority、HRRN

我们在 `kern/schedule/challenge_sched.c` 增加四张策略接口表，共享链表入队、出队和状态维护代码，只更换选择规则：

| 策略 | 选择规则 | 抢占行为 | 适用场景与问题 |
|---|---|---|---|
| FIFO | 取队首 | 不主动抢占 | 实现简单，但长任务会阻塞短任务 |
| SJF | 估计服务 tick 最小 | 不主动抢占 | 平均周转时间较小，但长任务可能饥饿 |
| Priority | `lab6_priority` 最大 | 每 tick 可重新选择 | 能体现服务等级，但低优先级任务可能长期等待 |
| HRRN | `(等待时间 + 服务时间) / 服务时间` 最大 | 不主动抢占 | 用等待时间修正短任务优势，减少饥饿 |

SJF 的服务时间来自用户态 `lab6_setschedhint()`，Priority 使用 `lab6_setpriority()`。HRRN 用整数交叉相乘比较响应比，避免浮点误差。四种策略分别对应 `SCHED_CLASS=2..5`，不修改 RR、Stride 和通用 `schedule()`。

测试程序 [`code/user/schedbench.c`](../code/user/schedbench.c) 以 18、6、12 tick 的长、短、中三种服务时间创建三个子进程，记录首次运行、等待、运行和周转 tick，同时由内核统计调度选择的比较次数。完整 prompt 见 [`prompts/challenge1.md`](./prompts/challenge1.md)。

### 5. Challenge 2：简化 CFS

简化 CFS 复用斜堆，但键从 stride 换成 `lab6_vruntime`。每个 tick 按 `1024 / priority` 增加虚拟运行时间，选择 vruntime 最小的进程；新入队进程的 vruntime 不低于 `min_vruntime`，避免刚重新加入的任务获得不合理的历史优势。

这个实现只覆盖单核、固定权重和教学用的最小机制，没有加入 Linux CFS 的完整红黑树、睡眠补偿、多核负载均衡和组调度。它与 Stride 都选择“进度最小”的任务，但 Stride 通过离散步长表达服务比例，CFS 通过加权 vruntime 表达公平进度。完整 prompt 见 [`prompts/challenge2.md`](./prompts/challenge2.md)。

## 三、Spec、Prompt 与调试

我们给每个模块先写 spec，再写 prompt。spec 固定输入、后置状态、不变量和修改边界；prompt 再要求 AI 阅读已有接口、只改指定区域并给出可运行结果。这样的顺序比直接说“实现调度器”更容易发现遗漏，因为链表归属、时间片重置和斜堆节点都能提前写成可检查的条件。

本次实际遇到的问题有四类：

1. 评分脚本曾出现文件换行和 QEMU 启动方式不一致，表现为脚本执行了但内核没有按预期进入。我们统一脚本格式，并固定使用 `-machine virt -bios default -kernel bin/ucore.img`，最终以串口日志判断内核结果。
2. Stride 接入时必须保留 RR 的标准评分路径。我们把 Stride 设为正式默认值，把 RR 和 Challenge 设为显式编译选项，避免把课程评分用例和扩展策略混在同一配置中。
3. 扩展统计需要贯通用户库、系统调用分发表、PCB 和调度框架。中间版本出现过重复声明和重复字段风险，后来逐个搜索声明、调用和实现，确保一个 syscall 号只有一条分发表项，PCB 字段只初始化一次。
4. CFS 不能直接复制 Stride 的更新公式。Stride 在选择后推进 stride，CFS 在每个 tick 按权重推进 vruntime，并在重新入队时维护 `min_vruntime`。我们把两者的键值更新放在各自策略中，再用同一个 `schedbench` 对照。

五组完整 prompt 分别保存在：

- [`prompts/module1.md`](./prompts/module1.md)
- [`prompts/module2.md`](./prompts/module2.md)
- [`prompts/module3.md`](./prompts/module3.md)
- [`prompts/challenge1.md`](./prompts/challenge1.md)
- [`prompts/challenge2.md`](./prompts/challenge2.md)

## 四、测试与验证

### 1. 标准评分

默认 Stride 的复现命令是：

```bash
make clean
make -j8
make grade
```

最终日志 [`final-grade.log`](./logs/runtime/final-grade.log) 输出：

```text
priority:                (4.4s)
  -check result:                             OK
  -check output:                             OK
Total Score: 50/50
```

### 2. Stride 与前序实验回归

正式默认配置就是 Stride。`priority` 日志显示优先级越高的进程累计工作量越大，`sched result` 呈单调增加；`matrix`、`yield`、`spin`、`forktree` 和 `cowtest` 日志均出现 `pass`、`all user-mode processes have quit.` 和 `init check memory pass.`。RR 对照使用 `DEFS+=-DSCHED_CLASS=0`，相关日志文件名以 `rr-` 开头。

### 3. Challenge 固定负载

`schedbench` 的实际输出摘要如下：

| 策略 | 子进程完成顺序 | 代表性响应 tick | 代表性周转 tick | 结果 |
|---|---|---|---|---|
| RR | 18、6、12 的完成时间交错 | 0、5、10 | 36、21、33 | `schedbench pass` |
| Stride | 高权重任务先得到较多服务 | 10、5、0 | 37、24、23 | `schedbench pass` |
| FIFO | 18、6、12 | 0、18、24 | 18、24、36 | `schedbench pass` |
| SJF | 6、12、18 | 0、6、18 | 6、18、36 | `schedbench pass` |
| Priority | 权重 4、2、1 | 0、12、18 | 12、18、36 | `schedbench pass` |
| HRRN | 18、6、12 | 0、18、24 | 18、24、36 | `schedbench pass` |
| CFS | 高权重任务先得到服务 | 0、1、2 | 21、22、36 | `schedbench pass` |

这里的顺序指完成顺序，不是 PID 顺序。FIFO、SJF 和 HRRN 的 tick 函数不主动抢占，任务会运行到主动退出；Priority 和 CFS 每个 tick 都允许重新选择。完整串口输出见 [`logs/runtime`](./logs/runtime/)。

## 五、知识点与 OS 原理联系

| 实验知识点 | OS 原理对应 | 实验中的具体关系与差异 |
|---|---|---|
| `sched_class` 五接口 | 调度机制与策略分离 | 理论中的抽象原则在实验中由 C 函数指针落成可切换接口 |
| RR 时间片 | 抢占式调度、时间片轮转 | 时钟中断只设置 `need_resched`，真正切换延后到统一调度点 |
| `run_list` 和 `proc_num` | 就绪队列 | 理论只描述可运行进程集合，实验还必须维护节点归属和计数不变量 |
| Stride | 比例份额调度 | 优先级决定步长，不直接决定当前一次选择；长期服务量才趋近比例 |
| 斜堆 | 优先队列 | 理论强调最小键值选择，实验用斜堆实现插入和删除，并把细节封装在策略层 |
| CFS vruntime | 公平调度、加权服务 | 实验版只保留最小 vruntime 和权重，没有 Linux 的完整调度实体体系 |
| `need_resched` | 抢占点 | 它是延迟调度请求，不是立即上下文切换 |
| response、wait、turnaround | 作业调度指标 | 理论给出定义，实验用每个进程的真实 tick 日志验证定义 |
| `switch_to` | 上下文切换 | 策略只选进程，寄存器、内核栈和页表切换仍由进程机制完成 |

我们对本实验最深的认识是：调度器正确不只意味着“选中了看起来合理的进程”。进程是否重复入队、出队后 `rq` 是否清空、时间片是否被错误补满、Stride 回绕后比较是否仍成立，这些不变量决定了调度器能不能持续运行。

## 六、OS 原理中本实验没有覆盖的内容

1. 多核调度和负载均衡：没有每核运行队列、任务迁移、缓存亲和性和跨核同步。
2. Linux CFS 的完整实现：没有红黑树调度实体、睡眠任务补偿、带宽控制和 cgroup。
3. 实时调度：没有 EDF、Rate Monotonic、截止时间违约处理和准入控制。
4. I/O 阻塞的完整影响：测试主要是 CPU 密集任务，没有磁盘请求队列和 I/O 优先级。
5. 公平性和安全隔离：没有用户组权重、配额、能耗感知和恶意任务防饥饿机制。
6. 跨资源联合调度：没有观察调度器与虚拟内存、文件系统和网络 I/O 之间的反馈关系。

## 七、反思

我们一开始容易把“QEMU 有输出”当成“调度器正确”。实际检查后，RR、Stride、SJF 和 CFS 都能让程序结束，但输出背后的调度含义完全不同。只有同时记录策略名、每个任务的响应和周转 tick、进程退出状态以及内存检查，才能判断是算法行为还是偶然顺序。

另一个收获是边界条件比算法名称更容易出错：Stride 的优先级为零会导致除零；RR 在 `pick_next()` 提前删除会破坏框架；HRRN 使用浮点数会引入不必要的不确定性；CFS 直接沿用 Stride 的增量公式会失去权重含义。我们把这些边界先写进 spec，再让代码和日志逐项对应，调试过程因此更可控。

Challenge 的意义也不只是增加算法数量。FIFO 体现简单和可预测，SJF 降低平均周转但可能让长任务饥饿，Priority 能表达服务等级但需要处理低优先级等待，HRRN 用等待时间修正短期偏差，CFS 和 Stride 则把公平性转成可计算的虚拟进度。把这些策略放在同一框架和同一组 tick 数据中比较，我们才能看到理论指标如何真正改变进程行为。
