# Power Off And Restart Execution

## Goal

Turn the current power-menu placeholders into real execution paths so the watch
can actually restart and power off from the UI.

## Requirements

- Preserve the current app-owned power-menu flow and button/touch behavior.
- Keep restart and power-off requests as app-level actions handled by `SystemTask`.
- `Restart` must execute a real MCU restart path.
- `Power Off` must execute a real PMU shutdown path through `bsp_pmu`.
- Do not let LVGL callbacks or display code call ESP-IDF or PMU shutdown APIs directly.
- Keep BSP policy-free: BSP exposes capability, app decides when to use it.
- Add logs that make it obvious when restart or shutdown was requested and executed.

## Acceptance Criteria

- [ ] Tapping `Restart` from the power menu triggers a real device restart.
- [ ] Tapping `Power Off` from the power menu triggers a real PMU shutdown.
- [ ] Existing `Cancel`, edge-swipe back, and long-press power-menu entry still work.
- [ ] The execution path stays split cleanly across `DisplayTask -> SystemTask -> bsp_pmu / ESP-IDF`.
- [ ] Trellis specs reflect the new restart/shutdown contract.

## Technical Notes

- `Restart` should likely use `esp_restart()` from app orchestration code.
- `Power Off` should likely use the AXP2101 software shutdown bit through a new BSP API.
- A short UI delay may be acceptable if needed to flush logs or let the screen go dark before reset/shutdown.
