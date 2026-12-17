## Why

目前所有卡片用同一个矩形插值展开，入口位置只影响平移。先在 Tab5X Web 上确认远端先展开、近端稍后跟上的效果，再在 Tab5X 实机上对照原有卡片。

## What Changes

- 用 RTC、SD Card 和 Camera 对比斜向、纵向和横向展开。
- 保留原弹簧、背景、停稳布局和打断操作，不增加页面控件。

## Capabilities

### New Capabilities

无。

### Modified Capabilities

- `peripheral-panels` 在 Tab5X Web 和实机上试用随入口位置变化的卡片轮廓。

## Impact

只在 Tab5X Web 和 Tab5X 固件启用。保留原生显示同步、阴影、相机采集时序和旧 Tab5 的矩形路径。
