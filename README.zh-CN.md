# ChiTensor G1

<!-- SPDX-License-Identifier: Apache-2.0 -->

**开源 GPU 架构 · 可执行 C-model · 可复现工程证据**

作者联系方式：`740033240@qq.com`

[English](README.md) · [C-model 指南](model/cmodel/README.zh-CN.md) · [贡献指南](CONTRIBUTING.md) · [开发路线](docs/00-overview.zh-CN.md)

[![CI](https://github.com/zcyyds7/chitensor-g1/actions/workflows/ci.yml/badge.svg)](https://github.com/zcyyds7/chitensor-g1/actions/workflows/ci.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![Language](https://img.shields.io/badge/model-C11-orange.svg)](model/cmodel/README.zh-CN.md)
[![Stage](https://img.shields.io/badge/stage-M0%20design%20review-purple.svg)](docs/00-overview.zh-CN.md)

> **让 GPU 的想法走出 PPT，变成别人能检查、能运行、能继续改进的工程证据。**

ChiTensor G1 是面向 AI 和 HPC 的开源模块化 GPU 架构项目。我们把架构契约、C 参考模型、性能实验、RTL 原型和验证计划放在同一个仓库里，让贡献者可以从规格中的一条设计决策一路追到测试和实现边界。

长期愿景很大。我们希望个人工程师、大学实验室和小型硬件团队都能从一颗开放 GPU 开始，验证真实工作负载，制作原型，最终准备出能够交给晶圆厂、封装伙伴或芯片项目评审的可信输入。这个仓库要把这条路做得公开、可复现、可协作。当前项目**还没有**宣称已经流片、完成 PDK 签核或达到产品性能。

## 为什么值得参与

- **先写清架构，再谈实现。** 可观察行为先于模块代码确定。
- **每个判断都配证据。** 模型、否定测试、定向对拍和评审门槛都在仓库里。
- **全栈共用一份契约。** C-model、RTL、编译器、驱动和验证可以围绕相同的 ISA、内存和错误规则协作。
- **不同背景的人都能找到入口。** C/Python、RTL、编译器、验证、封装、板卡和 bring-up 工程师可以在清晰边界内并行贡献。
- **中英文文档同步。** 核心规格和 C-model 指南提供英文与简体中文版本。

## 当前状态

| 领域 | 状态 |
| --- | --- |
| 架构 | `0.2.1-draft`，准备 M0 设计评审 |
| C-model | 已有 device、dispatch、scratchpad、干净缓存租约、MMU、CT-M 和 HBM 映射的 C11 契约 |
| 验证 | 独立 CTest、严格 C11 编译、24 组 CT-M C/Python 定向对拍 |
| 性能 | 基于假设的带宽、容量、分块 GEMM 和短窗口争用研究 |
| 芯片状态 | 尚未完成合格 PDK、物理实现、STA、封装、功耗或晶圆厂签核 |

最后一项是刻意写清楚的。边界越诚实，后续测量和贡献就越有价值。

## 立即运行

```sh
python scripts/ci/check_plan.py

python model/perf/src/budget.py
python model/perf/src/budget.py --pitch-study

cmake -S model/cmodel -B out/cmodel -DCMAKE_BUILD_TYPE=Release
cmake --build out/cmodel --config Release
ctest --test-dir out/cmodel -C Release --output-on-failure

python verification/directed/ctm.py
```

需要 Python 3.10+、PyYAML、CMake 3.20+ 和 C11 编译器。RTL 对拍和通用综合还需要 Icarus Verilog 与 Yosys。API、所有权和模块边界见 [C-model 指南](model/cmodel/README.zh-CN.md)。

## 可以贡献什么

好的第一笔贡献应该小、可测试，并且连接到公开契约。

1. 为已有 C-model 模块补一个否定测试。
2. 实现 LSU 访问合并、直达内存回调或 DMA 完成等预留模块。
3. 为性能模型加入一个工作负载并写清假设。
4. 扩展 CT-M RTL 对拍或加入独立参考实现。
5. 改进编译器、运行时、驱动、FPGA 或板级接口。
6. 用真实工程证据审查内存、一致性、RAS、DFT、封装和功耗假设。

请先阅读[贡献指南](CONTRIBUTING.md)。一个模块只有同时具备公开边界、确定性测试、拒绝输入路径以及中英文同步文档，才算真正完成。

## 目录地图

| 目录 | 职责 |
| --- | --- |
| `arch/` | 参数、ISA 编码、内存映射和 schema |
| `model/cmodel/` | 确定性的架构行为和所有权契约 |
| `model/perf/` | 带宽、容量、争用和工作负载假设 |
| `rtl/` | 计算、内存和互连原型 |
| `verification/` | 定向、形式、协议和独立验证 |
| `software/` | 编译器、驱动、运行时、固件和工具 |
| `hw/`、`flows/`、`silicon/` | 封装、板卡、实现、制造和 bring-up 边界 |
| `third_party/` | 外部工具、IP 来源、版本和许可证清单 |

C-model 不假装自己是周期精确模拟器。架构数值和故障属于参考模型，延迟、仲裁、队列、缓存替换和物理限制属于性能、事务级和 RTL 模型。

## 路线图

- **M0**：冻结可执行架构契约和验收证据。
- **M1–M3**：扩展 G0 kernel 路径、编译器/运行时边界和 FPGA 原型。
- **M4–M7**：校准内存、多 die 链路、RAS、DFT、封装和功耗假设。
- **M8–M10**：只有在输入得到确认后，才进入物理实现、制造测试、bring-up 和产品证据。

里程碑是工程门槛，不是营销承诺。依赖关系和退出条件记录在[开发计划](docs/00-overview.zh-CN.md)里。

## 开源协议

当前仓库的原创文件采用 **Apache License 2.0**。它允许商业使用和修改，要求保留许可证与版权声明，并包含明确的贡献者专利授权。第三方工具、规格、IP 和生成物仍受各自条款约束，加入仓库前必须记录在 `third_party/manifests/`。

详见 [LICENSE](LICENSE) 和 [NOTICE](NOTICE)。这是工程项目，不对芯片行为、性能、非侵权或晶圆厂接收作任何保证。

## 加入建设

如果你关心开放计算、可复现硬件研究，或者想把架构一步步推进到芯片，欢迎用一个具体的判断、测试、工作负载或接口提案开 issue。最有价值的贡献，是让下一次工程决策更容易验证。
