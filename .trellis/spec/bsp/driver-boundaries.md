# Driver Boundaries

## Principle

`bsp` talks to hardware. It does not decide product behavior.

## Rules

- expose narrow APIs that describe capability, not app meaning
- hide pins, raw handles, and chip quirks behind BSP modules
- keep initialization order explicit
- document any required sequencing or timing assumptions

## Good Examples

- `BacklightSet(level)`
- `TouchRead(sample)`
- `RtcGetTime()`
- `AccelRead(values)`

## Bad Examples

- `WakeToNotificationsScreen()`
- `StartWorkoutBecauseButtonPressed()`
- any driver API that embeds app policy

## Scenario: AXP2101 PMU Facts

### 1. Scope / Trigger

- Trigger: PMU bring-up, battery/charger/VBUS status reads, PMU IRQ decode
- Scope: `bsp_pmu.*`

### 2. Signatures

Allowed BSP-facing shape:

```cpp
struct PmuIrqStatus { ... };
struct PmuPowerStatus { ... };

PmuInitStatus pmu_init();
bool pmu_read_irq_status(PmuIrqStatus* status);
bool pmu_read_power_status(PmuPowerStatus* status);
bool pmu_clear_irq_status();
bool pmu_shutdown();
```

### 3. Contracts

- `bsp_pmu` may expose battery presence, charge state, VBUS presence, and measured voltages
- `bsp_pmu` may expose PMU button edge and press facts
- `bsp_pmu` may expose a narrow software-shutdown capability for app orchestration
- if a PMU measurement is not yet validated on hardware, BSP should expose that fact explicitly rather than pretending the numeric value is trustworthy
- on the T-Watch S3 board, `bsp_pmu` should disable AXP2101 TS pin ADC measurement during init because the board does not use battery temperature sensing and leaving TS measurement enabled can distort charging behavior under USB power
- `bsp_pmu` must not expose APIs such as:
  - `pmu_wake_display()`
  - `pmu_enter_watch_sleep()`
  - `pmu_open_power_menu()`
- PMU register layout, ADC enable bits, and IRQ masks stay local to BSP

### 4. Good/Base/Bad Cases

#### Good

- app asks for PMU facts and decides what they mean
- app may request `pmu_shutdown()`, but BSP does not decide when to call it

#### Base

- BSP disables hardware long-press shutdown so app can own PEK behavior

#### Bad

- BSP directly maps charger insertion to watch wake policy
- app reaches into raw AXP2101 registers instead of using `bsp_pmu`
