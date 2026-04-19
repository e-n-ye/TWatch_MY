# Shared Firmware Rules

> Cross-cutting rules that apply to every firmware layer.

## Overview

Read these files before editing any production code:

- [Architecture Principles](./architecture-principles.md)
- [Language Profile](./language-profile.md)
- [Memory And Concurrency](./memory-concurrency.md)
- [Quality Gates](./quality-gates.md)

## Pre-Development Checklist

- [ ] Read [Architecture Principles](./architecture-principles.md)
- [ ] Read [Language Profile](./language-profile.md)
- [ ] Read [Memory And Concurrency](./memory-concurrency.md)
- [ ] Read [Quality Gates](./quality-gates.md)
- [ ] Read the index for each layer you will modify
- [ ] Read [Guides Index](../guides/index.md) for any cross-layer or non-trivial change

## Scope

This layer defines:

- allowed C++ subset
- naming and ownership expectations
- blocking and concurrency rules
- logging and verification expectations

Project-specific rules in `app/`, `bsp/`, `components/`, `utils/`, and `tests/`
must not contradict this layer.
