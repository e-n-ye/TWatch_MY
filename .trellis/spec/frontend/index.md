# Deprecated Compatibility Index: frontend

> This project is not organized as a web frontend.

This file exists only because some Trellis helpers still know the legacy
`frontend` label.

## What To Read Instead

- [Firmware Spec Index](../index.md)
- [Shared Firmware Rules](../shared/index.md)
- [App Layer Guide](../app/index.md) for LVGL, display flow, page flow, input mapping
- [BSP Layer Guide](../bsp/index.md) for display and touch hardware boundaries
- [Components Layer Guide](../components/index.md) for reusable domain logic
- [Utils Layer Guide](../utils/index.md) for portable helpers
- [Test Guide](../tests/index.md) for verification

## Pre-Development Checklist

- [ ] Read [Firmware Spec Index](../index.md)
- [ ] Read [Shared Firmware Rules](../shared/index.md)
- [ ] Read [App Layer Guide](../app/index.md)
- [ ] Read the real layer index for any other affected area
- [ ] Read [Firmware Thinking Guides](../guides/index.md) for any non-trivial change

## Rule

Do not create new guidance under `spec/frontend/`.
Use the firmware layer directories instead.
