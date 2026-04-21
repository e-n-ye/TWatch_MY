# DRV2605 Haptics BSP MVP

## Goal

Implement the next concrete BSP hardware milestone after RTC by adding a minimal DRV2605 haptics driver on the shared I2C bus and a narrow app-facing trigger path.

## Requirements

- add a dedicated BSP module for DRV2605 instead of embedding haptics logic into PMU, board, or app display code
- reuse the existing shared I2C gatekeeper on GPIO `10/11`
- keep the BSP boundary capability-focused:
  - probe / init readiness
  - play one-shot haptic effect
  - optionally expose a very small effect selection contract if needed
- do not embed product semantics such as "notification vibration" or "wake buzz" in BSP
- follow the current repo layering:
  - BSP owns chip transport and register sequencing
  - app owns when to trigger haptics
- keep the first iteration small enough to validate on hardware in one pass

## Proposed MVP Scope

- `bsp_drv2605.h/.cpp` or `bsp_haptics.h/.cpp`
- synchronous shared-I2C probe and init
- initialize library/mode for ERM motor based on current T-Watch S3 reference behavior
- expose one narrow one-shot playback API for a predefined effect ID or simple pulse
- minimal app wiring only for hardware validation
  - enough to trigger one haptic playback from an existing UI/system path
  - no broad UX policy layer yet

## Out Of Scope

- haptics pattern scheduler
- notification vibration policy
- alarm/ringing loop behavior
- power-state aware haptics policy
- BMA423 motion integration
- new sleep/wake behavior

## Acceptance Criteria

- [ ] DRV2605 probe/init works through the shared I2C gatekeeper
- [ ] BSP exposes a narrow capability API without app semantics
- [ ] app can trigger one verified one-shot haptic playback through the new BSP module
- [ ] implementation follows existing BSP shared-I2C patterns
- [ ] `idf.py build` passes
- [ ] hardware test confirms haptic output with no regressions to RTC/PMU/touch/display behavior

## Technical Notes

- Current board-wide shared I2C pins are `10/11`
- TTGO reference indicates DRV2605 shares this bus and is initialized with:
  - library `1`
  - internal trigger mode
  - ERM motor mode
- TTGO reference also suggests PMU rail enable may matter for DRV2605 power availability
- Existing repo patterns to follow:
  - `main/bsp/src/bsp_rtc.cpp`
  - `main/bsp/src/bsp_pmu.cpp`
  - `main/bsp/src/bsp_bus_i2c.cpp`
- Cross-layer contract caution:
  - if app validation needs a new trigger path, keep it explicit and minimal
  - do not let BSP directly call display or system policy code
