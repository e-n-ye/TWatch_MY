# Driver Boundaries

## Principle

`bsp` talks to hardware. It does not decide product behavior.

## Rules

- expose narrow APIs that describe capability, not app meaning
- hide pins, raw handles, and chip quirks behind BSP modules
- keep initialization order explicit
- document any required sequencing or timing assumptions

## Good Examples

- `BacklightSet(level)`
- `TouchRead(sample)`
- `RtcGetTime()`
- `AccelRead(values)`

## Bad Examples

- `WakeToNotificationsScreen()`
- `StartWorkoutBecauseButtonPressed()`
- any driver API that embeds app policy
