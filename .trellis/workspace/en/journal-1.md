# Journal - en (Part 1)

> AI development session journal
> Started: 2026-04-19

---



## Session 1: LVGL Touch UI And Edge Swipe Feedback

**Date**: 2026-04-19
**Task**: LVGL Touch UI And Edge Swipe Feedback
**Branch**: `master`

### Summary

(Add summary)

### Main Changes

| Area | Description |
|------|-------------|
| Display | Brought up LVGL-backed watchface and power menu placeholders on ST7789 display path |
| Touch | Added FT6X36 dedicated touch BSP on GPIO 39/40 and connected IRQ-driven touch flow into DisplayTask |
| Input UX | Implemented left-edge swipe-back session handling, release-time commit logic, and drag feedback visuals to avoid accidental destructive taps |
| Events | Added explicit `UiAction` routing including `NavigateBack` from DisplayTask back into SystemTask |
| Specs | Updated app and BSP code-spec docs for touch bus ownership, touch/UI event contracts, edge-swipe behavior, and LVGL drag feedback |

**Validation**:
- `idf.py build` passed on Windows ESP-IDF environment after touch/UI integration and after gesture-feedback refinement.
- Human hardware testing confirmed PMU button flow, power menu taps, improved edge-swipe back feel, and visual drag feedback direction.

**Updated Files**:
- `main/app/include/app_display.h`
- `main/app/include/app_events.h`
- `main/app/src/app_display.cpp`
- `main/app/src/app_system.cpp`
- `main/app/src/app_system_task.cpp`
- `main/bsp/include/bsp_touch.h`
- `main/bsp/src/bsp_touch.cpp`
- `main/CMakeLists.txt`
- `.trellis/spec/app/message-event-contracts.md`
- `.trellis/spec/app/display-flow.md`
- `.trellis/spec/app/lvgl-integration.md`
- `.trellis/spec/bsp/bus-gatekeeper.md`


### Git Commits

| Hash | Message |
|------|---------|
| `7e96c50` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 2: PMU baseline and real power execution

**Date**: 2026-04-20
**Task**: PMU baseline and real power execution
**Branch**: `master`

### Summary

(Add summary)

### Main Changes

| Area | Description |
|------|-------------|
| PMU baseline | Added AXP2101 PMU fact model, periodic sync, IRQ decoding, battery/VBUS/charging logging, and stable watchface power summary wiring. |
| PMU bring-up | Disabled TS-pin measurement for T-Watch S3, added battery/VBUS voltage reads, and refined app-owned battery presence heuristics for USB hot-plug behavior. |
| Power execution | Replaced power-menu placeholders with real `Restart` via `esp_restart()` and real `Power Off` via `bsp_pmu::pmu_shutdown()`. |
| Hardware validation | Verified PMU fact updates on-device, verified restart path, verified PMU shutdown path, and confirmed long-press boot recovery after shutdown. |

**Completed Tasks**:
- `04-20-pmu-basic-state-management`
- `04-20-power-off-restart-execution`

**Key Files**:
- `main/app/src/app_system_task.cpp`
- `main/app/src/app_display.cpp`
- `main/bsp/src/bsp_pmu.cpp`
- `.trellis/spec/app/message-event-contracts.md`
- `.trellis/spec/app/power-lifecycle.md`
- `.trellis/spec/bsp/driver-boundaries.md`


### Git Commits

| Hash | Message |
|------|---------|
| `5f6c24b` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 3: RTC Read/Write Wiring And Manual Time-Set Validation

**Date**: 2026-04-20
**Task**: RTC Read/Write Wiring And Manual Time-Set Validation
**Branch**: `master`

### Summary

(Add summary)

### Main Changes

## Summary

Completed the RTC milestone for T-Watch S3 with both read-path wiring and manual write-path validation.

| Area | Outcome |
|------|---------|
| BSP RTC | Added PCF8563 init/read/write support through the existing I2C gatekeeper |
| SystemTask | Added 1Hz RTC polling, app-owned RTC cache, display summary publishing, and RTC set request handling |
| DisplayTask | Added watchface time updates and a minimal Settings screen for manual time editing |
| Validation | Human verified save -> write -> readback -> watchface refresh flow on device |

## Human-Tested Results

- RTC periodic refresh was confirmed on serial logs and on the watchface.
- Manual set flow was confirmed end to end.
- Representative successful log sequence:
  - `rtc set requested: reason=rtc_set_requested value=2026-04-20 22:53`
  - `bsp_rtc: rtc write: 2026-04-20 22:53:00 weekday=1`
  - `app_system: rtc set applied: reason=rtc_set_requested value=2026-04-20 22:53:00`
  - `return to watchface: reason=rtc_set_requested`

## Follow-up Notes

- The time-set page still needs stronger visual feedback for the currently selected field.
- The edited date/time content is too crowded by the control buttons and should be laid out more clearly in the next session.
- Parent task `next-bsp-hardware-driver-milestone` remains active for the next hardware-driver wave.


### Git Commits

| Hash | Message |
|------|---------|
| `d977f93` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete
