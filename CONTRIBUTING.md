# Contributing to ChiTensor G1

<!-- SPDX-License-Identifier: Apache-2.0 -->

[简体中文](CONTRIBUTING.zh-CN.md)

Thank you for helping build an open GPU architecture that can be inspected, tested and improved by other engineers.

## Where to start

- Read the [architecture specification](SPEC.md) and the [C-model design contract](model/cmodel/DESIGN.md).
- Run `python scripts/ci/check_plan.py` and the C-model tests before changing behavior.
- You can [submit an experiment](https://github.com/zcyyds7/chitensor-g1/issues/new?template=workload.yml) without a patch. For a new module, discuss its interface in [Discussions](https://github.com/zcyyds7/chitensor-g1/discussions) first.
- Keep private PDKs, licensed IP, mask data, credentials, signed release artifacts and foundry material out of this repository.

## Two places to start

- **Memory mapping.** Build [hbm_burst](model/cmodel/examples/hbm_burst.c) using the [quick start](README.md). Compare `./hbm_burst 4096 0` and `./hbm_burst 4096 256`. Find a different pitch where moving one stripe changes the busiest stack. Include both outputs and explain the change using the [mapping formula](docs/02-memory.md).
- **RTL verification.** Extend [the CT-M vectors](verification/directed/ctm.py) with a rejected ADD between a valid INIT and STORE. Check that STORE still returns the previous tile in C and RTL. Run `python verification/directed/ctm.py` with Icarus Verilog installed.

## Contribution rules

1. **Start at the contract.** State the observable behavior, ownership and rejected-input behavior before writing code.
2. **Keep modules independent.** Cross-module effects use public interfaces or adapters. Do not reach into another module's private state.
3. **Add evidence with behavior.** Every behavior change needs a deterministic positive test and a negative or boundary test.
4. **Keep the reference honest.** Architectural C-model results must not silently include speculative latency, arbitration or physical assumptions.
5. **Update both languages.** Changes to a governing specification or C-model guide must update the English and Simplified Chinese editions.
6. **Record assumptions.** Performance claims need workload, precision, sparsity, memory traffic, measurement window and hardware assumptions.
7. **Preserve attribution.** Keep SPDX headers, copyright notices and third-party license information intact.

## Pull requests

Please include:

- what changed and why
- the governing contract or decision it changes
- commands and results for the relevant tests
- rejected inputs and boundary cases covered
- any changed assumption, performance number or open question

Small, focused pull requests are easier to review. A directory scaffold, a passing estimate or a green structure check is not by itself evidence that a module is implemented.

## Commit and review style

Use a short imperative subject such as `Add MMU stale-generation rejection`. Review comments should focus on correctness, evidence, ownership and maintainability. If a design is still a proposal, label it as a proposal in the document and issue.

## License of contributions

Unless you state otherwise in writing, contributions intentionally submitted for inclusion in this repository are licensed under the Apache License, Version 2.0, consistent with the repository's `LICENSE` file.
