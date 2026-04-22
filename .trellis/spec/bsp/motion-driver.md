# BMA423 Motion Driver

## Scenario: BMA423 Motion Baseline On Shared I2C

### 1. Scope / Trigger

- Trigger: adding or changing BMA423 support on the T-Watch S3 board
- Scope: `bsp_bma423.*`, `bsp_isr.*`, Bosch private driver files under `main/bsp/third_party/bosch_bma4/`, and the narrow app-side IRQ bridge in `app_system` / `SystemTask`

### 2. Signatures

Current BSP-facing shape:

```cpp
enum class Bma423InitStatus : uint8_t {
  Ok,
  NotReady,
  NotFound,
  TransportError,
};

struct Bma423IrqStatus {
  uint16_t raw;
  uint8_t status_raw;
  bool step_counter;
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

struct Bma423AnyMotionConfig {
  uint16_t duration;
  uint16_t threshold;
  uint8_t axes_en;
};

Bma423InitStatus bma423_init();
bool bma423_is_ready();
bool bma423_set_any_motion_config(const Bma423AnyMotionConfig* config);
bool bma423_set_accel_data_ready_interrupt_enabled(bool enabled);
bool bma423_set_double_tap_interrupt_enabled(bool enabled);
bool bma423_set_step_counter_interrupt_enabled(bool enabled);
bool bma423_read_irq_status(Bma423IrqStatus* status);
bool bma423_read_accel(Bma423AccelSample* sample);
bool bma423_read_step_count(uint32_t* step_count);
```

Current ISR routing shape relevant to motion:

```cpp
enum class InterruptSource : uint8_t {
  Touch,
  Rtc,
  Pmu,
  Motion,
};
```

### 3. Contracts

- `bsp_bma423` owns BMA423 probe, Bosch config-blob upload, accel configuration, interrupt-pin configuration, raw IRQ status reads, and accel sample reads
- `bsp_bma423` must use the shared `bsp_bus_i2c` gatekeeper on GPIO `10/11`
- `bsp_bma423` must not decide wrist-wake policy, step semantics, activity semantics, or display behavior
- `bsp_bma423` may depend on Bosch private driver files inside BSP, but Bosch types and raw register policy must not leak into app-facing headers beyond narrow BSP-owned result structs
- `bsp_isr` owns GPIO edge routing; for the T-Watch S3 motion pin on GPIO `14`, the GPIO route must use `GPIO_INTR_POSEDGE`
- init accepts chip id `0x11` and `0x13`, because local board references disagree and the bring-up goal is to validate the shipped hardware rather than enforce a premature variant assumption
- T-Watch S3 boards reporting chip id `0x13` must still use the BMA423-compatible config blob and TTGO feature-page layout rather than Bosch `bma425` semantics
- init configures the shared hardware baseline:
  - Bosch feature blob uploaded successfully
  - accel enabled
  - range `4g`
  - ODR `200 Hz`
  - INT1 active-high edge-triggered push-pull output
- current proven-good interrupt source on the investigated board is `accel_data_ready` on `INT1`
- current unresolved feature-engine interrupt sources on the investigated board are:
  - any-motion
  - double-tap
  - step counter / pedometer
- current feature-page bring-up follows the T-Watch S3 / TTGO `0x13` layout for:
  - any/no-motion select + axes bytes at offsets `0x01` / `0x03`
  - step counter bytes at offsets `0x36` / `0x37`
  - double-tap enable byte at offset `0x38`
  - tilt enable byte at offset `0x3A`
- step-counter / any-motion / double-tap helper APIs remain diagnostic-only for now:
  - config-side state can be written coherently
  - on-device output-side feature IRQs remained dead during current hardware validation
  - app code must not treat those helpers as product-ready motion signals
- axis orientation for returned samples must be normalized in `bsp_bma423` so app code does not duplicate T-Watch S3 remap knowledge
- `bma423_set_accel_data_ready_interrupt_enabled()` is the preferred diagnostic interrupt because it is proven on hardware
- feature-engine helper APIs exist only as narrow hardware capabilities for future investigation; BSP does not decide what a successful motion means for UX

### 4. Validation & Error Matrix

| Situation | Expected Behavior | Wrong Behavior |
|-------|---------|-------------|
| Shared I2C is ready and the chip responds | `bma423_init()` returns `Ok` and logs chip id plus motion IRQ pin | app probes the chip directly or infers readiness from the GPIO line |
| Bosch config blob upload fails | init returns `TransportError` and logs the failing driver step | BSP silently falls back to fake feature support |
| App wants a hardware-proven interrupt source | app enables `bma423_set_accel_data_ready_interrupt_enabled(true)` | BSP auto-starts unresolved feature-engine motion semantics on boot |
| Motion IRQ fires | `SystemTask` reads `Bma423IrqStatus` and `Bma423AccelSample` in task context | ISR performs I2C reads or UI actions |
| App experiments with any-motion / double-tap / step counter | logs and conclusions must treat them as unresolved diagnostics | code or docs present them as validated product behavior |

### 5. Good/Base/Bad Cases

#### Good

- BSP exposes readiness, narrow interrupt control, raw IRQ facts, and accel samples
- app keeps policy out of BSP and treats unresolved feature-engine helpers as diagnostics

#### Base

- current baseline is suitable for raw accel work or software-side motion algorithms on ESP32

#### Bad

- mapping motion IRQ directly to "wake screen" or "raise wrist" inside BSP
- exposing Bosch `bma4_dev` or raw feature-page register handling to app code
- documenting any-motion / double-tap / pedometer as solved without matching hardware evidence
- duplicating T-Watch S3 axis remap logic in multiple app files

### 6. Tests Required

- boot log must show:
  - `bsp_bma423: bma ready: chip=... irq=14 ... feature_layout=ttgo_0x13 step_irq=direct_feature_page`
  - `bsp_isr: centralized isr routing ready: ... motion=14(posedge)`
- if `accel_data_ready` is enabled for diagnostics, app log must show raw IRQ status plus accel sample in mg
- any-motion / double-tap / step-counter experiments must be documented as unresolved if hardware still produces no IRQ or no feature output
- PMU, RTC, touch, and display flows must remain functional after BMA423 bring-up

### 7. Wrong vs Correct

#### Wrong

```cpp
// BSP jumps directly to product meaning
if (motion_irq_asserted()) {
  wake_display();
}
```

#### Correct

```cpp
(void) bsp::bma423_set_accel_data_ready_interrupt_enabled(true);

// Later, in SystemTask task context:
bsp::Bma423IrqStatus irq_status {};
bsp::Bma423AccelSample accel {};
(void) bsp::bma423_read_irq_status(&irq_status);
(void) bsp::bma423_read_accel(&accel);
```
