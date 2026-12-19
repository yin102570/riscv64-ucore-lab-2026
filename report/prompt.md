# Lab6 提示词索引

每个文件均包含该模块的 spec、完整最终 prompt、实际结果和调试记录。提示词先固定输入输出、不变量和修改边界，再要求生成代码；运行结果由 `report/logs/runtime/` 中的串口日志核对。

| 文件 | 内容 |
|---|---|
| `prompts/module1.md` | 调度字段初始化、时钟中断和框架接入 |
| `prompts/module2.md` | RR 五个接口、链表不变量和时间片 |
| `prompts/module3.md` | Stride、斜堆、溢出比较和比例证明 |
| `prompts/challenge1.md` | FIFO、SJF、Priority、HRRN 与定量测试 |
| `prompts/challenge2.md` | 简化 CFS、vruntime、权重和对照实验 |

提示词记录中的命令使用 WSL2、`riscv64-unknown-elf-gcc` 和 QEMU；不把没有实际运行过的输出写入报告。
