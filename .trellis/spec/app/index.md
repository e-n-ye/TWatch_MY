# App Layer Guide

> Rules for the orchestration layer of the firmware.

## Overview

`app` owns system flow:

- task creation and task responsibilities
- message and event routing
- wake/sleep and power lifecycle orchestration
- LVGL/display flow
- mapping hardware facts into product behavior

## Pre-Development Checklist

- [ ] Read [Task Model](./task-model.md)
- [ ] Read [Message And Event Contracts](./message-event-contracts.md)
- [ ] Read [Display Flow](./display-flow.md) if screens, touch, buttons, or LVGL are involved
- [ ] Read [Power Lifecycle](./power-lifecycle.md) if wake, sleep, charging, or display idle states are involved
- [ ] Read [LVGL Integration](./lvgl-integration.md) if touching LVGL setup or display tasking
- [ ] Read [Guides Index](../guides/index.md) for cross-layer changes

## App Ownership

`app` decides:

- what tasks exist
- which events are relevant to product behavior
- when the display wakes or sleeps
- how button, touch, and sensor events become app actions

`app` must not become a dump for low-level driver code.
