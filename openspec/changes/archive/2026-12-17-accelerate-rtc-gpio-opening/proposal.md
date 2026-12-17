## Why

RTC 的日历、时间滚轮和 GPIO 的两组按钮需要在弹簧启动时准备大面积预览，容易让展开最初几帧间隔过长。

## What Changes

- 测量 Tab5X 两类卡片从点击到首次换帧、快速展开和停稳各阶段的耗时，缩短开卡期间的长帧。
- 允许在必要时使用匹配内容位置的轻量骨架，保持可打断、原有弹簧和停稳后的功能。

## Capabilities

### New Capabilities

无。

### Modified Capabilities

- `peripheral-panels` RTC 和 GPIO 的开卡预览、交接和中断。

## Impact

卡片预览、实机绘制路径和相关回归测试。
