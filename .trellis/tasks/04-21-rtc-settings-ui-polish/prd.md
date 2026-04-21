# RTC settings UI polish

## Goal

收掉 RTC 手动校时设置页的两个已知 UI 问题，让用户能更清楚地看到当前编辑焦点，并保证日期时间内容始终是页面视觉主体。

## Requirements

- 保持现有 RTC 写入事件链路不变
- 只修改 `DisplayTask` 内部的 RTC 设置页表现层
- 当前编辑字段必须有明显的视觉反馈，用户能区分 year / month / day / hour / minute
- 日期时间主内容不能再被底部控制按钮挤压或遮挡
- Save / Cancel / 返回 watchface 的现有行为不能回归

## Acceptance Criteria

- [ ] RTC 设置页进入后，当前选中字段具备清晰的高亮或焦点反馈
- [ ] 切换字段时，焦点反馈同步更新，且不会残留在旧字段上
- [ ] 编辑中的日期时间文本在页面中保持清晰、突出，不被控制按钮遮挡
- [ ] 不修改 `SystemTask` / `bsp_rtc` / RTC set request contract
- [ ] 现有保存、取消、返回表盘流程保持可用

## Technical Notes

- 目标修改文件预计集中在 `main/app/src/app_display.cpp`
- 相关 follow-up 已记录在：
  - `.trellis/tasks/archive/2026-04/04-20-rtc-manual-time-set-settings-entry/prd.md`
  - `.trellis/workspace/en/journal-1.md`
