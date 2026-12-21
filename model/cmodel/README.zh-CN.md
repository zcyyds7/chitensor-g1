# ChiTensor C-model

[English](README.md) · **简体中文**

[工程入口](../../README.zh-CN.md) · [主规格](../../SPEC.zh-CN.md) · [CT-M](../../docs/01-compute.zh-CN.md) · [HBM](../../docs/02-memory.zh-CN.md) · [设计](DESIGN.zh-CN.md)

C11 参考库模拟设备复位、任务分发、矩阵运算、访存和数据搬运，并校验推理请求。调用方持有状态和存储空间。库内的 MMU 负责地址翻译，直达存储后端可使用调用方提供的字节数组。队列时序和带宽估算由性能模型负责。

## 1. 模块目录

```text
model/cmodel/
├── CMakeLists.txt
├── README.md / README.zh-CN.md
├── DESIGN.md / DESIGN.zh-CN.md
├── include/chitensor/                  status.h, device.h, dispatch.h,
│                                      scratchpad.h, cache.h, mmu.h, inference.h,
│                                      ctm.h, hbm.h, dma.h, ordering.h,
│                                      memory.h, lsu.h
├── examples/                           hbm_burst.c
├── src/
│   ├── device/                        device.c
│   ├── dispatch/                      dispatch.c
│   ├── isa/
│   ├── compute/
│   │   ├── wave/
│   │   ├── scalar/
│   │   ├── vector/
│   │   ├── matrix/                      ctm.c
│   │   ├── numeric/
│   │   └── lsu/                        lsu.c
│   ├── inference/                       contract.c
│   ├── memory/
│   │   ├── scratchpad/                  scratchpad.c
│   │   ├── cache/                       cache.c
│   │   ├── mmu/                         mmu.c
│   │   ├── ordering/                    ordering.c
│   │   ├── direct/                      direct.c
│   │   └── hbm/                         map.c
│   ├── dma/                            dma.c
│   ├── sync/
│   ├── fabric/
│   └── ras/
└── tests/                              check.h, test_*.c
```

第一阶段按照完整接口实现设备复位序号、任务分发准入、片上本地存储所有权、共享缓存租约、页表翻译、直达存储、LSU 范围传输、DMA 完成机制、内存顺序、推理提交校验、矩阵执行和 HBM 映射。其余叶目录仍为明确职责的预留工作。公开声明集中在 `include/chitensor/`，私有辅助函数归各自模块，独立确定性测试放在 `tests/`。一份 CMake 工程显式列出编译源，各模块独立注册测试程序。

| 源码路径 | 状态与职责 | 第一条验收用例 |
|---|---|---|
| `device` | 上下文、分区、复位序号、能力配置 | 复位后旧响应迟到 |
| `dispatch` | 队列、描述符校验、grid 与工作组准入 | 工作组资源需求超限 |
| `isa` | 公共译码、能力检查、异常优先级 | 不支持的编码无副作用 |
| `compute/wave` | PC、活动掩码、寄存器、分支分歧和汇合 | 非活动 lane 禁止提交 |
| `compute/scalar`、`compute/vector` | 一致控制流、逐 lane 运算、谓词、洗牌与归约 | 部分 lane 有效且源 lane 被屏蔽 |
| `compute/numeric` | 共享格式转换、舍入、异常、NaN 与饱和 | 边界、中点、次正规数与溢出 |
| `compute/matrix` | tile 布局、累加槽、点积、累加与写回 | 已有有符号 8 位 INIT、ADD 与 STORE |
| `compute/lsu` | 展开逐 lane 字节范围，跨页、跨行拆分并收集返回 | 带掩码访问跨页且其中一页故障 |
| `inference` | 校验 tensor、算子、DMA、权重分片和 KV-cache 契约 | 非法 prefill/decode 提交不能被接受 |
| `memory/mmu` | VA 翻译、权限、ASID、TLB 失效与缺页 | 在途请求期间重映射 |
| `memory/direct` | 调用方持有的物理存储回调和带掩码写入 | 后端失败时报告已完成字节数并保留故障 |
| `memory/scratchpad` | 工作组私有的字节存储和边界 | 一区 DMA 填充，另一区参与计算 |
| `memory/cache` | 共享干净缓存行元数据、访问类别、失效和旁路 | 只读租约撤销后拒绝在途填充 |
| `memory/ordering` | 地址级标量原子、作用域、获取与释放、栅栏 | acquire 观察兼容的 release |
| `memory/hbm` | 分区几何、条带映射、存储后端接口 | 已有六堆映射和范围检查 |
| `dma` | 物理存储和本地存储之间的传输描述符与完成字节数 | 传输失败不得报告成功 |
| `sync` | 屏障和事件序号 | 迟到事件被忽略 |
| `fabric`、`ras` | 目的端、事务身份、重放、数据毒化、故障与恢复 | 跨复位重复响应或损坏读 |

### 数据路径与缓存策略

1. `device → dispatch → isa → compute` 管理架构执行。wave 持有寄存器与掩码，运算模块产生结果，指令成功后才提交约定的状态变化。CT-M 独立译码先放在矩阵模块，第二个指令族出现后再抽取公共部分。
2. `lsu → mmu → cache / ordering → fabric → hbm` 处理全局访问。取指、标量和向量读取通过共享缓存的 **instruction**、**scalar** 和 **vector** 类别进入。首轮分别验证不可变代码、只读常量广播和合并后的干净向量读取。计算裸片范围的 `l2` 用另一个缓存实例表示。张量 DMA 可以旁路客户端缓存。可写共享数据和原子操作直达归属控制器。
3. 在 `memory/cache` 共用干净缓存行的表示。副本键包含隔离域、物理行、复位序号和租约版本，先检查权限再查找。撤销时停发新填充，排空或拒收旧响应，失效所有客户端，收到确认后才允许写入。替换代码时同步失效取指副本。TLB 的翻译状态归 MMU。显式本地存储以局部偏移寻址，绕过缓存。
4. G0 先直达存储后端。G1 在相同合法输入和同步条件下，对照直达路径与开启干净副本路径的结果、故障及完成顺序。命中率、替换、MSHR、bank 冲突、仲裁和延迟放在 `model/perf`。仿真适配器归入 `model/verilator` 或 `verification`。物理 L3 需独立提供流量和面积依据。

### 实现顺序

目前可以用 LSU 通过 MMU 访问直达存储后端，也可以用 DMA 在物理存储与本地存储之间搬运数据。顺序模型记录原子更新和作用域相容的 release/acquire 操作。推理接口只校验请求。后续还需实现数值转换、线程组内指令执行、向量运算、队列管理和跨裸片故障恢复。

### 公开设计参考

- NVIDIA Hopper 在物理实现上共享 L1、纹理与共享内存资源，PTX 对异步访问路径规定同步行为。G1 把资源共享和可见性分别建模。[Hopper](https://docs.nvidia.com/cuda/hopper-tuning-guide/) · [PTX](https://docs.nvidia.com/cuda/parallel-thread-execution/)
- AMD 公开资料区分取指、标量和向量访问，并说明 CDNA 3 每颗 XCD 的 L2。Intel 公开了工作组显式管理的局部存储。G1 据此区分访问类别和 scratchpad。[AMD L2](https://rocm.docs.amd.com/projects/rocprofiler-compute/en/docs-10.2.0/conceptual/cdna/l2-cache.html) · [CDNA 3](https://www.amd.com/content/dam/amd/en/documents/instinct-tech-docs/white-papers/amd-cdna-3-white-paper.pdf) · [Intel SLM](https://www.intel.com/content/www/us/en/docs/oneapi/optimization-guide-gpu/2025-0/shared-local-memory.html)
- NVDLA 的模型分别编译缓冲、DMA 和 MAC 模块。gem5 区分寄存器状态与多种访存流水线。缓存性能分析和 trace 接口还参考 GPGPU-Sim 与 Accel-Sim。[NVDLA C-model](https://raw.githubusercontent.com/nvdla/hw/nvdlav1/cmod/Makefile) · [gem5](https://gem5.googlesource.com/public/gem5/%2B/fbaa164b6a7275760066b62fb863501c67dd2ffe/src/gpu-compute/compute_unit.hh) · [GPGPU-Sim](https://github.com/gpgpu-sim/gpgpu-sim_distribution/blob/dev/src/gpgpu-sim/gpu-cache.h) · [Accel-Sim](https://github.com/accel-sim/accel-sim-framework)

## 2. 构建与集成

从项目根目录运行，需要 CMake 3.20+ 和 C11 编译器。单配置生成器如需优化构建，在配置时追加 `-DCMAKE_BUILD_TYPE=Release`。

```sh
cmake -S model/cmodel -B out/cmodel
cmake --build out/cmodel --config Release
ctest --test-dir out/cmodel -C Release --output-on-failure
```

父工程可通过 `add_subdirectory(model/cmodel)` 引入并链接 `ChiTensor::cmodel`。静态库目标会导出头文件搜索路径。仅在独立顶层构建且启用 `BUILD_TESTING` 时注册 CTest。不同 kernel 或仿真上下文各自拥有状态并负责同步内存。

## 3. 现有接口

| 入口 | 输入与归属 | 结果 |
|---|---|---|
| `ctm_reset` | 调用方持有的有效 `struct ctm_state` | 使唯一槽失效。跨租户复用前另行清理底层存储 |
| `ctm_step` | 已清零或已复位的状态、64 位指令字数值、独占的 2 MiB 字节缓冲区 | 执行一条指令，返回成功、非法编码、越界或未初始化对应的状态码。拒绝时保持状态与内存原值 |
| `ct_hbm_map` | 六堆各自从起点可用的字节数、1 或 8 个分区、分区编号、分区相对物理偏移及非零长度 | 检查完整区间并返回第一个条带内片段。失败返回 false，保持输出参数原值 |
| `ct_device_*` | 调用方持有的能力与复位序号 | 初始化、复位并检查迟到响应，不保存隐藏状态 |
| `ct_dispatch_*` | 调用方持有的限制和工作组描述符 | 无部分更新地预留或释放资源 |
| `ct_scratchpad_*` | 调用方持有的字节存储、所有者和复位序号 | 只对授权绑定读、写和清理 |
| `ct_cache_*` | 调用方持有的元数据项和租约 | 探测、填充干净行，并拒绝被撤销租约的填充 |
| `ct_mmu_*` | 调用方持有的页表项、地址空间请求和复位序号 | 翻译授权页面，并拒绝过期或溢出的范围 |
| `ct_linear_memory_*` | 调用方提供的字节数组和容量 | 物理地址读写，支持按字节屏蔽写入 |
| `ct_lsu_load`、`ct_lsu_store` | 虚拟地址、长度、掩码与权限 | 加载须请求读权限，存储须请求写权限。先检查全部有效字节，再访问后端。后端出错时报告已完成的字节数 |
| `ct_inference_validate_*` | 张量、算子、DMA、权重分片和 KV 缓存描述符 | 检查推理请求，不执行算子 |
| `ct_dma_*` | 调用方持有的本地存储、物理存储后端和绑定复位序号的描述符 | 传输一段范围，后端失败时报告零完成字节 |
| `ct_ordering_*` | 调用方持有的地址单元、内存顺序、作用域和复位序号 | 记录标量原子更新、release/acquire 观察和栅栏 |

CT-M 调用方先按小端顺序组装指令字。输入为 K 优先排列的有符号字节，累加按模 2³² 回绕，结果按小端 32 位字写回。G0 只支持槽 0，操作码与字段见 [ctm.yaml](../../arch/isa/ctm.yaml)。

HBM 取所有堆中最短的可用前缀，按 256 B 对齐后等分。整笔操作期间保持布局稳定。每一步将偏移增加返回的片段长度，剩余长度相应减少，直至为零。页表翻译、权限与实际数据搬运归调用方负责。区间越界时须在首个片段发出前拒绝整笔请求。例如分区 0 中偏移 250、长度 100 的访问，会先返回堆 0 的 6 字节，再返回堆 1 的 94 字节。

## 4. 验证与变更规则

CTest 覆盖溢出、小端写回、复位、各堆可用容量不同、分区尾部、非法区间、DMA 所有权、后端失败、内存操作的作用域和复位序号，以及 65,536 行的六列排列。从项目根目录运行 `python verification/directed/ctm.py --c-only` 可用 Python 独立核算 C 结果。去掉 `--c-only` 后还会用 Icarus Verilog 运行 SystemVerilog 仿真。当前 RTL 对拍仅覆盖 CT-M。

修改可观测行为时，同步维护对应 YAML 和中英文文档，至少补一项合法和一项拒绝用例，再运行独立模型与受影响的 RTL 对拍。参考实现独立于流水级、仲裁顺序和 RTL 内部信号。失败时保存第一条产生差异的指令、输入字节、前态、输出和随机种子。
