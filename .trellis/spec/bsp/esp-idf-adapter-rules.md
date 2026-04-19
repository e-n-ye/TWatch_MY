# ESP-IDF Adapter Rules

## Purpose

Keep ESP-IDF specifics contained and visible.

## Rules

- prefer wrapping ESP-IDF driver details in BSP modules
- do not leak raw ESP-IDF handles upward unless necessary
- keep Kconfig, board config, and driver config discoverable
- document any ESP-IDF assumptions that affect timing, stack size, or memory use

## Anti-Patterns

- ESP-IDF driver calls copied across app and component code
- hidden sdkconfig dependencies
- mixing bring-up code with steady-state runtime logic
