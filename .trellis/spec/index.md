# Firmware Spec Index

> Project-wide development guidance for the T-Watch S3 Plus firmware.

## Purpose

This project is a pure embedded firmware codebase built on ESP-IDF.
Do not classify work using web-style `frontend` / `backend` mental models.

The primary architecture is:

- `app` - task orchestration, message flow, display flow, power lifecycle
- `bsp` - board support, driver boundaries, ISR routing, bus access
- `components` - reusable domain modules built on `bsp` and `utils`
- `utils` - hardware-independent logic that should stay portable and host-testable
- `tests` - unit and hardware verification rules
- `shared` - cross-cutting language, style, concurrency, and quality rules
- `guides` - thinking aids used before cross-layer or risky changes

## Read Order

Always read in this order before implementation:

1. `shared/index.md`
2. The layer index you are about to modify
3. `guides/index.md`

For cross-layer work, read all affected layer indexes before coding.

## Layer Indexes

| Layer | Purpose |
|-------|---------|
| [shared](./shared/index.md) | Cross-cutting engineering rules |
| [app](./app/index.md) | App tasks, messages, LVGL integration, orchestration |
| [bsp](./bsp/index.md) | Drivers, interrupts, board integration, bus arbitration |
| [components](./components/index.md) | Domain modules and reusable logic above BSP |
| [utils](./utils/index.md) | Portable pure-logic utilities |
| [tests](./tests/index.md) | Unit/HW tests and doubles |
| [guides](./guides/index.md) | Firmware thinking guides |

## Compatibility Note

Legacy Trellis helpers may still mention `frontend` and `backend`.
In this project, treat them as compatibility entry points only.
The real source of truth is this firmware spec tree.
