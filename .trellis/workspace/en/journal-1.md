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


## Session 4: RTC Settings UI Polish And Display Architecture Reorganization

**Date**: 2026-04-21
**Task**: RTC Settings UI Polish And Display Architecture Reorganization
**Branch**: `master`

### Summary

Completed the RTC settings UI polish, display architecture split, and display facade rename with successful on-device regression verification.

### Main Changes

| Area | Description |
|------|-------------|
| RTC settings UI | Reworked the RTC settings page to use tap-to-open popup roller editors, keep only Save/Cancel actions, improve spacing, and block edge-back while the picker modal is open. |
| Display architecture | Split the old monolithic display implementation into `DisplayApp`, `ScreenManager`, `Screen`, per-screen classes, and a reusable edge-back gesture module while preserving the verified runtime behavior. |
| Display contract | Extracted display-facing contracts and reduced UI-to-system coupling to explicit `UiActionRequested` and `RtcSetRequested` message paths. |
| Naming cleanup | Replaced the legacy `app_display_*` facade with `twatch::app::display` facade functions and unified display-internal API naming to snake_case. |
| Validation | Verified with repeated ESP-IDF builds plus human on-device testing covering watchface, power menu, settings popup interaction, RTC save/cancel flow, and shared edge-swipe feedback. |

**Completed Tasks**:
- `04-21-display-architecture-reorganization`
- `04-21-rtc-settings-ui-polish`

**Key Files**:
- `main/app/include/display/display_contracts.h`
- `main/app/include/display/display_facade.h`
- `main/app/include/display/display_app.h`
- `main/app/include/display/screen.h`
- `main/app/include/display/screen_manager.h`
- `main/app/include/display/gestures/edge_back_gesture.h`
- `main/app/include/display/screens/settings_screen.h`
- `main/app/src/display/display_app.cpp`
- `main/app/src/display/display_facade.cpp`
- `main/app/src/display/screen_manager.cpp`
- `main/app/src/display/gestures/edge_back_gesture.cpp`
- `main/app/src/display/screens/watchface_screen.cpp`
- `main/app/src/display/screens/power_menu_screen.cpp`
- `main/app/src/display/screens/settings_screen.cpp`
- `main/app/src/display/screens/screen_off_screen.cpp`
- `main/app/src/app_system.cpp`
- `main/app/src/app_system_task.cpp`
- `main/CMakeLists.txt`
- `.trellis/spec/app/display-flow.md`
- `.trellis/spec/app/message-event-contracts.md`


### Git Commits

| Hash | Message |
|------|---------|
| `d977f93` | (see git log) |
| `f19f5c0` | (see git log) |

### Testing

- [OK] `idf.py build`
- [OK] Human hardware testing confirmed watchface refresh, power menu actions, settings popup roller interaction, RTC save/cancel flow, and shared left-edge swipe-back feedback with no abnormal behavior.

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 5: DRV2605 Semantic Haptics And Settings Roller Feedback

**Date**: 2026-04-21
**Task**: DRV2605 Semantic Haptics And Settings Roller Feedback
**Branch**: `master`

### Summary

(Add summary)

### Main Changes

## Summary

Completed the DRV2605 haptics BSP MVP and refined it into semantic UI haptics with distinct feedback for touch, swipe-back, physical buttons, power-off confirmation, and settings roller value changes.

| Area | Outcome |
|------|---------|
| BSP | Added `bsp_drv2605` for shared-I2C DRV2605 probe/init/playback and added `pmu_set_drv2605_power_enabled()` for the BLDO2 rail. |
| App contract | Added `HapticPattern` plus `HapticRequested` so display/UI code posts semantic haptic requests instead of raw effect IDs. |
| System orchestration | Centralized semantic-to-ROM mapping in `SystemTask` and kept display code decoupled from DRV2605 hardware details. |
| UX tuning | Tuned distinct feedback for touch click, swipe-back, PEK short press, PEK long press, power-off confirmation, and settings picker roller value changes. |
| Validation | `idf.py build` passed after both the initial DRV2605 integration and the semantic/roller follow-up refinement. |

## Human-Tested Results

- Human verified the semantic haptic behavior on hardware and reported the overall result as satisfactory.
- The settings picker roller now emits a short feedback pulse on each value change while avoiding false triggers during programmatic selection updates.
- The other haptic effects were explicitly accepted as satisfactory before the final finish-work review.

## Key Files

- `main/bsp/include/bsp_drv2605.h`
- `main/bsp/src/bsp_drv2605.cpp`
- `main/bsp/include/bsp_pmu.h`
- `main/bsp/src/bsp_pmu.cpp`
- `main/app/include/app_events.h`
- `main/app/src/app_system.cpp`
- `main/app/src/app_system_task.cpp`
- `main/app/include/display/screen.h`
- `main/app/include/display/display_app.h`
- `main/app/src/display/display_app.cpp`
- `main/app/src/display/gestures/edge_back_gesture.cpp`
- `main/app/src/display/screens/watchface_screen.cpp`
- `main/app/src/display/screens/power_menu_screen.cpp`
- `main/app/include/display/screens/settings_screen.h`
- `main/app/src/display/screens/settings_screen.cpp`
- `.trellis/spec/bsp/haptics-driver.md`
- `.trellis/spec/app/message-event-contracts.md`

## Follow-up Notes

- Parent task `04-20-next-bsp-hardware-driver-milestone` remains active for the next BSP hardware wave.
- The current DRV2605 mapping uses one-shot ROM effects under the ERM configuration; future work can further tune effect IDs if later hardware feedback suggests better matches.


### Git Commits

| Hash | Message |
|------|---------|
| `849b7436761bf243eb26acf6e598cc18f5174b0f` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 6: BMA423 TTGO Bring-Up Checkpoint

**Date**: 2026-04-21
**Task**: BMA423 TTGO Bring-Up Checkpoint
**Branch**: `master`

### Summary

(Add summary)

### Main Changes

## Outcome
- Built a TTGO-style BMA423 bring-up checkpoint around the existing BSP API.
- Confirmed real cold-start state, TTGO blob upload, TTGO-style feature-page writes, and step-counter IRQ mapping.
- Confirmed the issue remains unresolved: the pedometer output path stays dead on hardware.

## Key Technical Findings
- `pre_config_blob` now shows a true uninitialized state before upload: internal status `0x00` and zeroed feature window.
- Bring-up now logs `feature engine upload in TTGO order: internal=0x00`, then reaches ASIC initialized state `0x01`.
- During `enable_step_counter_irq`, configuration facts are correct: `map=[0x02 0x00 0x00]`, `step=[0x01 0xb8]`, `step_en=1`, `step_det=1`, `activity_en=1`.
- Despite correct config-side state, output-side facts remain dead on device: `INT_STAT_0/1=[0x00 0x00]`, `STEP_CNT_OUT_0..3=[0x00 0x00 0x00 0x00]`, and app-side `step_count=0` through repeated validation polls.

## Code Changes
- Added a dedicated `bsp_bma423` module with TTGO-oriented feature-page handling and debug instrumentation.
- Switched the vendored Bosch `bma423_config_file[]` body to include the TTGO blob.
- Added `ttgo_bma423_blob.inc` extracted from the TTGO T-Watch S3 library.
- Refined feature-window read/write handling so TTGO-style 2/4/64-byte writes are preserved for any-motion and full feature-page updates.

## Validation
- `idf.py -B build_codex_bma423 build` passed.
- On-device logs proved the configuration path is now self-consistent, but did not produce real step IRQs or step counts.

## Next Session Direction
- Do not spend more time on manual walking tests against this checkpoint.
- Start from this commit and either:
  1. port the TTGO `SensorBMA423` minimal helper chain even more literally into BSP, or
  2. pivot the validation signal away from pedometer to another TTGO-backed feature IRQ to prove whether the chip can emit any real feature interrupt on this board.


### Git Commits

| Hash | Message |
|------|---------|
| `a470be5` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 7: BMA423阶段收尾与硬件结论固化

**Date**: 2026-04-22
**Task**: BMA423阶段收尾与硬件结论固化
**Branch**: `master`

### Summary

(Add summary)

### Main Changes

| Area | Summary |
|------|---------|
| BMA423 baseline | Kept `bsp_bma423` init, raw IRQ read, accel read, and motion IRQ bridge as the reusable baseline. |
| Cleanup | Removed temporary motion-validation UI/debug plumbing: persistent `MOT:` badge, debug toast, boot auto-arm flow, periodic motion poll, and ISR debug counters. |
| Hardware conclusion | Captured that this board/chip path proves raw accel plus `accel_data_ready`, while `any-motion`, `double-tap`, and pedometer remain unresolved on current hardware. |
| Planning handoff | Prepared the repo to pivot toward ESP32-side software motion/step algorithms instead of depending on BMA feature-engine outputs. |

**Updated Files**
- `.trellis/spec/app/message-event-contracts.md`
- `.trellis/spec/bsp/motion-driver.md`
- `main/app/src/app_system.cpp`
- `main/app/src/app_system_task.cpp`
- `main/bsp/src/bsp_bma423.cpp`

**Notes**
- Did not archive `04-21-04-21-bma423-motion-bsp-mvp` because the original double-tap validation acceptance criteria are still unresolved on hardware.
- Human commit recorded the cleanup checkpoint and regrouping boundary.


### Git Commits

| Hash | Message |
|------|---------|
| `a5fc382` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete
