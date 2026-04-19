# Utils Interface Design

## Goal

Keep utility interfaces minimal, portable, and stable.

## Preferred Shape

Utils should prefer plain, unsurprising interfaces:

- plain functions
- small structs
- explicit input and output buffers
- explicit state objects when state is required

## State Handling

When state is needed, prefer caller-owned state:

- `button_core_t`
- `ringbuffer_t`
- `filter_state_t`

This keeps ownership obvious and host tests simple.

## Header Rules

Public utility headers should contain:

- one module's public types
- one module's function declarations
- constants that belong to that module's contract

Do not leak:

- RTOS dependencies
- board dependencies
- hidden global singletons

## Naming

Prefer stable, descriptive names:

- `button_core_update`
- `ringbuffer_push`
- `filter_lowpass_apply`

If using C++, prefer similarly plain names without unnecessary class hierarchy.

## Error And Result Style

- return values should clearly communicate success, failure, or produced data
- avoid interfaces that require out-of-band globals to inspect results
- if an operation can fail, define that in the contract instead of assuming it cannot

## Anti-Patterns

- generic helpers that quietly depend on task timing or ISR context
- utility APIs that hide ownership or allocation
- utility headers that become dumping grounds for unrelated macros
