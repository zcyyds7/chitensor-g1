# ChiTensor C-model 设计

[English](DESIGN.md) · **简体中文**

[C-model 指南](README.zh-CN.md) · [架构主规格](../../SPEC.zh-CN.md) · [内存契约](../../docs/02-memory.zh-CN.md)

本文规定架构参考模型各模块的职责及调用规则。

## 1. 模型范围

C-model 规定哪些状态变化合法，以及外部可以观察到哪些数值、故障和完成序号。它不估算延迟，不选择仲裁顺序，也不描述某一种 SRAM、PHY 或队列深度。这些内容归入 `model/perf`、事务级模型和 RTL 验证。

对于相同的输入状态，每个公开操作都必须得到相同结果。先完成校验，再修改状态。被拒绝的操作不得改变调用方持有的状态或输出缓冲区。复位通过复位序号表示，因此复位前接受的响应不能在复位后提交。

## 2. 模块职责与依赖关系

```text
device
  └─ dispatch
      └─ isa
          └─ compute/{wave,scalar,vector,matrix,lsu}
compute/{scalar,vector,matrix} -> compute/numeric
compute/lsu -> memory/{mmu,direct}
inference -> submission validation
memory/cache -> fabric -> memory/hbm
dma -> memory/{scratchpad,cache} and fabric
sync -> memory/ordering
ras -> device and fabric
```

| 模块 | 职责 | 依赖 | 首项验收内容 |
|---|---|---|---|
| `device` | 设备能力、在线状态和复位序号 | 公共状态类型 | 初始化、复位和序号检查 |
| `dispatch` | 工作组准入和资源预留 | `device` 复位序号 | 超限预留被拒绝且计数器不变 |
| `inference` | 推理请求和张量描述符校验 | 公共状态类型 | 拒绝非法权重分片和 KV 缓存描述符 |
| `isa` | 多个指令族出现后的公共译码和能力检查 | 架构定义 | 非法编码没有副作用 |
| `compute/wave` | PC、活动掩码、寄存器和分歧汇合 | `isa`、`numeric` | 非活动 lane 不能提交 |
| `compute/scalar`、`compute/vector` | 统一运算和逐 lane 运算 | `wave`、`numeric`、LSU | 掩码算术和 shuffle |
| `compute/matrix` | tile 状态、累加和写回 | `numeric`、scratchpad | CT-M 整数运算 |
| `compute/lsu` | 合并后的访问范围和访问故障 | MMU、直达存储后端 | 带掩码跨页访问 |
| `compute/numeric` | 格式转换、舍入和异常 | 架构定义 | 边界与溢出向量 |
| `memory/scratchpad` | 工作组拥有的显式字节区 | 公共状态类型 | 授权读写 |
| `memory/cache` | 干净缓存行元数据、访问类别和租约失效 | 设备复位序号 | 共享行命中和撤销 |
| `memory/mmu` | VA 翻译、权限和 TLB 序号 | 设备复位序号 | 重映射拒绝旧翻译 |
| `memory/ordering` | 原子和栅栏可见性规则 | 设备复位序号 | acquire 观察 release 值 |
| `memory/hbm` | 分区几何和条带映射 | 架构参数 | 整段校验和片段映射 |
| `memory/direct` | 调用方提供的物理后端存储回调 | MMU 翻译结果 | 读和带掩码写保持回调失败语义 |
| `dma` | 传输描述符校验和完成字节数 | scratchpad、fabric、复位序号 | 失败传输不能报告成功 |
| `sync` | 屏障和事件序号 | ordering、设备复位序号 | 迟到事件被忽略 |
| `fabric` | 事务身份、路由结果和重放身份 | 设备复位序号 | 重复响应保持幂等 |
| `ras` | 故障记录和恢复范围 | device、fabric | 损坏读到达所属者 |

`L1I`、`L1S` 和 `L1V` 是 `memory/cache` 中的访问类别，不是三个独立实现。L2 是另一个具有不同范围和容量的缓存实例。这样可以把缓存行身份、租约失效和复位处理集中在一处，同时保留以后独立调整客户端策略的空间。

## 3. 状态与数据归属

- 公开结构体由调用方持有。模型不分配隐藏的设备或缓存状态。
- 设备保存当前复位序号。上下文、任务分发预留、本地存储绑定和缓存租约都携带该序号。
- 片上本地存储拥有一段字节区和一个所有者令牌。重新绑定不会擦除字节。交给另一个所有者前，调用方必须先清理这段区域。
- 缓存模型只保存元数据。后端存储仍由内存系统适配器持有。一个干净行可以由多个访问类别共享，但租约撤销后不能继续填充该行。
- 顺序表保存调用方定义的标量单元和可见性序号。acquire 只有在作用域覆盖 release 时才建立同步观察。
- HBM 映射每次返回一个连续片段。它不搬运数据，也不会在一次操作期间改变映射。

## 4. 实现进度

目前可以单独测试任务准入、存储访问、DMA 和内存顺序。LSU 的读写类型必须与请求权限一致。对长度非零的访问，以最后一个字节判断地址是否溢出。跨页访问先检查所有启用的字节，检查失败时不访问后端。如果后端在传输中途报错，已经完成的片段仍然有效。推理请求校验、CT-M 和 HBM 映射都可以独立调用。完整的指令执行、队列调度和跨裸片故障恢复仍待实现。

每个实现阶段都必须同时增加公开接口、确定性单元测试和失败用例。目录存在或性能估算通过，都不等于模块已经实现。

## 5. 变更规则

- 译码和资源校验必须先于所有读写。
- 模块不能访问另一个模块的私有状态。跨模块影响必须使用公开契约或适配器。
- 架构结果不依赖流水级深度、仲裁和缓存替换策略。
- 任何复位序号或租约不匹配都必须拒绝，且不修改状态。
- 每次行为变更都要同步 ISA 或参数源文件、两种语言文档和受影响的 CTest 或定向对拍。

## 6. 设计依据

公开架构资料支持几条明确的工程规律。NVIDIA Hopper 把大块 tensor 搬运做成显式的异步引擎，因此计算发射和数据搬运可以重叠。AMD CDNA 公开说明 L1 向量缓存采用宽松一致性，并在更低的缓存层维护硬件一致性。NVDLA 将 DMA、片上缓冲和 MAC 执行分开，因为外部内存无法直接持续供给阵列。OpenTitan 把规格、开发和签核作为不同的评审状态管理。

C-model 按状态的归属划分模块。共享缓存核心先建模干净副本和租约撤销，再考虑可写一致性。本地存储与 DMA 保持分离，因为显式搬运有独立的完成和失败语义。任务分发在计算前完成准入，避免不可能的工作组部分提交。周期精确的缓存或队列模型不放进此库，因为它会把架构正确性绑定到尚未冻结的微架构。

参考资料：[NVIDIA Hopper Tuning Guide](https://docs.nvidia.com/cuda/hopper-tuning-guide/)、[AMD CDNA three architecture](https://www.amd.com/content/dam/amd/en/documents/instinct-tech-docs/white-papers/amd-cdna-3-white-paper.pdf)、[NVDLA unit description](https://nvdla.org/hw/v1/ias/unit_description.html)、[OpenTitan development stages](https://opentitan.org/book/doc/project_governance/development_stages.html)。
