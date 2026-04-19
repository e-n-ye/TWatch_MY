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
