# Bus Gatekeeper

## Principle

Shared buses should have one obvious owner.

## Default Rule

For shared I2C or SPI buses used by multiple logical modules, prefer a gatekeeper
task, serialized worker, or equivalent single ownership model over scattered ad hoc
transactions.

This is the default policy for this project, especially for I2C.

## Why

- avoids timing races
- keeps retries and recovery logic in one place
- makes tracing easier
- reduces priority inversion surprises

## Mandatory Cases

Use a gatekeeper-style design when any of the following is true:

- 2 or more tasks may touch the same bus
- transactions need retries, reset, or recovery handling
- one device can stall or corrupt the bus for others
- timing failures would be hard to debug after integration

## Preferred Ownership Model

- one BSP-owned queue per shared bus
- one bus worker task or serialized executor
- request structs owned by BSP contract definitions
- upper layers submit requests, but do not perform raw bus sequencing

## Recommended Request Shape

Each request should make these fields explicit:

- target device
- operation kind: read, write, write-read
- register or command bytes
- data buffer and length
- timeout
- optional completion path: blocking reply, callback, notification, or response queue
- status/result code

If dynamic buffers are used, ownership must be documented in the request contract.

## Error Handling Rules

- retries belong in the bus owner, not scattered in clients
- bus reset and recovery policy belongs in the bus owner
- the caller should receive a transport result, not infer failure from side effects
- timeout values should be chosen by contract, not hidden in driver internals

## Allowed Escape Hatch

If a direct synchronous model is used instead of a task-based gatekeeper, all of
the following must still be true:

- one BSP module still owns serialization
- retry and recovery policy is still centralized
- upper layers still cannot interleave ad hoc transactions
- the exception is documented in the BSP module header and spec

## What App And Components May See

Upper layers may know:

- device-level operations such as `ReadAccelSample()` or `RtcSetTime()`
- domain-friendly result codes
- whether an operation is sync or async

Upper layers must not know:

- bus reset sequences
- raw arbitration details
- per-device recovery hacks for unrelated devices

## Review Checklist

- [ ] Is there exactly one obvious owner of the bus?
- [ ] Are retries and recovery centralized?
- [ ] Can two unrelated tasks race this bus?
- [ ] Does any component or app code construct raw bus transactions directly?
- [ ] Is timeout behavior explicit?

## Anti-Patterns

- multiple components calling raw bus APIs independently
- each driver inventing its own retry and recovery rules
- business-layer code constructing bus transactions directly
- a gatekeeper task that still exposes raw bus handles for bypass paths

## Scenario: Dedicated Touch Bus On T-Watch S3

### 1. Scope / Trigger

- Trigger: adding or modifying the FT6X36 touch path on TTGO T-Watch S3
- Trigger: deciding whether a device should use `bsp_bus_i2c` or a dedicated bus owner
- Scope: board-specific exception where the touch controller is on a physically separate I2C bus

### 2. Signatures

Board pins and bus ownership for this project:

```cpp
// Shared sensor/PMU I2C
board.i2c_sda = 10;
board.i2c_scl = 11;

// Dedicated touch I2C
board.touch_sda = 39;
board.touch_scl = 40;
board.touch_int = 16;
```

Touch BSP entry points:

```cpp
bool touch_init();
bool touch_is_ready();
bool touch_irq_is_asserted();
bool touch_read_sample(TouchSample* sample);
```

### 3. Contracts

- `bsp_bus_i2c` owns only the shared I2C bus on GPIO `10/11`
- `bsp_touch` owns the FT6X36 bus on GPIO `39/40` and must not submit transactions through `bsp_bus_i2c`
- the exception is allowed because the bus is physically separate, not because touch is "special"
- `touch_irq_is_asserted()` reports the raw active-low IRQ level on GPIO `16`
- `touch_read_sample()` returns a narrow hardware fact:
  - `pressed`
  - `x`
  - `y`
  - `points`
- `bsp_touch` must not decide screen navigation, wake policy, or gesture meaning

### 4. Validation & Error Matrix

| Situation | Expected Behavior | Wrong Behavior |
|-------|---------|-------------|
| FT6X36 is wired on `39/40` | `bsp_touch` initializes `I2C_NUM_1` locally and reads samples | touch is routed through shared `10/11` gatekeeper bus |
| touch IRQ is low | app may poll `touch_read_sample()` | BSP directly interprets the touch as "back" or "wake" |
| touch controller probe fails | `touch_init()` returns `false`, app may log degraded UI input | BSP silently retries forever in app context |
| no touch points | `touch_read_sample()` returns `true` with `pressed=false` | caller must infer release from I2C failure |

### 5. Good/Base/Bad Cases

#### Good

- PMU and touch run on independent buses with no cross-device arbitration coupling
- app sees only `TouchSample` and IRQ facts

#### Base

- shared bus keeps gatekeeper ownership for PMU and future sensors
- touch owns a dedicated synchronous bus wrapper because no cross-task sharing exists on `39/40`

#### Bad

- forcing FT6X36 onto `bsp_bus_i2c` just to keep one abstraction shape
- exposing raw `i2c_port_t` or register details upward to `app`

### 6. Tests Required

- boot log must show:
  - `bsp_bus_i2c: i2c gatekeeper ready: sda=10 scl=11`
  - `bsp_touch: ft6x36 ready: ... i2c=39/40`
- touch interaction must still work while PMU button interrupts are active
- no app code should call raw I2C APIs for FT6X36 directly

### 7. Wrong vs Correct

#### Wrong

```cpp
// app or component constructs FT6X36 register transactions through shared bus owner
bsp::bus_i2c_submit(ft6x36_req);
```

#### Correct

```cpp
// app consumes only touch facts
if (bsp::touch_irq_is_asserted()) {
  bsp::TouchSample sample {};
  bsp::touch_read_sample(&sample);
}
```
