# BMA423 motion BSP MVP

## Goal

Add a minimal `bsp_bma423` module for the T-Watch S3 shared I2C bus, wire it into
the existing centralized ISR path, and provide a narrow app-side validation flow
that proves probe/init, IRQ routing, and accel reads on hardware.

## Requirements

- add a dedicated `bsp_bma423` module instead of embedding sensor logic into
  `app_system`, `bsp_board`, or `bsp_isr`
- keep the BSP contract hardware-fact focused:
  - probe / init readiness
  - raw IRQ status read
  - accelerometer sample read
  - explicit interrupt-enable control for the validation path
- reuse:
  - shared I2C gatekeeper on GPIO `10/11`
  - centralized GPIO ISR routing in `bsp_isr`
- keep app ownership clear:
  - BSP does not decide wake policy, wrist-wake, step counting, or sleep policy
  - app may arm a one-shot validation interrupt and consume the resulting facts
- keep this MVP small enough for one board-validation pass

## Proposed MVP Scope

- `main/bsp/include/bsp_bma423.h`
- `main/bsp/src/bsp_bma423.cpp`
- route-specific ISR edge configuration so motion IRQ can use `POSEDGE`
- app wiring:
  - init BMA423 during boot
  - arm one double-tap validation interrupt after boot
  - on first motion IRQ, log IRQ status + accel sample, then disable the
    validation interrupt to avoid a permanent periodic wake source

## Technical Decision

This MVP keeps the TTGO-compatible Bosch feature configuration blob path enabled.

Instead it will:

- configure the accelerometer plus the minimum feature-engine path needed for
  real motion-feature IRQ validation on this board
- use double-tap on INT1 as the narrow bring-up validation signal
- keep product-level motion semantics for a later task
- keep pedometer / step-counter output out of the MVP success criteria because
  that path is currently unresolved on hardware

Why this is acceptable now:

- it proves the bus, chip probe, pin polarity, IRQ route, and sample path
- it proves at least one real feature interrupt path without blocking on the
  currently dead pedometer output path
- it keeps BSP and app layering aligned with the current repo architecture

## Acceptance Criteria

- [ ] `bsp_bma423` probes the chip and configures the narrow feature path needed
      for double-tap validation
- [ ] `bsp_bma423` exposes narrow read APIs and does not embed app behavior
- [ ] `bsp_isr` supports route-specific interrupt edge type and motion uses
      `GPIO_INTR_POSEDGE`
- [ ] app boot flow arms a one-shot double-tap validation interrupt
- [ ] first valid double-tap IRQ logs sensor IRQ status and accel sample, then
      disables the validation interrupt
- [ ] `idf.py build` passes

## Out Of Scope

- wrist-wake behavior
- step counter / activity UX
- deep sleep wake policy changes
- pedometer / tilt / motion product semantics
- making pedometer output work on hardware

## Technical Notes

- current board pin for BMA423 INT1 is GPIO `14`
- TTGO reference attaches BMA IRQ on `RISING`
- local references disagree on chip ID (`0x11` vs `0x13`), so MVP should accept
  both known variants and log the detected value explicitly
- the 2026-04-21 TTGO-style step-counter checkpoint already confirmed:
  - config-side state can be written consistently
  - pedometer output-side facts remain dead on hardware
  - current task therefore pivots validation to double-tap instead of treating
    step counting as a blocker
