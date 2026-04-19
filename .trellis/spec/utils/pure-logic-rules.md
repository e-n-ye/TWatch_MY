# Pure Logic Rules

## Hard Rule

`utils` must not depend on:

- raw board headers
- ESP-IDF peripheral drivers
- pin definitions
- ISR entry points

## Preferred Properties

- deterministic
- side-effect-light
- easy to test on host
- clear input/output contracts

## Anti-Patterns

- hidden singleton state
- hardware time assumptions baked into generic helpers
- functions that require RTOS primitives when simple data flow would do
