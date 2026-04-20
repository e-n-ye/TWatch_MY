# Bootstrap Firmware Guidelines For T-Watch S3 Plus

## Goal

Define the architecture baseline and Trellis spec layout for a pure embedded firmware project built on ESP-IDF for TTGO T-Watch S3 Plus. The new project should preserve the maintainability, readability, state-machine-driven flow, and hard layer boundaries described in `STM32_TRY.md`, while learning from InfiniTime's modular C++ architecture without inheriting unsuitable Web-style frontend/backend assumptions.

## What I Already Know

- The project is a pure MCU firmware project, not a web project.
- The firmware will be rebuilt from an ESP-IDF empty project in `TWatch_MY/`.
- The user's preferred architectural baseline is the "four-and-a-half layer" model:
  `App / BSP / Utils / Components / StateMachine`.
- Existing architectural rules from `STM32_TRY.md` are strict and should survive the rewrite:
  zero blocking, bus gatekeeper, centralized ISR routing, hardware/business decoupling.
- `StateMachine/` is treated as generated logic and should remain a protected boundary.
- `InfiniTime-main/` is the main positive reference for modularity, task separation, controller/driver split, and LVGL encapsulation.
- `TTGO_TWatch_Library-t-watch-s3/` is a hardware reference source, but its top-level `LilyGoLib` design is monolithic and should not define the new architecture by itself.
- The user is very experienced with STM32 + Keil + pure C, but not yet comfortable with ESP-IDF or embedded C++.
- Current Trellis bootstrap templates still assume `frontend/backend`, which conflicts with this firmware project's real structure.
- The user accepted `restricted embedded C++` as the main project language direction.
- The user is unsure whether generated business state machines are still worth using in this watch project, and suspects direct handwritten control flow may be better.

## Assumptions (Temporary)

- The first deliverable is architecture guidance and spec planning, not immediate feature implementation.
- We should bias toward low cognitive load and high maintainability over "clever" abstraction.
- We can define project-specific spec categories under `.trellis/spec/` and should not keep misleading frontend/backend names.
- C++ is only valuable if it stays within a disciplined embedded subset and does not introduce dynamic-polymorphism-heavy or template-heavy complexity by default.
- Generated state machines should only exist if they reduce complexity more than they add process/tooling cost.

## Open Questions

- None for the baseline architecture direction.

## Requirements (Evolving)

- Produce a recommendation for language strategy with clear trade-offs and migration cost.
- Produce a recommended `.trellis/spec/` directory model tailored for firmware architecture.
- Produce a recommendation for handwritten vs generated state-machine usage.
- Keep all architecture guidance aligned with zero-blocking RTOS design.
- Preserve strict separation between board drivers, reusable software logic, and app/state orchestration.
- Make the resulting conventions practical for a developer transitioning from STM32 C into ESP-IDF.
- Keep LVGL, display flow, and input-to-screen orchestration inside `app/` instead of creating a top-level `display/` spec category.

## Acceptance Criteria (Evolving)

- [x] Language decision options are compared in terms of maintainability, learning curve, debugging, and reuse.
- [x] A recommended default direction is chosen and justified.
- [x] State-machine generation is positioned with clear "use / avoid" boundaries.
- [x] A firmware-specific `.trellis/spec/` layout is proposed without frontend/backend terminology.
- [x] Layer boundaries and ownership rules are explicit enough to drive later spec writing.

## Definition of Done

- Architecture direction is documented.
- Trellis spec layout is agreed.
- Initial guidance is concrete enough to generate guideline files next.
- The baseline spec tree can be created without further architecture decisions.

## Out of Scope (Explicit)

- Full implementation of watch features.
- Immediate migration of all board drivers.
- Detailed LVGL widget/screen design rules.
- Final API contracts for every subsystem.
- Mandatory generated state-machine workflow in V1.

## Technical Notes

- Current project is an ESP-IDF skeleton with `main/main.c` and minimal CMake wiring.
- Existing Trellis spec tree is still generic:
  `.trellis/spec/backend/`, `.trellis/spec/frontend/`, `.trellis/spec/guides/`.
- Key reference inputs inspected:
  - `D:\MY_Desk\esp32\Twatch\STM32_TRY.md`
  - `D:\MY_Desk\esp32\Twatch\InfiniTime-main\doc\coding-convention.md`
  - `D:\MY_Desk\esp32\Twatch\InfiniTime-main\src\systemtask\SystemTask.h`
  - `D:\MY_Desk\esp32\Twatch\InfiniTime-main\src\systemtask\Messages.h`
  - `D:\MY_Desk\esp32\Twatch\InfiniTime-main\src\drivers\TwiMaster.h`
  - `D:\MY_Desk\esp32\Twatch\TTGO_TWatch_Library-t-watch-s3\src\LilyGoLib.h`
  - `D:\MY_Desk\esp32\Twatch\TTGO_TWatch_Library-t-watch-s3\src\LV_Helper.h`

## Research Notes

### What similar references suggest

- `InfiniTime` uses many narrow classes, strong naming, composition via constructor injection, and message/task boundaries.
- `InfiniTime` does use modern C++ features, but large parts of its value come from module boundaries and ownership clarity, not from advanced metaprogramming.
- `LilyGoLib` exposes a convenient board-support surface, but it mixes many device roles into one large object and would be risky as a direct architecture template.
- `InfiniTime` is not driven by one generated global state machine. It mixes:
  - handwritten local state machines for compact interaction logic, such as `buttonhandler/ButtonHandler.cpp`
  - message-queue-driven orchestration with explicit branching in `systemtask/SystemTask.cpp`
  - object ownership and task boundaries rather than a single "business brain" generator

### Constraints from this project

- Firmware reliability and traceability matter more than language novelty.
- The user needs an approach that remains debuggable under ESP-IDF and understandable during the transition from C to C++ if chosen.
- The architecture should work whether screens are handwritten LVGL or coordinated by state machine actions.

## Decision (ADR-lite)

**Context**: The project needed a primary implementation language that can preserve strong modularity without overwhelming a developer transitioning from STM32 C.

**Decision**: Use restricted embedded C++ as the default language profile, while preserving C compatibility where it adds value, especially for generated code or portable low-level logic.

**Consequences**:

- Gains cleaner module boundaries, constructor-based dependency wiring, scoped enums, and better type safety.
- Avoids forcing the entire architecture into hand-rolled C pseudo-OOP.
- Requires strict guardrails: no exceptions, no RTTI, no heavy template style, no casual heap usage.
- Keeps room for either handwritten or generated state-machine modules later.

## Decision (ADR-lite) - State Orchestration

**Context**: The architecture needed a default position on whether to use generated business state machines or handwritten orchestration in V1.

**Decision**: V1 uses handwritten orchestration by default. Generated state machines are not part of the baseline architecture and are only an optional future tool for unusually complex flows.

**Consequences**:

- Reduces tooling, debugging, and onboarding complexity during the ESP-IDF + embedded C++ transition.
- Keeps the first system architecture focused on task boundaries, messages, lifecycle rules, and module contracts.
- Preserves local handwritten state machines where they are naturally small and readable.
- Repositions `StateMachine` from a mandatory core layer to an optional technique that must justify itself case by case.

## Decision (ADR-lite) - Display Placement

**Context**: The spec tree needed a clear home for LVGL, screen flow, and input-to-UI orchestration rules.

**Decision**: Display and LVGL conventions live under `app/`, not in a separate top-level `display/` spec area.

**Consequences**:

- Keeps the architecture simpler and closer to the reality of a single firmware application.
- Treats screen flow, wake/display lifecycle, and input translation as application orchestration concerns.
- Avoids reintroducing web-style mental models through an unnecessary UI subsystem split.
- Leaves room to split a future `display/` spec area only if app-side UI rules become too large.

## Technical Approach

The agreed baseline is:

- Language: restricted embedded C++
- Orchestration: handwritten event/message-driven control flow
- State-machine generation: optional future technique, not part of the V1 baseline
- LVGL and page flow: part of `app/`
- Architecture spine: `app / bsp / components / utils`, with state-machine code only as an optional implementation technique

Recommended initial spec tree:

- `shared/`
  cross-cutting rules such as language profile, naming, memory, concurrency, logging, and quality gates
- `app/`
  task model, message/event contracts, display flow, LVGL integration, power lifecycle, app orchestration rules
- `bsp/`
  driver boundaries, ISR routing, bus gatekeeper rules, board config, ESP-IDF adapter boundaries
- `components/`
  component contracts, data flow, local state handling, component testing
- `utils/`
  pure logic portability, host-testability, forbidden hardware coupling
- `tests/`
  unit tests, hardware tests, stubs/fakes, acceptance test shape
- `guides/`
  cross-layer firmware thinking, non-blocking RTOS guide, reuse guide
