# ROB 模块说明

ROB（Reorder Buffer，重排序缓冲区）用于跟踪已分派但尚未提交的指令。指令可以乱序完成，模块只允许从队头按程序顺序提交。

当前实现是一个普通 C++ 类，不依赖 SystemC 时钟。上层逻辑负责调用分派、完成/回写和提交接口。

## 数据结构

- `ROBInstruction`：指令元数据，包含指令 ID、PC、操作类型和目的寄存器。`destination == -1` 表示不写寄存器。
- `ROBOp`：操作类型，包括 `ALU`、`LOAD`、`STORE`、`BRANCH` 和 `OTHER`。
- `ROBTag`：ROB 为每条分派指令分配的 64 位标签。`0` 是无效标签。
- `ROBCommit`：提交时返回的标签、指令元数据和结果值。

## 接口和行为

| 接口 | 行为 |
|---|---|
| `ROB(capacity = 16)` | 创建指定容量的 ROB。容量必须大于 0，否则抛出 `std::invalid_argument`。 |
| `dispatch(instruction, tag_out)` | 将指令放入队尾并分配标签。队列已满时返回 `false`，并把 `tag_out` 设为无效标签。 |
| `writeback(tag, value)` | 按标签写入执行结果并标记指令完成。无效、已移除或已完成的标签会被拒绝。 |
| `mark_complete(tag)` | 标记不需要结果回写的指令已完成，例如已完成执行的 Store 或 Branch。 |
| `can_commit()` | 仅当 ROB 非空且队头指令已完成时返回 `true`。 |
| `commit(result)` | 提交并移除队头指令，将其信息写入 `result`。队头未完成或 ROB 为空时返回 `false`。 |
| `flush_younger_than(branch_tag)` | 保留分支指令和它之前的条目，删除分支之后的条目；返回删除数量。标签不存在时返回 `0`。 |
| `flush()` | 清空 ROB 中的全部条目。 |
| `contains`、`empty`、`full`、`size`、`capacity` | 查询标签是否存在和当前队列状态。 |
| `dump_status()` | 按程序顺序打印当前队列条目。 |

ROB 使用环形存储槽。标签独立于槽位递增，因此槽位复用时不会复用仍可能迟到的旧标签；被清除条目的迟到回写会因标签不在队列中而失败。

## 使用示例

```cpp
ROB rob(8);

ROBInstruction load{42, 0x100, ROBOp::LOAD, 5};
ROBTag tag = INVALID_ROB_TAG;
if (rob.dispatch(load, tag)) {
    // 指令执行完成后回写结果。
    rob.writeback(tag, 0xDEADBEEF);
}

ROBCommit committed;
if (rob.commit(committed)) {
    // committed.instruction.destination 是目的寄存器；
    // committed.value 是该指令的结果。
}
```

没有寄存器结果的指令可在完成后调用 `mark_complete(tag)`。提交仍然受队头顺序约束。

## 构建和测试

在仓库根目录运行：

```sh
cmake -S . -B build
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

ROB 的 GoogleTest 用例位于 `test/rob_test.cpp`，覆盖容量限制、乱序回写与按序提交、无结果完成、分支清除、环形槽位复用和整体清空。

完整流程演示位于 `test/test.cpp` 的 `TEST_rob()`，主程序会调用它，展示队列满时的分派阻塞、乱序完成、按序提交和分支恢复。
