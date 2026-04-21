# brainstorm: display architecture reorganization

## Goal

围绕当前 `app_display.cpp` 过度膨胀、页面手势行为复用不一致、文件职责边界失真等问题，重新设计显示层和相关应用层文件组织，使项目重新回到“可维护、可扩展、页面能力可复用”的方向，并为后续继续增加页面/交互留出稳定结构。

## What I already know

* 用户已明确指出两个核心问题：
  * 设置页左边缘右滑返回仍然生效，但没有对应视觉反馈
  * 当前项目文件组织已经背离最初“可维护、可拓展”的设想，希望参考 `D:\MY_Desk\esp32\Twatch\InfiniTime-main` 重新整理
* 当前仓库 `main/app/` 只有 3 个实现文件：
  * `main/app/src/app_display.cpp`
  * `main/app/src/app_system.cpp`
  * `main/app/src/app_system_task.cpp`
* 当前 `main/CMakeLists.txt` 直接硬编码 `app_display.cpp` 等源文件，没有更细的显示层目录拆分
* 当前 `app_display.cpp` 同时承担了：
  * LVGL 初始化与运行时
  * 屏幕对象创建
  * watchface 页面
  * power menu 页面
  * settings 页面
  * RTC 设置页 picker modal
  * touch 读取
  * edge swipe 导航行为
  * edge swipe 视觉反馈
* 设置页右滑返回“行为存在但视觉反馈缺失”的直接原因已经确认：
  * `is_edge_back_enabled()` 允许 `ScreenKind::Settings`
  * 但 `update_edge_swipe_visuals()` / `clear_edge_swipe_visuals()` 只操作 `power_menu_content_` 和 `power_menu_edge_hint_`
  * 也就是说，当前手势行为逻辑是跨页面复用的，但视觉对象没有抽象成通用页面能力
* InfiniTime 的显示层结构明显更细：
  * `src/displayapp/DisplayApp.*`
  * `src/displayapp/screens/...`
  * `src/displayapp/widgets/...`
  * `src/displayapp/Messages.h`
  * 显示应用、页面实现、复用控件、消息契约是分层组织的

## Assumptions (temporary)

* 本轮目标不是“完全照搬 InfiniTime”，而是提炼适合当前 ESP-IDF + Trellis 分层的重组方案
* `app_display.cpp` 应该被拆分，但不应打破现有 `app` / `bsp` / `utils` / `components` 的层次边界
* 手势返回行为与视觉反馈应当抽象成“页面可选能力”或“共享 UI 容器能力”，而不是继续散落在某个页面实现里

## Open Questions

* None for MVP scope definition

## Requirements (evolving)

* 明确当前显示层和应用层的职责错位点
* 明确为什么当前手势复用做成了“行为共享、视觉不共享”
* 参考 InfiniTime，但给出适合本项目的目录与职责边界方案
* 给出 2 到 3 种可执行的重组路径，并说明 trade-off
* 收敛一个可落地的 MVP 重组范围，避免一次性重构过宽
* 本轮已确认优先做：
  * 方案 1：物理拆分 UI，把 `Watchface`、`Settings`、`PowerMenu` 拆成独立 screen 类
  * 方案 2：在拆分过程中梳理 Display-facing Contract，把 UI 层与 `app_system` 的黏连点提纯成清晰接口

## Acceptance Criteria (evolving)

* [ ] 明确列出当前 `app_display.cpp` 中至少 4 类不同职责，并说明为什么不该继续堆在一个文件里
* [ ] 给出至少 2 种显示层/页面层重组方案及各自 trade-off
* [ ] 明确共享手势返回能力未来应放在哪一层负责
* [ ] 形成一个可以直接进入实现阶段的 MVP 重组计划

## Definition of Done (team quality bar)

* 重组目标、目录边界、共享能力归属都清楚
* MVP 范围和 out-of-scope 明确
* 后续实现拆分顺序可以直接进入 task workflow
* 不引入新的跨层职责混乱

## Out of Scope (explicit)

* 本轮不直接开始完整重构实现
* 本轮不把所有 app/system/BSP 文件一起推倒重来
* 本轮不默认照抄 InfiniTime 的全部目录设计

## Technical Notes

* Current app files:
  * `main/app/src/app_display.cpp`
  * `main/app/src/app_system.cpp`
  * `main/app/src/app_system_task.cpp`
* Current app headers:
  * `main/app/include/app_display.h`
  * `main/app/include/app_events.h`
  * `main/app/include/app_system.h`
  * `main/app/include/app_system_task.h`
* Current build registration:
  * `main/CMakeLists.txt`
* Confirmed gesture-visual mismatch points:
  * `main/app/src/app_display.cpp` `is_edge_back_enabled()`
  * `main/app/src/app_display.cpp` `update_edge_swipe_visuals()`
  * `main/app/src/app_display.cpp` `clear_edge_swipe_visuals()`
* InfiniTime display-side reference areas inspected:
  * `D:\MY_Desk\esp32\Twatch\InfiniTime-main\src\displayapp\DisplayApp.*`
  * `D:\MY_Desk\esp32\Twatch\InfiniTime-main\src\displayapp\screens\`
  * `D:\MY_Desk\esp32\Twatch\InfiniTime-main\src\displayapp\widgets\`

## Research Notes

### Current display-side responsibility collapse

`main/app/src/app_display.cpp` currently mixes at least these responsibilities:

* display task runtime and LVGL bootstrap
* page/screen object construction
* page-local interaction behavior
* shared gesture/back-navigation logic
* display-facing queue/message adapter functions exposed to the rest of `app`

This is the main reason the file keeps growing and small page changes routinely touch unrelated code paths.

### Current Display-facing Contract already exists, but is underspecified

Current external display API surface is thin and centralized in:

* `main/app/include/app_display.h`

Current display-facing data contracts are:

* `DisplayPowerSummary`
* `DisplayTimeSummary`

Current display-facing commands are:

* `app_display_start()`
* `app_display_show_watchface(...)`
* `app_display_show_power_menu(...)`
* `app_display_show_settings(...)`
* `app_display_note_sleep(...)`
* `app_display_notify_touch_interrupt(...)`
* `app_display_update_power_summary(...)`
* `app_display_update_time_summary(...)`
* `app_display_notify_rtc_set_failed(...)`

This is a good starting point for a formal Display-facing Contract.

### Current UI/System coupling points

`app_system_task.cpp` talks to display through the facade above and through:

* `UiActionRequested`
* `RtcSetRequested`

This means the current architecture already has a usable contract boundary:

* `SystemTask -> DisplayTask`: display commands + display summaries
* `DisplayTask -> SystemTask`: UI actions + RTC set request

The main problem is that this contract is implemented inline inside `app_display.cpp`, rather than being explicitly separated from page code and gesture code.

### Why edge-swipe behavior exists on Settings but visual feedback is missing

Current behavior split:

* `is_edge_back_enabled()` enables edge-back for `PowerMenu` and `Settings`
* but `update_edge_swipe_visuals()` / `clear_edge_swipe_visuals()` only manipulate:
  * `power_menu_content_`
  * `power_menu_edge_hint_`

So the navigation behavior is treated as shared, but the visual layer is still hardcoded to one page implementation.

### Feasible approaches here

**Approach A: Thin facade + split display internals** (Recommended)

* How it works:
  * keep `app_display.h` as the stable app-facing contract for now
  * introduce internal display folders/files:
    * `display/display_task.*`
    * `display/contracts.*` or `display/display_contracts.h`
    * `display/gestures/edge_back_gesture.*`
    * `display/screens/watchface_screen.*`
    * `display/screens/power_menu_screen.*`
    * `display/screens/settings_screen.*`
  * move page construction/render/update logic into per-screen classes
  * make edge-back gesture a reusable page capability, not a power-menu-only visual trick
* Pros:
  * lowest migration risk
  * `app_system_task.cpp` call sites can stay mostly stable
  * good first step toward a cleaner display module
* Cons:
  * temporary naming may still carry old `app_display_*` legacy surface

**Approach B: New display module surface + adapter shim**

* How it works:
  * create a new display-facing contract namespace/module immediately
  * leave `app_display.h` as a thin compatibility wrapper during migration
  * gradually move callers to the new contract names
* Pros:
  * cleaner end-state API sooner
  * makes module ownership more explicit
* Cons:
  * slightly more migration work in this phase
  * more rename churn during the same refactor

## Decision (ADR-lite)

**Context**: 用户已经确认这轮重组优先目标是“物理拆分 UI”和“梳理 Display-facing Contract”，而不是一次性重整整个 app。

**Decision**: 当前推荐以 `Approach A: Thin facade + split display internals` 作为 MVP 重组方向，在内部完成 `screen / gesture / task / contract` 拆分，同时先保留一个薄的 app-facing 显示 facade。

**Consequences**:

* 可以先控制重构风险，把改动主要限制在显示层实现内部
* `SystemTask` 与显示层的交互会更清晰，但不必在同一轮引入大规模改名
* 后续若确认模块边界稳定，再把 facade 名称升级为更准确的 display module surface
* 用户已明确要求把“机制重构”和“命名/调用替换”拆成两个独立 PR：
  * 本轮 PR：只做内部重组与契约抽取，保留旧的 `app_display_*` 对外壳
  * 后续 PR：在新机制稳定后，再做无脑接口重命名和调用替换

## Technical Approach

建议的 MVP 目标结构：

* `main/app/include/app_display.h`
  * 保留为旧壳子 facade，不在本轮重命名
* `main/app/include/display/display_contracts.h`
  * 放 `DisplayPowerSummary` / `DisplayTimeSummary` / display-facing command types
* `main/app/include/display/screen.h`
  * 定义 `Screen` 基类或接口
  * 明确 `Show()` / `Hide()` / `Update()` / 根 `lv_obj_t*` 的持有权与生命周期
* `main/app/include/display/display_app.h`
* `main/app/src/display/display_app.cpp`
  * 新显示模块入口，包住 LVGL runtime 和 screen manager 组装
* `main/app/include/display/screen_manager.h`
* `main/app/src/display/screen_manager.cpp`
  * screen 注册、切换、共享显示状态
* `main/app/include/display/gestures/edge_back_gesture.h`
* `main/app/src/display/gestures/edge_back_gesture.cpp`
  * 通用左边缘右滑行为 + 通用视觉反馈容器
* `main/app/include/display/screens/watchface_screen.h`
* `main/app/src/display/screens/watchface_screen.cpp`
* `main/app/include/display/screens/power_menu_screen.h`
* `main/app/src/display/screens/power_menu_screen.cpp`
* `main/app/include/display/screens/settings_screen.h`
* `main/app/src/display/screens/settings_screen.cpp`

建议拆分顺序：

1. `Base Contracts`
   * 抽 `display_contracts.h`
   * 定义 `Screen` 基类/接口
   * 明确 `Show()` / `Hide()` / `Update()` 与根 `lv_obj_t*` 生命周期归属
2. `Managers`
   * 基于 `Screen` 契约实现 `ScreenManager`
   * 支持 `Push / Pop / Replace` 与页面内存回收
   * 实现 `DisplayApp`，整合 manager 并提供统一 update pump
3. `Implementation`
   * 拆 `WatchfaceScreen`
   * 拆 `PowerMenuScreen`
   * 拆 `SettingsScreen`
   * 抽 `GestureDetector` / `edge_back_gesture`
   * 将左边缘右滑行为与视觉反馈做成通用能力，并注入需要的 screen 或 manager
4. `Facade & Cleanup`
   * 在 `app_display.cpp` 内部实例化 `DisplayApp`
   * 对接旧的 `app_display_*` 外观接口
   * 更新 `main/CMakeLists.txt` 与 include 路径

## Implementation Plan (small PRs)

* PR1: `Base Contracts`
  * 建 `display_contracts.h`
  * 建 `screen.h`
  * 锁定 screen 生命周期和根对象 ownership
* PR2: `Managers`
  * 建 `ScreenManager`
  * 建 `DisplayApp`
  * 保留旧 `app_display_*` facade，不改外部调用点
* PR3: `Screens`
  * 拆 `WatchfaceScreen / PowerMenuScreen / SettingsScreen`
  * 让 `ScreenManager` 接管页面切换
* PR4: `Gestures + Cleanup`
  * 抽 `GestureDetector / edge_back_gesture`
  * 统一手势行为和视觉反馈
  * 更新 `CMakeLists.txt`、include 路径和回归验证
