## Why

目前所有卡片用同一个矩形插值展开，入口位置只影响平移。先在 Tab5X Web 上确认远端先展开、近端稍后跟上的效果，再在 Tab5X 实机上对照原有卡片。

## What Changes

- 用 RTC、SD Card 和 Camera 确认方向和性能后，将效果推广到全部主页卡片。
- 让骨架和正式内容共用主要区域的位置、尺寸和颜色，减小切换时的视觉变化。
- 保留原弹簧、背景、停稳布局和打断操作，不增加页面控件。

## Capabilities

### New Capabilities

无。

### Modified Capabilities

- `peripheral-panels` 在 Tab5X Web 和实机上使用随入口位置变化的卡片轮廓。

## Impact

只在 Tab5X Web 和 Tab5X 固件启用。保留原生显示同步、阴影、相机采集时序和旧 Tab5 的矩形路径。
