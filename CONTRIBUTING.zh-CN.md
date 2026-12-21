# 参与 ChiTensor G1

<!-- SPDX-License-Identifier: Apache-2.0 -->

[English](CONTRIBUTING.md)

感谢你帮助建设一个能够被检查、测试和持续改进的开源 GPU 架构。

## 从哪里开始

- 阅读[架构规格](SPEC.zh-CN.md)和 [C-model 设计契约](model/cmodel/DESIGN.zh-CN.md)。
- 修改行为前先运行 `python scripts/ci/check_plan.py` 和 C-model 测试。
- 无需修改代码也可以[提交实验记录](https://github.com/zcyyds7/chitensor-g1/issues/new?template=workload.yml)。计划开发新模块时，请先在[讨论区](https://github.com/zcyyds7/chitensor-g1/discussions)说明接口设计。
- 私有 PDK、授权 IP、掩膜数据、凭据、签名发布物和晶圆厂资料不要放进本仓库。

## 两个适合入手的实验

- **内存映射。** 按照[首页步骤](README.zh-CN.md)编译 [hbm_burst](model/cmodel/examples/hbm_burst.c)，比较 `./hbm_burst 4096 0` 与 `./hbm_burst 4096 256` 的输出。再找一种行距，使起始地址移动一个条带后，收到最多请求的 HBM 换成另一堆。附上两次结果，并用[映射公式](docs/02-memory.zh-CN.md)解释原因。
- **RTL 验证。** 在 [CT-M 测试程序](verification/directed/ctm.py)中，向一组合法的 INIT 和 STORE 之间插入一条会被拒绝的 ADD，确认 C 模型和 RTL 写回的矩阵仍与 INIT 的结果一致。安装 Icarus Verilog 后运行 `python verification/directed/ctm.py`。

## 贡献规则

1. **从契约开始。** 先写清可观察行为、所有权和拒绝输入时的行为，再写代码。
2. **保持模块独立。** 模块之间通过公开接口或适配器交互，不读取其他模块的私有状态。
3. **行为和证据一起提交。** 每个行为变化都需要确定性的正向测试和否定或边界测试。
4. **保持参考模型诚实。** 架构 C-model 不能悄悄混入推测的延迟、仲裁或物理假设。
5. **同步两种语言。** 规格或 C-model 指南变化时，同时更新英文和简体中文版本。
6. **记录假设。** 性能数字需要列出工作负载、精度、稀疏性、内存流量、测量窗口和硬件假设。
7. **保留署名。** 保留 SPDX 头、版权声明和第三方许可证信息。

## Pull Request

请写清楚改了什么、为什么改、影响哪个契约、运行了哪些命令、覆盖了哪些拒绝输入和边界情况，以及哪些假设或未决问题发生了变化。小而聚焦的 PR 更容易审查。

仅有目录骨架、通过的估算或绿色结构检查，都不能证明模块已经实现。

## 提交与审查风格

使用简短的祈使式主题，例如 `Add MMU stale-generation rejection`。审查意见应聚焦正确性、证据、所有权和可维护性。如果设计仍是提案，请在文档和 issue 中明确标注。

## 贡献的许可证

除非你另行书面声明，主动提交到本仓库的贡献均按 Apache License 2.0 授权，与仓库的 `LICENSE` 一致。
