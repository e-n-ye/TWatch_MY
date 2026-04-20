# Power Lifecycle

## Principle

Wake, sleep, charging, and display idle flow must be centralized and explicit.

## Rules

- keep lifecycle transitions in one app-owned flow
- define which events can wake the system
- define which conditions block sleep
- separate "request sleep" from "sleep completed"

## Canonical State Model

The baseline lifecycle should distinguish at least these phases:

- `Running`
- `GoingToSleep`
- `Sleeping`
- optional `AodSleeping` or `DisplayDimmed`
- `Waking`

Do not collapse "requested", "in progress", and "finished" into one boolean.

## Ownership

One app-owned orchestration module or task should own:

- current power state
- wake source handling
- sleep veto rules
- ordering of subsystem suspend and resume

Other modules may request state changes, but should not unilaterally declare them complete.

## Request And Completion Flow

Recommended pattern:

1. a module raises `SleepRequest` or `WakeRequest`
2. orchestrator validates conditions
3. orchestrator sends suspend/resume commands to affected subsystems
4. subsystems report completion or readiness
5. orchestrator commits the new state

This avoids hidden partial-sleep states.

## Wake Locks And Sleep Vetoes

If sleep can be blocked, the project should use explicit wake-lock or veto ownership:

- each blocker must have a named owner
- acquisition and release must be balanced
- long-lived blockers should be visible in logs or diagnostics

Never hide sleep prevention behind unrelated booleans.

## Wake Sources

Document which sources can wake which states:

- button
- touch
- RTC/timer
- charger insertion
- motion sensor
- communication or OTA flow

For each source, define:

- whether it wakes display only or the whole system
- whether it is valid in deep sleep, light sleep, or app sleep only
- what debounce or qualification rules apply

## Suspend And Resume Ordering

The order should be explicit for any subsystem that matters:

- display path
- touch path
- sensor sampling
- storage or flash access
- radio stack
- shared buses

Resume ordering should be reviewed separately from suspend ordering.

## Review Checklist

- [ ] Are lifecycle states explicit and non-overlapping?
- [ ] Is there one owner of the state machine, even though it is handwritten?
- [ ] Are request and completion phases distinct?
- [ ] Are sleep veto owners explicit?
- [ ] Is subsystem suspend/resume order documented?

## Review Questions

- who decides the device can sleep?
- who vetoes sleep?
- what resources must be paused before sleep?
- what resources must resume before UI becomes interactive?

## Anti-Patterns

- multiple modules directly forcing sleep or wake without a contract
- mixing display dimming and full system sleep as one uncontrolled flag
- hidden wake locks with unclear owners
- changing global power state from BSP callbacks without app orchestration

## Scenario: Baseline PMU State Sync

### 1. Scope / Trigger

- Trigger: boot-time PMU snapshot, PMU IRQ handling, battery/charger/VBUS bring-up
- Scope: `bsp_pmu -> SystemTask` baseline lifecycle facts before deeper sleep policy exists

### 2. Signatures

Current BSP snapshot contract:

```cpp
struct PmuPowerStatus {
  uint16_t raw_status;
  bool battery_present;
  bool battery_active;
  bool vbus_good;
  bool vbus_present;
  bool charging;
  bool discharge_active;
  bool power_on;
  bool charge_done;
  bool battery_voltage_valid;
  uint16_t battery_mv;
  uint16_t vbus_mv;
  int16_t battery_percent;
  PmuChargeState charge_state;
};

bool pmu_read_power_status(PmuPowerStatus* status);
```

Current app owner:

```cpp
class SystemTask {
  bsp::PmuPowerStatus pmu_status_ {};
  bool pmu_status_valid_ = false;
};
```

### 3. Contracts

- `bsp_pmu` owns AXP2101 register reads, IRQ masks, ADC enable bits, and raw PMU status interpretation
- `SystemTask` owns the app-visible copy of PMU power state
- boot should perform one explicit PMU snapshot sync after PMU init succeeds
- PMU IRQ handling may enqueue button actions and also refresh the PMU snapshot, but must not move power policy into BSP
- charger insertion, battery insertion, and charge-complete are power facts first; they are not UI actions
- current baseline trusts `battery_present`, `vbus_present`, and coarse charging booleans first
- current baseline does not yet trust `battery_percent` or `charge_done` as watchface UX truth while USB / battery hot-plug behavior is still being validated
- current baseline does not treat `battery_mv` as trusted until the AXP2101 conversion is validated on hardware, so `battery_voltage_valid` may remain `false`
- when PMU power facts materially change, `SystemTask` may publish a reduced `DisplayPowerSummary` to the watchface so UI can reflect charging or battery removal without depending on BSP types
- for watchface UX, battery presence may be latched in `SystemTask` from `BAT_INSERT/REMOVE` IRQ facts because the PMU status snapshot can drift back to "battery present" after hot-plug transitions under USB power
- if a PMU snapshot explicitly reports `battery_present == false`, app-level battery presence should also fall back to `false` so missed remove IRQs do not leave the UI stuck in a battery-attached state
- current debug path may also use `battery_mv` as a second absence heuristic under USB power; if `battery_present` drifts high but measured battery voltage is near zero, app may treat the effective battery state as absent for watchface UX

### 4. Validation & Error Matrix

| Situation | Expected Behavior | Wrong Behavior |
|-------|---------|-------------|
| boot after `pmu_init()` | app logs one PMU snapshot | PMU status stays unknown until first interrupt |
| charger inserted | `pmu_status_.vbus_present` updates in `SystemTask` | BSP directly wakes screens or changes foreground UI |
| battery absent or unreadable percent | app sees `battery_percent = -1` | random fake percentage used as if valid |
| PMU IRQ contains only charger facts | PMU snapshot still refreshes | IRQ path ignores non-button PMU facts |

### 5. Good/Base/Bad Cases

#### Good

- app owns one explicit PMU status cache
- lifecycle logs show both state transitions and PMU fact refreshes

#### Base

- charger facts are logged now and can drive later sleep/wake policy without changing BSP shape
- watchface may reflect `external power / charging / battery disconnected / battery percent` through an app-owned summary while deeper policy is still pending

#### Bad

- display code reads PMU registers directly
- BSP decides that charger insertion must wake the watch

### 6. Tests Required

- boot log shows one PMU status update
- short press still sleeps/wakes watchface
- long press still opens power menu
- charger or VBUS change logs a PMU interrupt and a PMU state refresh

## Scenario: Restart And Power-Off Execution

### 1. Scope / Trigger

- Trigger: power-menu `Restart` or `Power Off`
- Scope: app-owned lifecycle path from UI request to reset / PMU shutdown

### 2. Contracts

- `SystemTask` owns restart and power-off execution ordering
- before restart or PMU shutdown, app may:
  - move toward a sleep-like visual state
  - blank the display
  - turn off the backlight
- `Restart` should end in `esp_restart()`
- `Power Off` should end in `bsp_pmu::pmu_shutdown()`
- BSP must not decide when shutdown happens; app decides, BSP executes the PMU request

### 3. Good/Base/Bad Cases

#### Good

- restart and power-off leave the power menu through a real execution path instead of placeholder logs

#### Base

- if PMU shutdown unexpectedly returns, app may log the failure and restore an interactive state

#### Bad

- hiding reset/shutdown policy inside BSP
- letting the display layer own restart or shutdown execution
