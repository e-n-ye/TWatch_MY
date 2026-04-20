# RTC BSP + minimal app wiring

## Goal

新增 `bsp_rtc` 以读取 PCF8563 时间，并将时间快照按事件驱动方式送入 `SystemTask`，再桥接到显示层。MVP 不做 RTC IRQ / alarm，不允许 UI 直接读取 RTC 或调用 BSP。

## Requirements

* 新增 `bsp_rtc`，只负责 PCF8563 的 I2C 初始化、探测与时间读取
* BSP 不承载 UI 语义、时区策略、闹钟策略或系统生命周期策略
* app 层必须把 RTC 数据送入 `SystemTask` 的 app-owned 状态
* 周期性时间读取必须是非阻塞、事件驱动的
* UI 只能通过事件桥接获得时间摘要，不能直接拉取 `bsp_rtc`

## Acceptance Criteria

* [ ] `bsp_rtc` 可完成探测与时间读取
* [ ] `SystemTask` 能在启动后拿到首个 RTC 时间快照
* [ ] 之后每秒触发一次时间刷新请求，不依赖 UI 主循环
* [ ] 时间变化后，会以显示层事件推送到 `DisplayTask`
* [ ] UI 不存在任何直接调用 `bsp_rtc` 或 `get time` 的路径

## Technical Approach

### 1. BSP boundary

`bsp_rtc` 只暴露硬件事实，例如：

* `rtc_init()`
* `rtc_read_time(...)`
* 可选的 `rtc_is_available()` 或状态结构

不做：

* IRQ 路由
* alarm 语义
* UI 格式化
* 系统时钟同步策略

### 2. Periodic scheduling

本轮选择：**FreeRTOS Software Timer -> post system event -> SystemTask reads RTC**

具体做法：

* 新建 1Hz software timer
* timer callback 不读 I2C，不直接碰 `bsp_rtc`
* timer callback 只向 `SystemTask` 队列投递一个轻量事件，例如 `RtcPollRequested`
* `SystemTask` 收到后，在任务上下文里调用 `bsp_rtc`

选择原因：

* 不新增独立 `TimeService` task，保持当前“`SystemTask` 作为 app orchestration owner”的结构
* 不把周期更新绑死在 `xQueueReceive(..., timeout)` 的空闲超时上，避免在高事件密度下 RTC 更新被饿死
* timer callback 很轻，不阻塞，也不把 I2C 放进 timer service 上下文

### 3. Event routing

遵循现有 message-contract 分层，不搞一个跨层大一统 enum：

* `SystemTask` 队列事件：`RtcPollRequested`
  * producer: software timer callback
  * consumer: `SystemTask`
* `DisplayTask` 队列事件：`TimeSummaryUpdated`
  * producer: `SystemTask`
  * consumer: `DisplayTask`

`SystemTask` 负责：

* 保存 app-owned 的时间快照缓存
* 比较新旧秒值，避免重复推送
* 将底层时间转换为 UI 需要的轻量 summary

UI / watchface 只处理 `DisplayTask` 收到的时间摘要事件，不直接读 BSP，不向下拉取时间 API。

## Initial Design Decision

**Context**: 用户已明确要求纯 BSP 没有验证价值，本轮必须把 RTC 数据送进系统任务，并且 UI 只能通过事件路径拿时间。

**Decision**:

* 选择 `SystemTask` 而不是新建 `TimeService` task
* 选择 `FreeRTOS Software Timer` 投递 `RtcPollRequested`，而不是依赖某个任务内部的空闲 timeout tick
* 选择 `SystemTask -> DisplayTask` 的显式桥接事件，而不是 UI 直接拉取 RTC 数据

**Consequences**:

* 结构与当前 PMU / Display 的事件驱动模型一致
* 后续若增加 RTC IRQ / alarm，可继续往 `SystemTask` 队列补事件，不必推翻当前结构
* 若未来时间系统变复杂，再考虑从 `SystemTask` 中抽出 `TimeService`

## Out of Scope

* RTC IRQ / alarm
* 时区、NTP、系统时间源仲裁
* deep sleep 唤醒
* BMA423 / DRV2605

## Technical Notes

* Parent task: `.trellis/tasks/04-20-next-bsp-hardware-driver-milestone`
* Relevant existing files:
  * `main/app/include/app_events.h`
  * `main/app/include/app_system_task.h`
  * `main/app/include/app_display.h`
  * `main/app/src/app_system_task.cpp`
