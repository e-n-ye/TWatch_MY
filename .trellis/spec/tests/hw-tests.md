# Hardware Tests

## Scope

Hardware tests prove:

- pin and bus wiring assumptions
- sensor and device bring-up
- interrupt routing
- display and touch integration
- timing-sensitive behavior that host tests cannot validate

## Rules

- keep each hardware test narrow and observable
- make pass/fail criteria explicit
- prefer reusable board diagnostics over one-off ad hoc checks

## Recommended Directory Shape

Use `Tests/HW_Tests/` for board-resident verification.

Suggested grouping:

- `Tests/HW_Tests/bsp/`
- `Tests/HW_Tests/components/`
- `Tests/HW_Tests/app_scenarios/`

## Naming

Prefer explicit `Test_*` naming for board-triggered diagnostics.

Examples:

- `Test_I2C_Ping()`
- `Test_Display_Flush()`
- `Test_Touch_Interrupt()`
- `Test_Backlight_Sweep()`
- `Test_Sleep_Wake_Button()`

## Typical Shapes

- sensor ping or probe
- display fill or flush smoke test
- touch interrupt test
- backlight sweep
- charging state change verification

## Pass And Fail Rules

Each hardware test should say:

- what the operator should do
- what visible or logged result means pass
- what timeout or error code means fail

## Anti-Patterns

- tests that require reading the source code to know success criteria
- tests that mix many subsystems and fail without localization
- bring-up code that exists only in `main` and cannot be rerun as a test
