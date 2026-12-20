# Lab6 构建、运行与日志归档说明

负责人：2410749 宋秋实

## 1. 环境与复现命令

- 运行环境：WSL2 Ubuntu 22.04、`riscv64-unknown-elf-gcc`、`qemu-system-riscv64 7.0.0`、OpenSBI `fw_dynamic`
- 工作目录：`~/ucore-lab/lab6/code`

`sched_init()` 中保留单一调度类切换点，通过 `SCHED_CLASS` 宏控制调度器：

- `SCHED_STRIDE = 1`（默认）：绑定 `stride_sched_class`，完成指导书要求的缺省调度器替换；
- `SCHED_RR = 0`：绑定 `default_sched_class`，作为对照配置；
- `SCHED_FIFO = 2`、`SCHED_SJF = 3`、`SCHED_PRIORITY = 4`、`SCHED_HRRN = 5`：Challenge 1 调度类；
- `SCHED_METRICS = 0`（默认关闭，零追踪开销），运行 `schedbench` 采集指标时传入 `DEFS+=-DSCHED_METRICS=1`。

### 默认构建（Stride 调度器与 `make grade`）

```bash
make clean
make grade
```

### RR 对照构建与运行

```bash
make clean
make build-priority DEFS+=-DSCHED_CLASS=0
qemu-system-riscv64 -machine virt -nographic -bios default -kernel bin/ucore.img
```

## 2. 日志清单

### 运行时日志（`report/logs/runtime/`）

- `rr-grade.log`：RR 对照构建下的 `make grade` 输出。
- `rr-priority.log` / `rr-matrix.log` / `rr-yield.log` / `rr-spin.log` / `rr-forktree.log`：RR 基线五项回归测试完整串口日志。
- `stride-build.log`：Stride 构建完整编译与链接日志。
- `stride-grade.log`：默认 Stride 配置执行 `make grade` 的最终输出（`50/50`）。
- `stride-priority.log` / `stride-matrix.log` / `stride-yield.log` / `stride-spin.log` / `stride-forktree.log` / `stride-cowtest.log`：Stride 调度器下六项回归测试完整串口日志。

### 静态分析日志（`report/logs/static/`）

- `sched-symbols.txt`：Stride 构建下 `bin/kernel` 中调度相关符号表（`stride_*`、`skew_heap_merge`、`sched_init`）。
- `rr-symbols.txt`：RR 构建下 `bin/kernel` 中调度相关符号表（`RR_*`、`default_sched_class`、`sched_init`）。
- `stride-disasm.asm`：`sched_init` 及五个 `stride_*` 函数的 RISC-V 64 反汇编输出。
