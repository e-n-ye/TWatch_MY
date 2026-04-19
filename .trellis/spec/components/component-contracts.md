# Component Contracts

## Principle

Each component should have a clear contract:

- inputs
- outputs
- owned state
- dependencies

## Rules

- keep public APIs narrow
- keep hardware access behind `bsp`
- keep pure calculations isolated enough for host testing when practical
- prefer explicit update, poll, or process methods over hidden side effects

## Local State

Small handwritten state machines are acceptable in components when they stay
compact and readable.

Generated state machines are not the default choice in V1.

## Anti-Patterns

- components reaching into unrelated global modules
- components making UI decisions
- components owning board pin or ISR policy
