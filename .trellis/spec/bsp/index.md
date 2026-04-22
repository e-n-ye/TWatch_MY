# BSP Layer Guide

> Rules for board support and hardware-facing code.

## Overview

`bsp` is the hardware abstraction layer for this firmware.

It owns:

- device driver wrappers
- board pin and power configuration
- bus arbitration
- interrupt routing entry points
- thin ESP-IDF integration details

Relevant docs in this layer:

- [Directory Structure](./directory-structure.md)
- [Driver Boundaries](./driver-boundaries.md)
- [BMA423 Motion Driver](./motion-driver.md)
- [DRV2605 Haptics Driver](./haptics-driver.md)
- [Bus Gatekeeper](./bus-gatekeeper.md)
- [ISR Routing](./isr-routing.md)
- [ESP-IDF Adapter Rules](./esp-idf-adapter-rules.md)
- [Windows Flash And Monitor Workflow](./windows-flash-monitor.md)

## Pre-Development Checklist

- [ ] Read [Directory Structure](./directory-structure.md) when creating or reorganizing BSP modules
- [ ] Read [Driver Boundaries](./driver-boundaries.md)
- [ ] Read [Bus Gatekeeper](./bus-gatekeeper.md) when touching shared bus access
- [ ] Read [ISR Routing](./isr-routing.md) when touching interrupts
- [ ] Read [ESP-IDF Adapter Rules](./esp-idf-adapter-rules.md) when adding low-level integration
- [ ] Read [Windows Flash And Monitor Workflow](./windows-flash-monitor.md) when building, flashing, or validating boot logs on Windows
- [ ] Read [Guides Index](../guides/index.md) for cross-layer changes

## BSP Ownership

`bsp` should expose clean capabilities upward and keep board details local.
It must not contain application policy.
