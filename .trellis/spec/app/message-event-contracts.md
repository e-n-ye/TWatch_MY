# Message And Event Contracts

## Principle

Messages are architecture contracts, not throwaway enums.

## Rules

- define message enums in one obvious place per queue or subsystem
- keep payloads small and explicit
- document producer and consumer for each message set
- translate ISR facts into app-level events at one boundary

## Event Levels

Keep event naming and ownership distinct across levels:

- BSP fact: hardware or transport fact
- component event: domain fact
- app message: orchestration fact
- display/UI message: screen-facing fact

Do not collapse all levels into one giant shared enum.

## Naming

- use event names that describe facts, not implementation details
- prefer `OnTouch`, `WakeRequest`, `BatteryUpdated`
- avoid names tied to one temporary code path
- prefer verbs like `Request`, `Completed`, `Updated`, `Expired`, `Detected`
  when transition intent matters

## Queue Boundary Guidance

Prefer separate message definitions when responsibilities differ:

- system/app queue
- display queue
- bus worker queue
- sensor worker queue

One queue may reuse another queue's payload type only if ownership stays obvious.

## Payload Guidance

- use plain structs for queue payloads when data is needed
- keep queue payload ownership simple
- do not pass raw pointers across tasks unless ownership is explicit and safe

Recommended payload contents:

- event id
- source id if multiple producers feed one consumer
- compact value fields
- timestamp only when ordering matters

Avoid payloads that are mostly unused optional fields.

## Request Versus Result

When a flow has both command and completion phases, model both explicitly.

Examples:

- `SleepRequest` and `SleepEntered`
- `SensorReadRequest` and `SensorReadCompleted`
- `FlashWriteRequest` and `FlashWriteFailed`

This prevents hidden state assumptions between tasks.

## Ownership Matrix

Each message family should be reviewable with four answers:

- producer
- consumer
- payload owner
- whether the sender may block or must be ISR-safe

If these four are not obvious, the message contract is still under-specified.

## Example Shape

```cpp
enum class SystemMessage : uint8_t {
  WakeRequest,
  SleepRequest,
  SleepEntered,
  BatteryUpdated,
  TouchInterrupt,
  ButtonActionReady,
};

struct SystemEvent {
  SystemMessage id;
  uint32_t tick;
  uint16_t value;
};
```

The exact types may vary, but the pattern should stay compact and obvious.

## Review Checklist

- [ ] Can each event name be understood without reading the sender?
- [ ] Is there a clear producer and consumer?
- [ ] Is the payload minimal but sufficient?
- [ ] Are request and completion phases distinct when needed?
- [ ] Is ISR-originated data translated at one boundary only?

## Anti-Patterns

- one giant enum shared by unrelated subsystems
- silent payload reinterpretation
- queues used as hidden global storage
- event names that embed temporary implementation tricks

## Scenario: Touch IRQ To UI Action Bridge

### 1. Scope / Trigger

- Trigger: touch IRQ routing, LVGL input bridging, or page-level touch actions
- Scope: `ISR -> SystemTask -> DisplayTask -> SystemTask` path for touch-driven UI behavior

### 2. Signatures

System queue messages involved:

```cpp
enum class SystemMessage : uint8_t {
  TouchInterruptDetected,
  UiActionRequested,
};

enum class UiAction : uint8_t {
  None = 0,
  PowerMenuCancel = 1,
  PowerMenuRestart = 2,
  PowerMenuPowerOff = 3,
  NavigateBack = 4,
};

struct SystemEvent {
  SystemMessage id;
  uint32_t tick;
  uint32_t value;
};
```

### 3. Contracts

- producer for `TouchInterruptDetected`: BSP ISR sink via `app_system`
- consumer for `TouchInterruptDetected`: `SystemTask`
- producer for `UiActionRequested`: `DisplayTask`
- consumer for `UiActionRequested`: `SystemTask`
- `TouchInterruptDetected.value` carries the raw IRQ level captured from BSP
- `UiActionRequested.value` carries `encode_ui_action(UiAction)`
- touch hardware facts must not be converted to product behavior in ISR or BSP
- page widgets and edge-swipe gestures may both emit `UiActionRequested`, but they must use explicit `UiAction` values

### 4. Validation & Error Matrix

| Event | Producer | Consumer | Required Meaning | Wrong Meaning |
|-------|----------|----------|------------------|---------------|
| `TouchInterruptDetected` | ISR/app bridge | `SystemTask` | raw touch IRQ fact | "user wants to go back" |
| `UiActionRequested(PowerMenuCancel)` | `DisplayTask` | `SystemTask` | page asks to leave power menu | BSP-level button semantic |
| `UiActionRequested(NavigateBack)` | `DisplayTask` | `SystemTask` | generic foreground back request | hardcoded "always go watchface" inside LVGL callback |

### 5. Good/Base/Bad Cases

#### Good

- touch IRQ only wakes the orchestration path
- LVGL button clicks and edge gestures both resolve to explicit `UiAction`

#### Base

- `SystemTask` decides how `NavigateBack` maps to current foreground state

#### Bad

- LVGL callback calling BSP or power APIs directly
- button click handlers changing global screen state without emitting a message

### 6. Tests Required

- long press side button opens power menu
- tapping `Restart` logs `ui action requested: action=power_menu_restart`
- tapping `Cancel` logs `ui action requested: action=power_menu_cancel`
- left-edge back gesture logs `ui action requested: action=navigate_back`

### 7. Wrong vs Correct

#### Wrong

```cpp
// LVGL callback directly changes app state
foreground_screen_ = ForegroundScreen::Watchface;
```

#### Correct

```cpp
const SystemEvent event {
    SystemMessage::UiActionRequested,
    static_cast<uint32_t>(xTaskGetTickCount()),
    encode_ui_action(UiAction::NavigateBack),
};
system_task().post(event, pdMS_TO_TICKS(10));
```

## Scenario: PMU IRQ To Power-State Sync

### 1. Scope / Trigger

- Trigger: PMU interrupt routing, AXP2101 button events, charger/VBUS/battery fact updates
- Scope: `ISR -> SystemTask -> bsp_pmu snapshot -> SystemTask state cache`

### 2. Signatures

Current system-side message:

```cpp
enum class SystemMessage : uint8_t {
  PmuInterruptDetected,
  ButtonStateChanged,
};
```

Current BSP-side facts:

```cpp
struct PmuIrqStatus {
  uint32_t raw;
  bool button_pressed;
  bool button_released;
  bool button_short_press;
  bool button_long_press;
  bool battery_inserted;
  bool battery_removed;
  bool vbus_inserted;
  bool vbus_removed;
  bool charge_started;
  bool charge_done;
};

bool pmu_read_irq_status(PmuIrqStatus* status);
bool pmu_read_power_status(PmuPowerStatus* status);
```

### 3. Contracts

- producer for `PmuInterruptDetected`: centralized ISR bridge in `app_system`
- consumer for `PmuInterruptDetected`: `SystemTask`
- `PmuInterruptDetected.value` carries the raw PMU IRQ GPIO level only
- button semantics are derived in `SystemTask` and emitted as `ButtonStateChanged`
- battery / VBUS / charging semantics stay as PMU facts in `SystemTask`; they must not be tunneled through `UiActionRequested`
- display-facing power text must use an app-owned summary contract instead of passing `bsp::PmuPowerStatus` into `DisplayTask`
- display-facing "battery present" may use an app-owned latched fact derived from `battery_inserted` / `battery_removed` IRQs instead of the raw PMU snapshot bit alone
- one PMU interrupt may lead to both:
  - button actions
  - PMU snapshot refresh
- baseline IRQ enable policy should prefer stable edge/fact sources such as `PEK`, `BAT_INSERT/REMOVE`, and `VBUS_INSERT/REMOVE`
- noisy charge-progress IRQs should not stay enabled unless the app has a concrete consumer for them

Current display summary contract:

```cpp
struct DisplayPowerSummary {
  bool battery_present;
  bool external_power_present;
  bool charging;
  bool charge_done;
  int16_t battery_percent;
};

namespace twatch::app::display {
bool update_power_summary(const DisplayPowerSummary& summary, const char* reason);
}
```

Current watchface mapping rule:

- if `battery_present == false && external_power_present == true`, show `USB power | no battery`
- if `external_power_present == true`, prefer `Charging` or `External power`
- while USB / battery hot-plug behavior is under validation, do not append `battery_percent` or `charge_done` text to external-power watchface states

### 4. Validation & Error Matrix

| Event | Producer | Consumer | Required Meaning | Wrong Meaning |
|-------|----------|----------|------------------|---------------|
| `PmuInterruptDetected` | ISR/app bridge | `SystemTask` | raw PMU interrupt fact | "user requested power menu" |
| `ButtonStateChanged(PmuPek, ShortPress)` | `SystemTask` | `SystemTask` | app-level button semantic | raw IRQ bit copied blindly upward |
| PMU snapshot refresh after IRQ | `SystemTask` local step | `SystemTask` state cache | charger/battery/VBUS facts updated | PMU facts converted into fake UI actions |

### 5. Good/Base/Bad Cases

#### Good

- one PMU IRQ can update both button flow and charger/battery state
- UI actions remain separate from PMU facts

#### Base

- current V1 uses PMU facts mainly for logs and state cache, not full policy yet

#### Bad

- PMU IRQ handler only processes PEK and silently drops charger/battery changes
- app invents a `UiAction` just to move battery facts across layers
- `DisplayTask` reading AXP2101 status directly or depending on BSP structs for simple watchface text

### 6. Tests Required

- PEK short press still logs button action and changes sleep/wake flow
- PEK long press still opens power menu
- charger insert/remove logs PMU interrupt facts without needing a UI gesture path
- watchface power text updates after battery remove/insert without any BSP call from LVGL code

## Scenario: Power Menu Actions To Real Execution

### 1. Scope / Trigger

- Trigger: tapping `Restart` or `Power Off` in the power menu
- Scope: `DisplayTask -> SystemTask -> ESP-IDF / bsp_pmu`

### 2. Signatures

Relevant UI actions:

```cpp
enum class UiAction : uint8_t {
  PowerMenuRestart = 2,
  PowerMenuPowerOff = 3,
};
```

Relevant execution endpoints:

```cpp
void SystemTask::execute_restart_action(const char* reason);
void SystemTask::execute_power_off_action(const char* reason);
bool pmu_shutdown();
```

### 3. Contracts

- producer for `UiActionRequested(PowerMenuRestart/PowerMenuPowerOff)`: `DisplayTask`
- consumer for those actions: `SystemTask`
- `DisplayTask` must not call `esp_restart()` or PMU shutdown APIs directly
- `Restart` is an app-owned orchestration action that may blank the display first, then call `esp_restart()`
- `Power Off` is an app-owned orchestration action that may blank the display first, then call `bsp_pmu::pmu_shutdown()`
- `pmu_shutdown()` is a BSP capability, not a UI action

### 4. Good/Base/Bad Cases

#### Good

- power menu buttons map to real execution without bypassing `SystemTask`

#### Base

- a short flush delay before restart or shutdown is acceptable to darken the display and flush logs

#### Bad

- LVGL button callbacks calling PMU register writes or `esp_restart()` directly
- restart or shutdown logic implemented as placeholder logs only

### 5. Tests Required

- tapping `Restart` logs the UI request and the restart execution path, then the board reboots
- tapping `Power Off` logs the UI request and the PMU shutdown request, then the board powers down
- tapping `Cancel` still returns to watchface without rebooting or powering down

## Scenario: Semantic Haptics Request Bridge

### 1. Scope / Trigger

- Trigger: touch button click feedback, edge-swipe commit feedback, or physical-button feedback that needs semantic haptic routing
- Scope: `DisplayTask -> SystemTask -> bsp_drv2605`

### 2. Signatures

System-side message and payload:

```cpp
enum class SystemMessage : uint8_t {
  HapticRequested,
};

enum class HapticPattern : uint8_t {
  None = 0,
  TouchClick = 1,
  SwipeBack = 2,
  ButtonShortPress = 3,
  ButtonLongPress = 4,
  PowerOff = 5,
};

constexpr uint32_t encode_haptic_pattern(HapticPattern pattern);
constexpr HapticPattern decode_haptic_pattern(uint32_t value);
```

Display action surface:

```cpp
class ScreenActions {
 public:
  virtual bool post_haptic_request(HapticPattern pattern) = 0;
};
```

### 3. Contracts

- producer for `HapticRequested`: `DisplayTask` or other app-owned orchestration code
- consumer for `HapticRequested`: `SystemTask`
- `HapticRequested.value` carries `encode_haptic_pattern(HapticPattern)`
- display code may request semantic haptics, but it must not choose raw DRV2605 effect ids
- `SystemTask` owns the semantic-to-ROM mapping and may also trigger semantic haptics for physical-button flows without going through `DisplayTask`
- edge-swipe back should emit `HapticRequested(SwipeBack)` before `UiActionRequested(NavigateBack)`
- touch button callbacks may emit `HapticRequested(TouchClick)` before their UI action or RTC-set request
- `PowerOff` confirmation haptic belongs in the app-owned shutdown path, not in the power-menu button callback

### 4. Validation & Error Matrix

| Event | Producer | Consumer | Required Meaning | Wrong Meaning |
|-------|----------|----------|------------------|---------------|
| `HapticRequested(TouchClick)` | touch button callback | `SystemTask` | generic touch-button click semantic | raw DRV2605 effect id tunneled across tasks |
| `HapticRequested(SwipeBack)` | edge-back gesture | `SystemTask` | swipe commit feedback | same semantic as settings cancel button |
| `HapticRequested(PowerOff)` | `SystemTask` local power-off path | `SystemTask` local haptics call | final shutdown confirmation | power-menu screen directly driving BSP |

### 5. Good/Base/Bad Cases

#### Good

- button callbacks and gestures only post semantic requests
- `SystemTask` centralizes effect selection and logs the chosen pattern

#### Base

- different UI semantics may still reuse the same DRV2605 ROM library and one-shot playback path

#### Bad

- `DisplayTask` hardcoding effect ids like `24` or `47`
- physical-button code faking a `UiActionRequested` only to get a haptic side effect

### 6. Tests Required

- tapping watchface `Settings` logs `HapticRequested(TouchClick)` before screen transition
- edge-swipe back logs `HapticRequested(SwipeBack)` before `UiActionRequested(NavigateBack)`
- PEK short press triggers a distinct haptic from PEK long press
- power-off path triggers `PowerOff` haptic before `pmu_shutdown()`

### 7. Wrong vs Correct

#### Wrong

```cpp
// display code chooses a raw chip effect id
bsp::drv2605_play_effect(24);
```

#### Correct

```cpp
actions_.post_haptic_request(twatch::app::HapticPattern::TouchClick);
actions_.post_ui_action(twatch::app::UiAction::OpenSettings);
```

## Scenario: Motion Sensor IRQ Bridge

### 1. Scope / Trigger

- Trigger: optional BMA423 motion IRQ routing for diagnostics or future motion work
- Scope: `ISR -> SystemTask -> bsp_bma423` path for motion-sensor facts

### 2. Signatures

System-side message:

```cpp
enum class SystemMessage : uint8_t {
  MotionInterruptDetected,
};

struct SystemEvent {
  SystemMessage id;
  uint32_t tick;
  uint32_t value;
};
```

BSP facts consumed by `SystemTask`:

```cpp
struct Bma423IrqStatus {
  uint16_t raw;
  uint8_t status_raw;
  bool accel_data_ready;
  bool status_data_ready;
  bool any_motion;
  bool tilt;
  bool double_tap;
  bool error;
};

struct Bma423AccelSample {
  int16_t x_mg;
  int16_t y_mg;
  int16_t z_mg;
};

bool bma423_set_accel_data_ready_interrupt_enabled(bool enabled);
bool bma423_set_double_tap_interrupt_enabled(bool enabled);
bool bma423_read_irq_status(Bma423IrqStatus* status);
bool bma423_read_accel(Bma423AccelSample* sample);
```

### 3. Contracts

- producer for `MotionInterruptDetected`: centralized ISR bridge in `app_system`
- consumer for `MotionInterruptDetected`: `SystemTask`
- `MotionInterruptDetected.value` carries the raw motion GPIO level only
- ISR path must not read BMA423 registers directly
- `SystemTask` may log raw BMA IRQ facts and accel samples in task context
- BSP facts such as `double_tap`, `any_motion`, `tilt`, `accel_data_ready`, `error`, and accel mg remain hardware facts; they must not be renamed to product semantics at this boundary
- the current proven-good hardware path on the investigated board is raw accel sampling plus `accel_data_ready`
- any-motion, double-tap, and pedometer remain unresolved diagnostic paths on the current board and must not be treated as product-ready
- boot must not auto-arm unresolved feature-engine motion sources as if they were settled product behavior

### 4. Validation & Error Matrix

| Event / Step | Producer | Consumer | Required Meaning | Wrong Meaning |
|-------|----------|----------|------------------|---------------|
| `MotionInterruptDetected` | ISR/app bridge | `SystemTask` | raw motion-sensor IRQ fact | "user raised wrist" |
| `bma423_set_accel_data_ready_interrupt_enabled(true)` | app-owned diagnostic flow | `bsp_bma423` | arm a proven hardware interrupt source | pretend this is product motion UX |
| `bma423_read_irq_status()` | `SystemTask` | `bsp_bma423` | read raw BMA423 IRQ status | infer UI action without inspecting facts |
| unresolved feature helper APIs | app-owned diagnostic flow | `bsp_bma423` | temporary hardware experiment only | assumed product-ready motion detection |

### 5. Good/Base/Bad Cases

#### Good

- motion IRQ enters the app as one compact fact
- `SystemTask` keeps interpretation in task context and BSP stays semantic-free

#### Base

- current baseline keeps the IRQ bridge and BMA facts available without claiming a finished motion UX

#### Bad

- ISR code reading BMA423 over I2C
- app display code depending on raw BMA423 registers
- treating unresolved feature-engine paths as solved on this board

### 6. Tests Required

- boot log must show `bsp_bma423: bma ready: ... irq=14 ... odr=200hz`
- if `accel_data_ready` is deliberately enabled, motion IRQ handling must log raw IRQ status plus accel sample in mg
- boot must not auto-arm unresolved motion-feature validation flows
- PMU, RTC, touch, and display flows must remain functional after BMA423 bring-up

### 7. Wrong vs Correct

#### Wrong

```cpp
// ISR or display code bypasses SystemTask ownership
bsp::bma423_read_accel(&sample);
foreground_screen_ = ForegroundScreen::Watchface;
```

#### Correct

```cpp
const SystemEvent event {
    SystemMessage::MotionInterruptDetected,
    fact.tick,
    fact.level,
};
system_task().post_from_isr(event, higher_priority_task_woken);
```
