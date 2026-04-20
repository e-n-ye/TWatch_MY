# RTC manual time set settings entry

## Goal

补齐 RTC 写入能力，并通过一个最小设置页提供手动校时入口。UI 只负责编辑候选时间并发出请求，真正的 RTC 写入、回读校验和时间状态发布都由 `SystemTask` 统一拥有。

## Requirements

* 新增 `bsp_rtc` 的时间写入能力
* 手动校时必须通过 app-owned 事件流进入 `SystemTask`
* UI 不允许直接调用 `bsp_rtc::rtc_write_time(...)`
* 新增一个最小设置页，至少能完成：
  * 从 watchface 进入
  * 编辑年、月、日、时、分
  * 保存
  * 取消 / 返回
* 保存后由 `SystemTask` 执行：
  * 参数解码
  * RTC 写入
  * RTC 回读确认
  * 发布新的时间摘要

## Acceptance Criteria

* [ ] `bsp_rtc` 提供稳定的 `rtc_write_time(...)`
* [ ] `SystemTask` 能处理显式的 RTC set request
* [ ] 手动设置后，watchface 上显示的新时间与写入值一致
* [ ] UI 层不直接依赖 BSP 头或 RTC 写入 API
* [ ] 设置页可进入、可保存、可取消

## Technical Approach

### 1. Write path

* 在 `bsp_rtc` 中新增 `rtc_write_time(const RtcDateTime&)`
* 使用与读路径一致的 I2C gatekeeper，不新增旁路

### 2. App event path

* 新增系统事件 `RtcSetRequested`
* 事件值使用紧凑编码，携带：
  * year offset
  * month
  * day
  * hour
  * minute
* `SystemTask` 解码后补 `second = 0`
* `SystemTask` 写 RTC 后立刻回读，成功则刷新 app-owned RTC cache 并广播到 display

### 3. UI path

* `DisplayTask` 新增一个最小 `Settings` 页面
* 该页面内部维护一个编辑缓冲，不写硬件
* 点击 Save 时，向 `SystemTask` 发送 `RtcSetRequested`
* 点击 Cancel 或边缘返回时，不产生硬件副作用

## Decision

**Context**: 当前还没有 Wi-Fi、BLE、或完整设置体系，但产品又需要一个接近真实使用场景的校时入口。

**Decision**:

* 本轮不接 Wi-Fi/NTP 或 BLE
* 先完成 `RTC write + minimal settings page`
* 该设置页作为后续更完整 Settings 体系的起点

**Consequences**:

* 当前能较小范围完成“产品可用”的校时闭环
* 后续 Wi-Fi / BLE 同步只需要复用 `RtcSetRequested`，不必重做写链路

## Out of Scope

* Wi-Fi/NTP 同步
* BLE 手机同步
* 完整多级设置菜单体系
* 秒级编辑
* RTC IRQ / alarm

## Technical Notes

* Current active RTC read path already exists in:
  * `main/bsp/include/bsp_rtc.h`
  * `main/bsp/src/bsp_rtc.cpp`
  * `main/app/src/app_system_task.cpp`
  * `main/app/src/app_display.cpp`

## Manual Validation Notes - 2026-04-20

### Confirmed Working

* RTC manual set flow is working end to end.
* Settings page can emit `RtcSetRequested`.
* `SystemTask` writes PCF8563, reads back, verifies, and returns to watchface.
* Watchface time refreshes correctly after save.
* Representative serial log:
  * `rtc set requested: reason=rtc_set_requested value=2026-04-20 22:53`
  * `bsp_rtc: rtc write: 2026-04-20 22:53:00 weekday=1`
  * `app_system: rtc set applied: reason=rtc_set_requested value=2026-04-20 22:53:00`

### Follow-up UI Issues

* The settings editor does not clearly show which field is currently selected for editing.
  * User needs stronger visual feedback indicating whether the active target is year, month, day, hour, or minute.
* The main editable date/time content is visually crowded and can be obscured by the control buttons.
  * Layout needs adjustment so the edited value stays prominent and unobstructed.

### Next Session Goal

* Improve the manual time-set UI only:
  * add obvious selected-field highlighting / focus feedback
  * rework settings screen layout so the time content remains the visual priority
