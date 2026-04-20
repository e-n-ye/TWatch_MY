# PMU And Basic Power State Management

## Goal

Build the first real power-management baseline for the ESP32-S3 T-Watch firmware around
AXP2101 PMU facts and an app-owned lifecycle model. This phase should move the project
from "button events that toggle screens" to "explicit power and charging state handled
through clear BSP and app contracts".

## Why This Task Exists

- The current code already initializes AXP2101 and consumes PEK button IRQs.
- The current app flow does not yet model battery, charger, VBUS, or explicit PMU-derived
  power facts.
- `SystemTask` currently changes `Running / Sleeping / Waking` inline, but those state
  transitions are still thin UI-oriented reactions rather than a reusable power baseline.
- TTGO's reference library enables a broader AXP2101 IRQ set:
  battery insert/remove, VBUS insert/remove, PKEY short/long, charging start/done.
- The project needs a clean firmware-native baseline before deeper features such as real
  power-off, deep sleep, RTC wake, or battery UI can be built safely.

## Scope

This task covers:

- AXP2101 BSP expansion for baseline PMU facts and relevant IRQ events
- App-level power state ownership and explicit state transition handling
- Basic battery / charger / external power status propagation into the app layer
- Logging and contracts that make bring-up and later feature work easier

This task does **not** yet require:

- final deep-sleep entry implementation
- full shutdown / restart execution from UI
- battery percentage calibration polish
- always-on display or low-power display policies
- detailed charging policy tuning beyond safe baseline configuration
- a full domain component layer for battery history or power analytics

## Requirements

- Preserve the current rule that `bsp` only exposes hardware facts, not product behavior.
- Keep `SystemTask` as the single owner of top-level power lifecycle state.
- Expand AXP2101 interrupt handling beyond PEK-only events to include at least the
  external-power / charging facts needed for basic state management.
- Add a narrow PMU snapshot/status contract so app code can reason about:
  - battery present or absent
  - VBUS/external power present or absent
  - charging active or completed
  - optional raw voltage or percentage only if the BSP can expose it cleanly
- Separate "request / fact / completion" where lifecycle transitions need it.
- Keep all PMU traffic on the shared gatekeeper-owned I2C path.
- Do not move product sleep policy into BSP callbacks or ISR code.
- Keep the implementation practical for current bring-up: logs must reveal PMU facts and
  state transitions clearly.

## Acceptance Criteria

- [ ] `bsp_pmu` exposes a documented baseline status structure for app consumption.
- [ ] `bsp_pmu` enables and decodes the AXP2101 IRQs needed for basic power facts, not
      just PEK button edges.
- [ ] `SystemTask` owns an explicit power-state flow that is more structured than the
      current direct UI toggle behavior.
- [ ] App events/messages distinguish PMU facts from UI actions clearly enough for later
      battery and charging UI work.
- [ ] Boot logs or runtime logs make PMU readiness, charger changes, and major power
      state transitions visible.
- [ ] Existing short-press / long-press power-button behavior still works after the refactor.
- [ ] The change remains consistent with the current shared I2C gatekeeper and centralized ISR routing.

## Definition Of Done

- The firmware has a stable baseline for PMU-driven power state handling.
- AXP2101 facts needed for next-step battery/power UI work are available through clean contracts.
- Existing UI bring-up flow still builds and runs.
- Trellis specs are updated if message contracts or power lifecycle rules change.

## Out Of Scope

- Full battery gauge UX
- Final low-battery shutdown policy
- BLE-aware wake locks
- Sensor-driven wake policy
- User-configurable charging behavior
- Finalized restart and power-off execution paths

## Proposed Cross-Layer Flow

```text
AXP2101 IRQ / Poll
  -> bsp_pmu decodes raw PMU facts
  -> app SystemTask updates power/battery/charger state
  -> app decides wake/sleep/display/power-menu consequences
  -> display/UI reads app-level facts only
```

## Initial Design Direction

### BSP Responsibilities

- probe and configure AXP2101
- own register access and IRQ decoding
- expose narrow PMU facts and PMU event bits
- keep PMU-specific register details local

### App Responsibilities

- own lifecycle state such as `Running`, `GoingToSleep`, `Sleeping`, `Waking`
- own battery / charger / external-power app-visible state
- decide what button short/long press means in each foreground state
- decide how PMU facts affect UI and later wake/sleep policy

## Key Open Decisions To Resolve In Implementation

- whether the first app-visible battery snapshot includes only booleans plus voltage, or
  also a derived battery percent
- whether PMU fact updates should be represented as a dedicated `PowerStateUpdated`
  style event or kept as `PmuInterruptDetected -> local decode -> internal handlers`
- whether boot should perform one explicit PMU snapshot read even without an IRQ

## Reference Inputs

- `main/bsp/include/bsp_pmu.h`
- `main/bsp/src/bsp_pmu.cpp`
- `main/app/include/app_events.h`
- `main/app/include/app_system_task.h`
- `main/app/src/app_system.cpp`
- `main/app/src/app_system_task.cpp`
- `D:\MY_Desk\esp32\Twatch\TTGO_TWatch_Library-t-watch-s3\src\LilyGoLib.cpp`
- `.trellis/spec/app/power-lifecycle.md`
- `.trellis/spec/app/message-event-contracts.md`
- `.trellis/spec/bsp/bus-gatekeeper.md`

## Research Notes

### Current Code Reality

- Current `bsp_pmu` already validates AXP2101 presence and disables long-press hardware shutdown.
- Current PMU IRQ enable mask only keeps PEK button-related events.
- Current app behavior uses PMU short press for watchface sleep/wake and long press for a power menu.
- Current `SystemTask` state model exists, but completion phases and PMU-derived facts are still minimal.

### TTGO Reference Relevance

- TTGO enables battery, VBUS, charge, and PKEY IRQ categories together.
- TTGO uses a monolithic board object; we should copy the PMU facts we need, not its architecture shape.

## Technical Notes

- Keep the PMU on the shared `bsp_bus_i2c` owner; do not create a PMU-specific raw I2C bypass.
- Preserve current ISR rule: GPIO ISR only posts facts, no PMU policy in ISR context.
- If new message enums or payloads are added, update app code-spec docs with producer,
  consumer, payload meaning, and validation cases.
