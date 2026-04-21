# DRV2605 Haptics Driver

## Scenario: DRV2605 Bring-Up On Shared I2C

### 1. Scope / Trigger

- Trigger: adding or changing DRV2605 haptics support on the T-Watch S3 board
- Scope: `bsp_pmu.*`, `bsp_drv2605.*`, and boot-time sequencing in `app_system`

### 2. Signatures

Current BSP-facing shape:

```cpp
enum class HapticPattern : uint8_t {
  None = 0,
  TouchClick = 1,
  SwipeBack = 2,
  ButtonShortPress = 3,
  ButtonLongPress = 4,
  PowerOff = 5,
};

enum class Drv2605InitStatus : uint8_t {
  Ok,
  NotReady,
  NotFound,
  TransportError,
};

Drv2605InitStatus drv2605_init();
bool drv2605_is_ready();
bool drv2605_play_effect(uint8_t effect_id);

bool pmu_set_drv2605_power_enabled(bool enabled);
```

### 3. Contracts

- `bsp_drv2605` owns DRV2605 register probe, ERM configuration, library selection, waveform programming, and `GO` triggering
- `bsp_drv2605` must use the shared `bsp_bus_i2c` gatekeeper on board I2C `10/11`
- `bsp_drv2605` must not touch AXP2101 registers directly
- `bsp_pmu` owns the board-specific fact that DRV2605 power is routed through AXP2101 `BLDO2`
- `pmu_set_drv2605_power_enabled(true)` must configure `BLDO2` to `3300mV` before enabling the rail
- boot bring-up order must stay explicit:
  1. `bus_i2c_init()`
  2. `pmu_init()`
  3. `pmu_set_drv2605_power_enabled(true)`
  4. `drv2605_init()`
- `drv2605_play_effect()` is a narrow one-shot capability only; it must not encode product semantics such as notification, wake buzz, or alarm pattern names
- `HapticPattern` is an app-owned semantic enum, not a BSP enum
- `SystemTask` owns the mapping from `HapticPattern` to DRV2605 ROM effect ids
- app code may decide when to call `drv2605_play_effect()`, but display code must not call BSP haptics APIs directly

### 4. Validation & Error Matrix

| Situation | Expected Behavior | Wrong Behavior |
|-------|---------|-------------|
| PMU init succeeds and BLDO2 is enabled | `drv2605_init()` probes on shared I2C and reports ready | DRV2605 probe is attempted before rail enable without any explicit sequencing |
| PMU rail enable fails | boot log shows `drv2605 rail enable failed` and DRV2605 may stay unavailable | failure is silently ignored and app assumes haptics are ready |
| DRV2605 is absent or unpowered | `drv2605_init()` returns `NotFound` or `TransportError` | upper layers infer success from unrelated UI flow |
| App triggers a buzz | `drv2605_play_effect(effect_id)` writes waveform slot `0`, clears slot `1`, and writes `GO=1` | app writes raw I2C transactions or PMU registers directly |
| UI wants a semantic touch feedback | display posts `HapticRequested(HapticPattern::TouchClick)` and `SystemTask` resolves the ROM effect | display layer hardcodes effect `24` and calls BSP directly |

### 5. Good/Base/Bad Cases

#### Good

- PMU rail ownership and DRV2605 register ownership are separated into two BSP modules
- app uses one explicit BSP call for one-shot feedback and keeps policy local

#### Base

- V1 only supports internal-trigger ERM playback with a single effect id per request

#### Bad

- `bsp_drv2605` enabling BLDO2 itself
- `DisplayTask` or LVGL callbacks calling `drv2605_play_effect()` directly
- naming BSP APIs after product features such as `play_notification_buzz()`
- putting `HapticPattern` into `bsp_drv2605.h` just because haptics happen to use DRV2605 today

### 6. Tests Required

- boot log must show:
  - `bsp_pmu: drv2605 rail enabled: bldo2=3300mV`
  - `bsp_drv2605: drv2605 ready: ... mode=inttrig`
- hardware validation must confirm:
  - long-press PEK still opens power menu
  - touch buttons produce a short click distinct from swipe-back and physical-button feedback
  - long-press PEK produces a stronger buzz distinct from short press
  - power-off path produces a longer final buzz before shutdown
  - RTC, PMU, and touch behavior remain functional after DRV2605 bring-up
- if the motor is disconnected or the rail is unavailable, boot must still reach `app_system: boot complete`

### 7. Wrong vs Correct

#### Wrong

```cpp
// display or app code bypasses BSP ownership and invents its own PMU sequencing
write_axp2101_register(0x90, value);
drv2605_write_register(0x0C, 0x01);
```

#### Correct

```cpp
bsp::bus_i2c_init();
const auto pmu_status = bsp::pmu_init();
if (pmu_status == bsp::PmuInitStatus::Ok) {
  (void) bsp::pmu_set_drv2605_power_enabled(true);
}
const auto drv_status = bsp::drv2605_init();
```
