# BSP Directory Structure

## Goal

Keep board-facing code discoverable and separated by responsibility.

## Recommended Shape

For ESP-IDF components or source groups, keep BSP files grouped by role:

```text
bsp/
  include/
    bsp_board.h
    bsp_display.h
    bsp_touch.h
    bsp_bus_i2c.h
    bsp_bus_spi.h
    bsp_power.h
    bsp_isr.h
  src/
    bsp_board.c
    bsp_display.c
    bsp_touch.c
    bsp_bus_i2c.c
    bsp_bus_spi.c
    bsp_power.c
    bsp_isr.c
  ports/
    esp_idf/
```

The exact folder split may vary with ESP-IDF component structure, but the role
boundaries should stay obvious.

## Naming Rules

- use the `bsp_` prefix for public BSP modules
- one file should represent one hardware role or one tightly related cluster
- names should describe capability, not app behavior

Examples:

- `bsp_backlight`
- `bsp_touch`
- `bsp_pmu`
- `bsp_bus_i2c`
- `bsp_isr`

## Header Rules

- public headers expose capabilities and result types
- private chip quirks stay in source files or private headers
- if a driver is board-specific and not reusable, keep that obvious in the name or path

## Separation Rules

- board-wide pin maps and static configuration should live in one obvious BSP-owned place
- ISR routing should not be mixed into unrelated device modules unless the hardware forces it
- bus ownership files should stay separate from device-specific feature wrappers

## Anti-Patterns

- one giant `bsp.c` file with unrelated peripherals
- device wrappers mixed with app policy helpers
- raw pin macros duplicated across multiple BSP files
