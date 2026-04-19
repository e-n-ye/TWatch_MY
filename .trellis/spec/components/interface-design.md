# Component Interface Design

## Goal

Make component APIs easy to read, test, and evolve.

## Preferred API Shape

A component header should make four things obvious:

- what state it owns
- what dependencies it needs
- what inputs it accepts
- what outputs or events it produces

## Construction And Lifetime

Prefer one of these shapes:

- explicit `Init(...)` plus `Update(...)` or `Process(...)`
- constructor-based dependency injection plus explicit start or update methods

Choose the simpler shape that matches the lifetime model.

## Dependency Rules

- depend on `bsp` interfaces or narrow wrappers, not raw chip headers
- depend on `utils` for reusable pure logic
- do not depend directly on app display flow
- if app callbacks are required, keep them narrow and explicit

## State Rules

- keep state owned by the component private by default
- expose snapshots, results, or read-only queries instead of writable internals
- if a component has modes or states, define them as explicit enums

## Header Content

Keep public headers focused on:

- public types
- public enums
- public result codes
- public methods or function declarations

Keep these out of public headers unless necessary:

- unrelated helpers
- private retry machinery
- board pin definitions
- internal buffering details

## Naming

Prefer names that describe domain meaning:

- `MotionController`
- `BatteryService`
- `HeartRateProcessor`

Avoid names that expose temporary implementation style, such as `DataThing` or `Worker2`.

## Anti-Patterns

- component headers that expose half the internal state for convenience
- component APIs that return success but require reading globals for data
- one component owning unrelated device policy and UI policy together
