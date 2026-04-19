# Architecture Principles

## Core Structure

The firmware is organized around these layers:

- `app`
- `bsp`
- `components`
- `utils`
- `tests`

Generated state-machine code is optional and is not part of the V1 baseline.

## Hard Boundaries

- `app` may depend on `bsp`, `components`, and `utils`
- `components` may depend on `bsp` and `utils`
- `bsp` may depend on ESP-IDF, chip drivers, and RTOS primitives
- `utils` must not depend on hardware headers, ESP-IDF drivers, or board config

## System Rules

- Prefer message-driven orchestration over direct cross-task control
- Keep ISR code minimal; route work to tasks
- Use one explicit owner for each hardware bus
- Keep power-state transitions explicit and reviewable
- Keep LVGL/display flow in `app`, not in `bsp`

## Anti-Patterns

- Business rules inside `bsp`
- HAL/driver calls from `utils`
- Hidden cross-layer callbacks that bypass app-level contracts
- Blocking waits in task code when event-driven flow is possible
