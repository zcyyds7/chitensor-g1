# Security policy

<!-- SPDX-License-Identifier: Apache-2.0 -->

[简体中文](SECURITY.zh-CN.md)

## Scope

This repository contains an architecture proposal, reference models and prototypes. It is not a production GPU firmware or a security boundary. Reports about memory isolation, stale generations, privilege checks, fault propagation or credential exposure are still valuable because they can affect the design contract.

## Reporting a vulnerability

Please use GitHub's private vulnerability reporting for this repository when it is enabled. If it is unavailable, open a minimal public issue without credentials, exploit details or private data and write `security report` in the title so maintainers can move it to a private channel.

Never commit tokens, passwords, private keys, PDK files, licensed IP, mask databases or signed release artifacts. If a credential was exposed, revoke it first and then report the incident.

## What to include

- affected path and revision
- impact and assumptions
- a minimal reproduction that contains no secret material
- a proposed fix or test, if you have one

We will acknowledge a useful report, reproduce it, and document the resolution or accepted design risk.
