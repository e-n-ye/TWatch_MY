# ISR Routing

## Principle

Interrupts should enter the system through centralized routing points.

## Rules

- keep ISR handlers minimal
- collect facts, timestamp if needed, then wake or notify a task
- centralize ISR entry points by subsystem or board role
- use `FromISR` APIs only

## Ownership Boundary

ISR code belongs to BSP-facing entry points.
App policy begins only after the ISR has handed off a fact to task context.

## Allowed Work In ISR Context

- read or clear the minimum hardware status needed to preserve the event
- set a flag, event bit, notification, or queue item
- capture a timestamp or edge direction if that fact is needed later
- request a context switch with the proper RTOS macro

## Forbidden Work In ISR Context

- bus reads or writes beyond the minimum mandatory acknowledge sequence
- LVGL calls
- parsing or policy decisions
- power-state orchestration
- logging that is not explicitly ISR-safe

## Recommended Routing Shape

1. Central ISR entry point in BSP
2. Convert raw edge or interrupt cause into a compact fact
3. Send that fact to one task-owned consumer
4. Let app or component code interpret meaning in task context

## Naming Guidance

- ISR-facing names should describe hardware facts
- task-facing events should describe system facts

Examples:

- ISR fact: `TouchIrqAsserted`
- task event: `OnTouchInterrupt`
- app event: `TouchSampleReady`

Avoid names that jump directly to product meaning inside BSP, such as
`WakeToHomeScreen`.

## File Organization

- keep centralized ISR entry points in obvious BSP files
- do not scatter duplicate weak handler overrides across drivers
- if multiple peripherals share one IRQ line or callback family, route through one file
  before dispatching to per-device helpers

## Review Checklist

- [ ] Is the ISR doing only minimal work?
- [ ] Is the hand-off using ISR-safe primitives?
- [ ] Is product behavior deferred to task context?
- [ ] Is there one obvious place to inspect interrupt routing?

## Anti-Patterns

- business logic inside the ISR
- long bus transactions inside the ISR
- duplicated interrupt handlers scattered across unrelated files
- ISR code that wakes multiple peers because ownership is unclear
