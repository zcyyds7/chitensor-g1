# ChiTensor G1

<!-- SPDX-License-Identifier: Apache-2.0 -->

[![CI](https://github.com/zcyyds7/chitensor-g1/actions/workflows/ci.yml/badge.svg)](https://github.com/zcyyds7/chitensor-g1/actions/workflows/ci.yml) · [English](README.md) · [架构规格](SPEC.zh-CN.md) · [C-model 指南](model/cmodel/README.zh-CN.md) · [研制计划](docs/00-overview.zh-CN.md) · [Apache-2.0](LICENSE)

**ChiTensor G1 是面向通用并行计算和人工智能的开源 GPU 架构。** 在普通电脑上就能运行 C11 内存模型，也可以用 C、Python 和 SystemVerilog 交叉验证 INT8 矩阵运算。无需 GPU 或厂商提供的开发套件。

## 每行多留 256 字节，访存会更均匀吗？

从地址 0 开始，连续读取 32 行数据，每行读一个 256 字节的条带。相邻两行的起始地址相差 4096 字节时，六堆 HBM 中有两堆完全没有收到请求。把行距增加到 4352 字节后，每堆收到 4 到 6 次请求。

![六堆 HBM 收到的请求数。行距为 4096 字节时依次为 12、5、0、10、5、0，行距为 4352 字节时依次为 4、5、6、6、6、5。](docs/hbm-burst.svg)

这次调整多占 **6.25%** 的空间。增加行距也可能适得其反。把行距从 65536 字节增加到 65792 字节，最忙的一堆收到的请求反而从 6 次升到 10 次。图中统计的是地址映射结果。要判断实际吞吐量，还需考虑控制器排队、缓存命中和访问时序。

### 运行实验

在 Linux 或 macOS 上，只需安装 Git 和 C11 编译器。[示例程序](model/cmodel/examples/hbm_burst.c)直接调用参考库的[地址映射函数](model/cmodel/src/memory/hbm/map.c)。

```sh
git clone https://github.com/zcyyds7/chitensor-g1.git
cd chitensor-g1
cc -std=c11 -Imodel/cmodel/include model/cmodel/examples/hbm_burst.c model/cmodel/src/memory/hbm/map.c -o hbm_burst
./hbm_burst
```

试着运行 `./hbm_burst 4352 256`，把起始地址向后移一个条带。第一个参数是行距，第二个是起始偏移，单位均为字节，都须为 256 的整数倍。想看不同起始地址对结果的影响，可以读[覆盖 16,384 个访问窗口的实验](docs/02-memory.zh-CN.md)。

## 现在能运行什么？

| 模块 | 代码与文档 | 当前进展 |
| --- | --- | --- |
| 矩阵运算 | [指令编码](arch/isa/ctm.yaml) · [RTL](rtl/compute/matrix/ctm_g0.sv) · [对照测试](verification/directed/ctm.py) | G0 使用有符号 INT8 输入计算 64 × 64 的矩阵块，以 32 位整数累加并写回。测试覆盖复位、非法指令和写入停顿。 |
| 内存系统 | [C 接口](model/cmodel/include/chitensor) · [测试用例](model/cmodel/tests) | 已实现地址翻译、带掩码的读写、本地存储访问、DMA、缓存元数据、内存访问顺序和 HBM 映射。 |
| 大模型推理 | [推理请求校验](model/cmodel/src/inference/contract.c) | 能校验预填充和逐词解码阶段的张量布局、权重分片及 KV 缓存描述符。尚不能运行完整大模型。 |
| G1 架构 | [参数表](arch/params/g1.yaml) · [矩阵乘法性能模型](model/perf/src/budget.py) | 正在评估四颗计算裸片、两颗 I/O 裸片和六堆 HBM 的方案。吞吐量估算给出的是假设条件下的理论上限。 |

G0 用于原型验证。G1 正处于架构评审准备阶段（M0），尚未流片，也没有板卡实测性能数据。

## 构建与验证

在仓库根目录运行以下命令，需要 CMake 3.20 及以上版本和 C11 编译工具链。构建过程也会生成 `hbm_burst`。使用 Visual Studio 构建后，可以在 PowerShell 中运行 `out\cmodel\Release\hbm_burst.exe`。

```sh
cmake -S model/cmodel -B out/cmodel -DCMAKE_BUILD_TYPE=Release
cmake --build out/cmodel --config Release
ctest --test-dir out/cmodel -C Release --output-on-failure
```

运行 Python 实验和 24 组矩阵对照测试时，建议在 Linux 上使用 Python 3.10 及以上版本的虚拟环境，并安装 GCC 或 Clang。

```sh
python -m pip install PyYAML
python scripts/ci/check_plan.py
python model/perf/src/budget.py --pitch-study
python verification/directed/ctm.py --c-only
```

安装 Icarus Verilog 后，运行 `python verification/directed/ctm.py` 即可在 SystemVerilog 中重放同一批测试。运行 `python verification/directed/hbm.py out/cmodel/hbm_burst` 可以比较 C 与 Python 的 HBM 映射结果，核对上图的数据。完整步骤见[自动验证流程](.github/workflows/ci.yml)。

## 参与实验

起始地址只移动一个条带，最忙的 HBM 会不会换成另一堆？欢迎在[实验记录](https://github.com/zcyyds7/chitensor-g1/issues/new?template=workload.yml)中写下行距、两次的起始偏移和每堆的请求数。提交代码前请阅读[贡献指南](CONTRIBUTING.zh-CN.md)。架构问题可以在[讨论区](https://github.com/zcyyds7/chitensor-g1/discussions)交流。

[开源许可证](LICENSE) · [版权声明](NOTICE) · 作者联系方式 `740033240@qq.com`
