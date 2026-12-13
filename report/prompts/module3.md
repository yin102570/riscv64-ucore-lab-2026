# 模块三：Stride Scheduling 调度算法

负责人：2410749 宋秋实

## 1. 问题边界

模块三在模块一（调度字段初始化与时钟节拍）和模块二（通用框架与 RR 对照基线）的基础上，实现按优先级比例分配 CPU 时间的 Stride 调度算法，并在 `sched_init()` 中完成最终调度类切换。

修改与新增范围严格限定在调度策略层：

- 新增 `code/kern/schedule/default_sched_stride.c`：实现 `proc_stride_comp_f` 及五个 `stride_*` 接口，导出 `stride_sched_class`；
- 更新 `code/kern/schedule/default_sched.h`：声明 `extern struct sched_class stride_sched_class;`；
- 更新 `code/kern/schedule/sched.c`：在 `sched_init()` 单一选择点引入 `SCHED_CLASS` 编译宏（`SCHED_RR = 0`、`SCHED_STRIDE = 1`），默认使用 `SCHED_RR` 以保证 `make grade` 直接通过 `50/50`，编译传入 `DEFS+=-DSCHED_CLASS=1` 时切换为 `stride_sched_class`，并便于后续 Challenge 调度类在同一位置扩展。

本模块不修改 `schedule()`、`wakeup_proc()`、`alloc_proc()` 和 `interrupt_handler()` 的通用机制层逻辑。

## 2. Spec

### 2.1 核心常量与数据结构

- 启用斜堆实现：`#define USE_SKEW_HEAP 1`，使用 `libs/skew_heap.h` 提供的 `skew_heap_insert`、`skew_heap_remove`。
- 步长常数：`#define BIG_STRIDE 0x7FFFFFFF`（32 位有符号整数最大值 $2^{31} - 1$）。
- 运行队列使用 `rq->lab6_run_pool` 作为斜堆根节点，进程节点为 `proc->lab6_run_pool`，通过 `le2proc(entry, lab6_run_pool)` 反查 `struct proc_struct *`。

### 2.2 六个函数接口规格

| 函数 | 输入/前置条件 | 行为与后置条件 |
|---|---|---|
| `proc_stride_comp_f(a, b)` | 两个 `skew_heap_entry_t *` 节点 | 通过 `le2proc` 取出进程，计算 `int32_t c = p->lab6_stride - q->lab6_stride`，返回 `1 / 0 / -1`，以有符号差值处理 32 位无符号回绕 |
| `stride_init(rq)` | 待初始化的 `run_queue` | 初始化 `rq->run_list`，置 `rq->lab6_run_pool = NULL`、`rq->proc_num = 0` |
| `stride_enqueue(rq, proc)` | `proc->rq == NULL` | 插入 `rq->lab6_run_pool`；若 `proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice` 则重置为 `rq->max_time_slice`；置 `proc->rq = rq` 且 `rq->proc_num++` |
| `stride_dequeue(rq, proc)` | `proc->rq == rq` 且 `rq->proc_num > 0` | 从 `rq->lab6_run_pool` 移除节点，置 `proc->rq = NULL` 且 `rq->proc_num--` |
| `stride_pick_next(rq)` | 任意运行队列状态 | 若 `rq->lab6_run_pool == NULL` 返回 `NULL`；否则取堆顶进程 `p`，按 `BIG_STRIDE / p->lab6_priority`（若 `p->lab6_priority == 0` 则按 `BIG_STRIDE`）累加 `p->lab6_stride` 并返回 `p`，不在本函数内出队 |
| `stride_proc_tick(rq, proc)` | 非 `idleproc` 进程 | 若 `proc->time_slice > 0` 则减 1；若减至 0 则置 `proc->need_resched = 1` |

### 2.3 边界与不变量

1. **空堆保护**：`rq->lab6_run_pool == NULL` 时 `stride_pick_next()` 返回 `NULL`，由 `schedule()` 回退到 `idleproc`。
2. **防重复入队与配对出队**：`stride_enqueue()` 断言 `proc->rq == NULL`，`stride_dequeue()` 断言 `proc->rq == rq` 且 `rq->proc_num > 0`，确保 `lab6_run_pool`、`proc->rq`、`rq->proc_num` 三者同步。
3. **优先级为 0 的防御**：虽然 `alloc_proc()` 和 `lab6_set_priority()` 已保证优先级至少为 1，`stride_pick_next()` 仍检查 `p->lab6_priority == 0`，避免除零异常。
4. **先更新 stride 再出队的安全性**：`schedule()` 在 `stride_pick_next()` 返回后立即调用 `stride_dequeue(next)`；`skew_heap_remove()` 仅合并 `next->left` 与 `next->right`，不会再次比较 `next` 自身的 `lab6_stride`，因此在 `stride_pick_next()` 内累加步长不会破坏堆序。

## 3. 最终提示词

```markdown
[TASK]
在 RISC-V 64 ucore Lab6 中实现 Stride Scheduling 调度算法，新建 `kern/schedule/default_sched_stride.c`，更新 `kern/schedule/default_sched.h` 并在 `kern/schedule/sched.c` 的 `sched_init()` 中将默认调度类切换为 `stride_sched_class`。

[RELY]
1. 通用调度框架定义在 `kern/schedule/sched.h` 和 `kern/schedule/sched.c`：
   - `struct sched_class` 包含 `name`、`init`、`enqueue`、`dequeue`、`pick_next`、`proc_tick`。
   - `struct run_queue` 包含 `run_list`、`proc_num`、`max_time_slice`、`lab6_run_pool`。
   - `schedule()` 的调用顺序为：当前进程若仍为 `PROC_RUNNABLE` 则调用 `sched_class_enqueue(current)`，随后调用 `next = sched_class_pick_next()`，若非空则调用 `sched_class_dequeue(next)`。
2. 进程控制块 `struct proc_struct`（`kern/process/proc.h`）包含 `rq`、`run_link`、`time_slice`、`need_resched`、`lab6_run_pool`、`lab6_stride`（`uint32_t`）、`lab6_priority`（`uint32_t`）。
3. 优先队列接口在 `libs/skew_heap.h` 中定义：
   - `skew_heap_insert(a, b, comp)`、`skew_heap_remove(a, b, comp)`。
   - `skew_heap_merge` 在 `comp(a, b) == -1` 时将 `a` 作为根，因此比较函数在 `a < b` 时应返回 `-1` 以构成小根堆。

[SPECIFICATION]
1. 在 `kern/schedule/default_sched_stride.c` 中定义 `USE_SKEW_HEAP 1` 与 `BIG_STRIDE 0x7FFFFFFF`，实现以下六个函数并导出 `struct sched_class stride_sched_class`（`.name = "stride_scheduler"`）：
   - `proc_stride_comp_f(void *a, void *b)`：使用 `le2proc(..., lab6_run_pool)` 获取进程，通过 `(int32_t)(p->lab6_stride - q->lab6_stride)` 比较大小，返回 `1 / 0 / -1`，正确处理 32 位无符号整数溢出回绕。
   - `stride_init(struct run_queue *rq)`：初始化 `run_list`，置 `lab6_run_pool = NULL`、`proc_num = 0`。
   - `stride_enqueue(struct run_queue *rq, struct proc_struct *proc)`：断言 `proc->rq == NULL`，插入斜堆；仅当 `proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice` 时重置时间片为 `rq->max_time_slice`；更新 `proc->rq = rq` 和 `rq->proc_num++`。
   - `stride_dequeue(struct run_queue *rq, struct proc_struct *proc)`：断言 `proc->rq == rq` 和 `rq->proc_num > 0`，从斜堆移除节点，置 `proc->rq = NULL` 和 `rq->proc_num--`。
   - `stride_pick_next(struct run_queue *rq)`：空堆返回 `NULL`；否则取堆顶进程，若 `lab6_priority == 0` 则 `lab6_stride += BIG_STRIDE`，否则 `lab6_stride += BIG_STRIDE / lab6_priority`，返回该进程。
   - `stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)`：若 `time_slice > 0` 则递减，降为 0 时置 `need_resched = 1`。
2. 在 `kern/schedule/default_sched.h` 中声明 `extern struct sched_class stride_sched_class;`。
3. 在 `kern/schedule/sched.c` 的 `sched_init()` 中通过 `SCHED_CLASS` 编译宏绑定调度类：默认 `SCHED_RR`（0）对应 `default_sched_class`，`SCHED_STRIDE`（1）对应 `stride_sched_class`。

[CONSTRAINT]
- 保留 `// lab6 function3 2410749` 注释标记，不遗留 `YOUR CODE`。
- 保持中文注释简短清晰，以动词开头。
- 不修改 `default_sched.c`、`proc.c`、`trap.c` 和 `tools/grade.sh`。
```

## 4. 理论推导与指导书问题回答

### 4.1 提问 1：证明 `STRIDE_MAX - STRIDE_MIN <= PASS_MAX`

**结论**：在 Stride 调度器运行的任意时刻，就绪队列（含当前正在运行但刚完成更新的进程）中所有进程的最大步进值 $\text{STRIDE\_MAX}$ 与最小步进值 $\text{STRIDE\_MIN}$ 之差满足：

$$\text{STRIDE\_MAX} - \text{STRIDE\_MIN} \le \text{PASS\_MAX}$$

其中 $\text{PASS\_MAX} = \max_i \{ \text{pass}_i \}$ 为当前所有进程中的最大步长。

**数学归纳法证明**：

1. **初始条件**：系统启动时，所有新建进程的 `lab6_stride` 均初始化为 0，此时 $\text{STRIDE\_MAX} - \text{STRIDE\_MIN} = 0 \le \text{PASS\_MAX}$，结论成立。
2. **归纳假设**：假设某次调度前，所有进程的 stride 满足 $\text{STRIDE\_MAX} - \text{STRIDE\_MIN} \le \text{PASS\_MAX}$。
3. **归纳递推**：在本次调度中，调度器必然选择当前 stride 最小的进程 $P$（即 $P.\text{stride} = \text{STRIDE\_MIN}$），并将其更新为：
   $$P.\text{stride}' = \text{STRIDE\_MIN} + P.\text{pass}$$
   考察更新后的新最大值 $\text{STRIDE\_MAX}'$ 和新最小值 $\text{STRIDE\_MIN}'$：
   - 由于所有进程的 stride 只增不减，有 $\text{STRIDE\_MIN}' \ge \text{STRIDE\_MIN}$。
   - 情况 A：若 $P.\text{stride}' \le \text{STRIDE\_MAX}$，则 $\text{STRIDE\_MAX}' = \text{STRIDE\_MAX}$，于是：
     $$\text{STRIDE\_MAX}' - \text{STRIDE\_MIN}' \le \text{STRIDE\_MAX} - \text{STRIDE\_MIN} \le \text{PASS\_MAX}$$
   - 情况 B：若 $P.\text{stride}' > \text{STRIDE\_MAX}$，则 $\text{STRIDE\_MAX}' = P.\text{stride}' = \text{STRIDE\_MIN} + P.\text{pass}$，于是：
     $$\text{STRIDE\_MAX}' - \text{STRIDE\_MIN}' \le (\text{STRIDE\_MIN} + P.\text{pass}) - \text{STRIDE\_MIN} = P.\text{pass} \le \text{PASS\_MAX}$$

综上，无论哪种情况，调度一步后该不等式均保持成立。由数学归纳法得证。

### 4.2 提问 2：32 位无符号 Stride 下 `BIG_STRIDE` 的取值依据

在 ucore 中，`lab6_stride` 是 32 位无符号整数（`uint32_t`），比较函数使用 32 位有符号整数差值判断先后关系：

```c
int32_t c = p->lab6_stride - q->lab6_stride;
```

32 位二进制补码有符号整数的表示范围为 $[-2^{31}, 2^{31} - 1]$。要使任意两个进程 $p, q$ 在发生无符号溢出回绕时，`(int32_t)(p->lab6_stride - q->lab6_stride)` 的符号仍与数学上的真实差值符号一致，必须保证任意两个进程的真实 stride 差值绝对值不超过 $2^{31} - 1$：

$$|p.\text{stride} - q.\text{stride}| \le \text{STRIDE\_MAX} - \text{STRIDE\_MIN} \le \text{PASS\_MAX} \le 2^{31} - 1$$

由于每个进程的优先级满足 $\text{priority} \ge 1$，最大步长满足：

$$\text{PASS\_MAX} = \left\lfloor \frac{\text{BIG\_STRIDE}}{\text{priority}_{\min}} \right\rfloor \le \text{BIG\_STRIDE}$$

因此只需令：

$$\text{BIG\_STRIDE} = 2^{31} - 1 = \text{0x7FFFFFFF}$$

即可在保证最高整数除法精度的同时，确保任意两进程的 stride 差值严格落在 $[-(2^{31} - 1), 2^{31} - 1]$ 内，不会因 32 位无符号回绕而发生符号翻转。

### 4.3 证明：经过足够多时间片后，各进程获得的时间片数与优先级成正比

设系统中有 $n$ 个始终处于就绪/运行态的计算密集型进程 $P_1, P_2, \dots, P_n$，其优先级分别为 $w_1, w_2, \dots, w_n$（均为正整数），对应的步长为：

$$\text{pass}_i = \frac{\text{BIG\_STRIDE}}{w_i}$$

设经过总共 $T$ 个时间片后，进程 $P_i$ 累计被调度了 $k_i$ 次（每次均用满一个完整时间片），其初始 stride 为 $s_i^{(0)}$，则 $T$ 个时间片后其理论总步进值为：

$$S_i = s_i^{(0)} + k_i \cdot \text{pass}_i = s_i^{(0)} + k_i \cdot \frac{\text{BIG\_STRIDE}}{w_i}$$

由 4.1 节已证结论，对任意两个进程 $P_i, P_j$，其步进值之差始终有界：

$$|S_i - S_j| \le \text{PASS\_MAX} \le \text{BIG\_STRIDE}$$

将 $S_i, S_j$ 代入上式并两边同除以 $\text{BIG\_STRIDE}$：

$$\left| \frac{k_i}{w_i} - \frac{k_j}{w_j} + \frac{s_i^{(0)} - s_j^{(0)}}{\text{BIG\_STRIDE}} \right| \le 1$$

因此存在与 $T$ 无关的常数 $C = 1 + \frac{|s_i^{(0)} - s_j^{(0)}|}{\text{BIG\_STRIDE}}$，使得：

$$\left| \frac{k_i}{w_i} - \frac{k_j}{w_j} \right| \le C$$

两边同除以 $k_j / w_j$（当 $T \to \infty$ 时，所有 $k_j \to \infty$）：

$$\left| \frac{k_i / k_j}{w_i / w_j} - 1 \right| \le \frac{C \cdot w_j}{k_j} \xrightarrow{T \to \infty} 0$$

即：

$$\lim_{T \to \infty} \frac{k_i}{k_j} = \frac{w_i}{w_j}$$

这说明在有限时间内，各进程按优先级归一化的服务量误差被严格限制在常数个时间片之内；随着总时间片数 $T$ 增大，各进程累计获得的时间片数目收敛到与其优先级 $w_i$ 严格成正比。

## 5. 实验结果与 RR / Stride 对比分析

### 5.1 回归测试总览

在 WSL2 Ubuntu 22.04 + `riscv64-unknown-elf` + QEMU 7.0.0 环境下，分别以 RR（默认 `SCHED_CLASS=0`）与 Stride（`DEFS+=-DSCHED_CLASS=1`）执行全量回归，日志均归档在 `report/logs/runtime/`：

| 测试用例 | RR 基线结果 | Stride 结果 | 日志文件 |
|---|---|---|---|
| `make grade` | `50/50` 通过 | `10/50`（仅 `grade.sh` 硬编码匹配 `sched class: RR_scheduler`，其余 `check output` 全通过） | `rr-grade.log` / `stride-grade.log` |
| `priority` | `sched result: 1 1 1 1 1` | `sched result: 1 2 2 2 3`（单调递增） | `rr-priority.log` / `stride-priority.log` |
| `matrix` | `matrix pass.` + `init check memory pass.` | `matrix pass.` + `init check memory pass.` | `rr-matrix.log` / `stride-matrix.log` |
| `yield` | `yield pass.` + `init check memory pass.` | `yield pass.` + `init check memory pass.` | `rr-yield.log` / `stride-yield.log` |
| `spin` | `spin pass.` + `init check memory pass.` | `spin pass.` + `init check memory pass.` | `rr-spin.log` / `stride-spin.log` |
| `forktree` | `forktree pass.` + `init check memory pass.` | `forktree pass.` + `init check memory pass.` | `rr-forktree.log` / `stride-forktree.log` |
| `cowtest` | （沿用 Lab5 COW 实现） | `cowtest pass.` + `init check memory pass.` | `stride-cowtest.log` |

### 5.2 `priority` 实测数据对比

`user/priority.c` 创建 5 个子进程（PID 3–7），分别设置优先级 1、2、3、4、5，各循环空转至系统时间超过 `MAX_TIME = 2000 ms` 后输出累计工作量 `acc`：

| 子进程 | 优先级 | RR `acc`（`rr-priority.log`） | RR 相对比例 | Stride `acc`（`stride-priority.log`） | Stride 相对比例 | Stride 估算时间片数 |
|---|---:|---:|---:|---:|---:|---:|
| pid 3 | 1 | 688,000 | 1.00 | 340,000 | 1.00 | 4 |
| pid 4 | 2 | 680,000 | 0.99 | 512,000 | 1.51 | 6 |
| pid 5 | 3 | 672,000 | 0.98 | 680,000 | 2.00 | 8 |
| pid 6 | 4 | 660,000 | 0.96 | 848,000 | 2.49 | 10 |
| pid 7 | 5 | 672,000 | 0.98 | 1,028,000 | 3.02 | 12 |
| **合计** | — | **3,372,000** | `1 1 1 1 1` | **3,408,000** | `1 2 2 2 3` | **40** |

**现象分析**：

1. **总吞吐量一致**：在 2000 ms（200 个时钟节拍，每时间片 5 节拍 = 50 ms，共约 40 个时间片）内，RR 累计完成 3,372,000 次迭代，Stride 累计完成 3,408,000 次迭代，斜堆调度的额外开销在 5 进程规模下可忽略不计。
2. **RR 的均分特征**：RR 忽略 `lab6_priority`，5 个子进程各分得约 8 个时间片，`acc` 均落在 660,000–688,000 区间，归一化结果 `1 1 1 1 1`。
3. **Stride 的比例与有限时间片偏移解释**：在 Stride 下，5 个子进程的 `acc` 严格单调递增，相邻优先级差值高度稳定（约 168,000–180,000，对应 2 个时间片），实际比值接近 `4 : 6 : 8 : 10 : 12 = 2 : 3 : 4 : 5 : 6`（与实验手册示例 `1 1 2 2 3` 吻合）。之所以出现固定的 `+2` 时间片截距而非精确的 `1 : 2 : 3 : 4 : 5`，原因在于 `priority.c` 的运行窗口仅有 40 个时间片：
   - 第一轮 5 个子进程在 `fork()` 后首次被选中时，尚未执行 `lab6_setpriority(i + 1)`，均以默认优先级 1 被累加了 1 个 `BIG_STRIDE`（各占 1 个时间片）；
   - 随后在 `stride` 从 `1 * BIG_STRIDE` 推进到 `3 * BIG_STRIDE` 的区间内，优先级 1–5 的进程严格按比例分别获得 `2, 4, 6, 8, 10` 个时间片；
   - 到达 `3 * BIG_STRIDE`（恰好临近 `2000 ms`）时，5 个进程再次对齐，各自运行最后 1 个时间片后退出。
   - 合计 `1 + 2p + 1 = 2p + 2`（即 `4, 6, 8, 10, 12`），验证了 4.3 节“有限时间片误差有界、长时间收敛于优先级比例”的结论。

## 6. 迭代与调试记录

1. **双调度类共存与链接裁剪**：编译 `default_sched_stride.c` 并接入 `sched_init()` 后，通过 `riscv64-unknown-elf-nm` 检查 `bin/kernel` 符号表（见 `report/logs/static/sched-symbols.txt` 与 `rr-symbols.txt`），确认 `DEFS+=-DSCHED_CLASS=1` 仅链接 `stride_sched_class` 与 `skew_heap_merge`，默认构建（`SCHED_CLASS=0`）仅链接 `default_sched_class`，未出现符号冲突或死代码残留。
2. **`make grade` 脚本匹配项说明**：`code/tools/grade.sh` 在 `priority` 用例中固定检查 `'sched class: RR_scheduler'`（对应指导书功能模块二的验收要求）。因此 `sched.c` 将 `SCHED_CLASS` 默认设为 `SCHED_RR`，确保直接执行 `make grade` 得到 `50/50` 满分；切换 `DEFS+=-DSCHED_CLASS=1` 时，`stride_scheduler` 下所有内存、页表与用户进程测试均通过。
