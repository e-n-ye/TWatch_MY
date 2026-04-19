# Firmware Thinking Guides

> Purpose: expand thinking before non-trivial firmware changes.

## Available Guides

| Guide | Purpose | When to Use |
|-------|---------|-------------|
| [Cross-Layer Thinking Guide](./cross-layer-thinking-guide.md) | Think through contracts across app, components, BSP, and tests | Changes that cross 3+ layers |
| [Code Reuse Thinking Guide](./code-reuse-thinking-guide.md) | Avoid duplicated helpers, constants, and patterns | New helper, constant, or repeated code |
| [Non-Blocking RTOS Guide](./non-blocking-rtos-guide.md) | Guard responsiveness and event-driven design | Tasks, timers, queues, wake/sleep, interrupts |

## Quick Triggers

- touching `app` + `bsp` + `components` in one change
- changing queue payloads or event enums
- adding shared bus access
- adding timers, waits, or retry loops
- extracting a new common helper or constant

## Working Rule

Read the relevant guide before coding whenever a change feels architectural,
cross-layer, or timing-sensitive.
