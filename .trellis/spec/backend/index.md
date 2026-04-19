# Deprecated Compatibility Index: backend

> This project is not organized as a web backend.

This file exists only because some Trellis helpers still know the legacy
`backend` label.

## What To Read Instead

- [Firmware Spec Index](../index.md)
- [Shared Firmware Rules](../shared/index.md)
- [App Layer Guide](../app/index.md) for orchestration, messages, power, display
- [BSP Layer Guide](../bsp/index.md) for drivers, buses, interrupts
- [Components Layer Guide](../components/index.md) for domain modules
- [Utils Layer Guide](../utils/index.md) for portable logic
- [Test Guide](../tests/index.md) for verification

## Pre-Development Checklist

- [ ] Read [Firmware Spec Index](../index.md)
- [ ] Read [Shared Firmware Rules](../shared/index.md)
- [ ] Read the real layer index that matches the files you will modify
- [ ] Read [Firmware Thinking Guides](../guides/index.md) for any non-trivial change

## Rule

Do not create new guidance under `spec/backend/`.
Use the firmware layer directories instead.
