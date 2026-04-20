# brainstorm: next bsp hardware driver milestone

## Goal

确定 PMU 基线完成后的下一块硬件 / BSP 开发里程碑，优先选择一个既能快速落地、又能为后续系统能力解锁更多空间的模块，按当前仓库的分层约束推进，而不是沿用 TTGO 参考库的单体封装方式。

## What I already know

* 当前仓库已完成的 BSP 模块有：`bsp_board`、`bsp_bus_i2c`、`bsp_isr`、`bsp_lcd`、`bsp_pmu`、`bsp_touch`
* 当前板级定义已经预留了 `rtc_int` 和 `bma423_int`，现有 `BoardConfig` 明确包含 `rtc_int`、`pmu_int`、`bma423_int`
* 当前系统已经有集中式 ISR 路由，日志中也已体现 `rtc=17`、`motion=14` 的路由准备
* Trellis BSP 规范要求：BSP 只暴露硬件能力，不嵌入产品语义或电源策略
* TTGO 参考库中与当前手表核心硬件最相关、但本仓库尚未落地的模块包括：
  * `PCF8563` RTC
  * `BMA423` 运动 / 加速度传感器
  * `DRV2605` 震动马达
  * 内部温度传感器
  * `FFat` / 存储
  * GPS / 扩展外设
* TTGO 参考库初始化顺序里，核心本体设备通常在触摸之后继续初始化：`BMA423 -> PCF8563 -> DRV2605 -> temp sensor`
* TTGO 参考库中，T-Watch S3 变体对应的中断脚定义为：
  * `RTC_INT = 17`
  * `BMA423_INT1 = 14`

## Assumptions (temporary)

* 当前目标是优先把“手表本体板载硬件”驱动完善，而不是先做外接 shield 或 GPS
* 下一阶段应优先选一个边界清晰、可独立验收的 BSP 里程碑，而不是一次并行铺开多个传感器
* 下一块 BSP 应尽量复用现有 `bsp_bus_i2c` 和 `bsp_isr`，避免再引入新的底层基础设施改造

## Open Questions

* `RTC / PCF8563` 首个实现里程碑的范围要收敛到哪一层

## Requirements (evolving)

* 明确当前仓库已完成的 BSP 覆盖范围
* 基于 TTGO 参考库梳理剩余可开发的本体硬件模块
* 给出 2 到 3 个可执行的下一个里程碑候选项，并说明利弊
* 明确下一阶段开发顺序为：
  * 第一优先：`RTC / PCF8563`
  * 第二优先：`DRV2605`
  * 第三优先：`BMA423`
* 保持现有仓库的 BSP 分层和 app 拥有策略，不把 TTGO 的高耦合 API 直接照搬进来
* 下一步围绕 `RTC / PCF8563` 定义一个足够小、可落地的首个实现范围

## Acceptance Criteria (evolving)

* [ ] 明确列出当前已完成 BSP 和剩余关键硬件块
* [ ] 给出至少 3 个候选方向及各自 trade-off
* [x] 选定一个下一里程碑作为实际开发目标
* [x] 该选择能解释“为什么不是另两个先做”
* [ ] 收敛 `RTC / PCF8563` 首个里程碑的 MVP 范围

## Definition of Done (team quality bar)

* 形成一个明确的下一任务目标
* 范围、边界、验收方式足够清楚，可直接进入实现准备
* 与现有 `.trellis/spec/bsp/driver-boundaries.md` 一致
* 不把 app 策略下沉进 BSP

## Research Notes

### Constraints from our repo

* `bsp` 只能提供硬件能力事实，不能直接决定 UI、睡眠、唤醒或产品动作
* 已有公共基础设施足够支持更多 I2C 外设：
  * `bsp_bus_i2c` 负责总线串行化
  * `bsp_isr` 负责集中式中断路由
* 电源 / 生命周期策略已在 app 层集中，适合后续由 `RTC` 或 `BMA423` 只上报“事实事件”

### Remaining hardware blocks from TTGO reference

**RTC / PCF8563**

* 参考点：`SensorPCF8563::begin/init`、`setClockOutput(CLK_DISABLE)`、`attachRTC()`、`readRTC()`
* 价值：补齐真正的手表时钟源，为表盘时间、定时唤醒、后续 sleep/wake 设计提供基础
* 耦合度：低到中，适合做成干净 BSP

**BMA423 motion**

* 参考点：`SensorBMA423::begin/init`、`setRemapAxes(...)`、`readIrqStatus()`
* 价值：解锁抬腕、计步、运动事件、姿态唤醒
* 耦合度：中到高，需要处理中断语义、方向映射、量程、事件配置

**DRV2605 haptics**

* 参考点：`selectLibrary(1)`、`setMode(INTTRIG)`、`useERM()`、`setWaveform()`、`run()`
* 价值：解锁振动反馈，交互收益直接
* 耦合度：低，模块边界清晰

**Temp sensor**

* 价值：实现简单
* 问题：对当前产品主路径帮助有限，优先级不高

**FFat / storage**

* 价值：后续资源管理可能需要
* 问题：不是“板级硬件驱动”第一优先，且容易把范围带进文件系统和资源策略

**GPS / shield**

* 问题：更像扩展件，不适合作为当前本体 BSP 完整化的下一步

### Feasible approaches here

**Approach A: RTC / PCF8563 first** (Recommended)

* How it works:
  * 新增 `bsp_rtc`，只暴露时间读写、时间有效性、IRQ / alarm 事实
  * 复用现有 I2C gatekeeper 和 ISR 路由
  * app 后续可在不改 BSP API 的情况下接入表盘时间同步、定时唤醒、sleep policy
* Pros:
  * 手表属性最强，产品价值高
  * 模块边界干净，适合先立 BSP 模式
  * 现有仓库已经预留 `rtc_int`
  * 为后续低功耗 / 定时唤醒提供基础设施
* Cons:
  * 需要明确 RTC 与系统时钟谁是源、谁负责同步
  * 若要立刻做 alarm / wake，会牵到后续 app 生命周期设计

**Approach B: BMA423 first**

* How it works:
  * 新增 `bsp_motion` 或 `bsp_bma423`，先做基础 init、IRQ status、加速度读取
  * 后续再接产品级手势或抬腕策略
* Pros:
  * 也是核心手表硬件
  * 对交互和运动能力帮助大
* Cons:
  * 语义面更宽，容易过早进入产品策略讨论
  * 轴映射、中断源、配置项都比 RTC 更复杂
  * 更适合在 RTC 之后推进

**Approach C: DRV2605 first**

* How it works:
  * 新增 `bsp_haptics`，提供 init、可用性检测、预定义 effect 播放或原始 waveform 触发
* Pros:
  * 实现收敛，容易做成一个干净的小里程碑
  * 用户感知明显
* Cons:
  * 对系统基础能力提升有限
  * 不如 RTC 那样能解锁后续时间 / 唤醒链路

## Expansion Sweep

### Future evolution

* `RTC` 后续可自然扩展到时间同步、闹钟、deep sleep 唤醒源
* `BMA423` 后续可扩展到抬腕亮屏、计步、运动检测
* `DRV2605` 后续可扩展到统一触觉反馈策略

### Related scenarios

* 任一新 BSP 都应复用现有 `bsp_bus_i2c` 和 `bsp_isr`
* 新驱动应提供 app 可消费的“事实”，而不是直接驱动 watchface 或 power state

### Failure & edge cases

* 设备缺失或探测失败时，BSP 应明确暴露 `available=false` 或 init error
* 热插拔通常不适用于这些板载器件，但初始化失败、总线冲突、IRQ 误触发都需要日志可见
* 若先做 `RTC`，要避免一开始把“时间同步策略”做得过宽

## Decision (ADR-lite)

**Context**: PMU 基线与 power off / restart 已完成，当前希望逐步完成剩余板载硬件 BSP，并从 TTGO 参考库中挑选最适合下一阶段的模块。

**Decision**: 已确认下一阶段开发顺序为 `RTC / PCF8563` -> `DRV2605` -> `BMA423`。

**Consequences**:

* 好处是先完成一个高价值、边界清晰、可为后续系统能力打底的模块
* `DRV2605` 放在第二优先级，适合作为 RTC 完成后的快速交互增强里程碑
* `BMA423` 放到第三优先级，避免当前阶段过早进入姿态、抬腕、计步等更宽的产品策略
* 风险是若 RTC 范围失控，可能过早牵出系统时间同步和 sleep policy；因此 MVP 应先限制在“驱动 + 读写时间 + IRQ/alarm 事实”层

## Out of Scope (explicit)

* 本轮不同时并行实现多个剩余硬件模块
* 本轮不优先做 GPS / shield / 文件系统
* 本轮不把 TTGO 单体库 API 直接移植进现有工程
* 若选择 RTC，本轮不默认连带做完整 NTP、时区、闹钟 UX、深睡眠策略

## Technical Approach

先通过 brainstorm 锁定一个下一个 BSP 里程碑，再围绕该模块单独建立实现任务。优先级建议为：

1. `RTC / PCF8563`
2. `DRV2605`
3. `BMA423`

若用户确认 `RTC`，下一步实现任务应聚焦：

* `bsp_rtc` 模块边界设计
* 初始化与探测
* 时间读写最小 API
* IRQ / alarm 事实接口
* 与 app 层的最小接入点

## Technical Notes

* Current BSP files:
  * `main/bsp/include/bsp_board.h`
  * `main/bsp/include/bsp_bus_i2c.h`
  * `main/bsp/include/bsp_isr.h`
  * `main/bsp/include/bsp_lcd.h`
  * `main/bsp/include/bsp_pmu.h`
  * `main/bsp/include/bsp_touch.h`
* TTGO reference files inspected:
  * `D:\MY_Desk\esp32\Twatch\TTGO_TWatch_Library-t-watch-s3\src\LilyGoLib.cpp`
  * `D:\MY_Desk\esp32\Twatch\TTGO_TWatch_Library-t-watch-s3\src\LilyGoLib.h`
  * `D:\MY_Desk\esp32\Twatch\TTGO_TWatch_Library-t-watch-s3\src\utilities.h`
* Relevant Trellis specs:
  * `.trellis/spec/bsp/driver-boundaries.md`
  * `.trellis/spec/app/power-lifecycle.md`
