## Why

相机预览和音频波形的外框与内窗圆弧偏心，四角的留白明显比直边厚。GPIO 列表内容重复且滚动时组名会离开屏幕，难以判断当前组还有哪些引脚处于高电平。

## What Changes

- 统一弹出卡片的外圆角，对齐内窗和阴影，保持全屏画幅。
- 固定 GPIO 组名与高电平数量，简化行布局，用开关位置、文字和颜色表示电平。

## Capabilities

### New Capabilities

无。

### Modified Capabilities

- `peripheral-panels` 补充媒体卡片轮廓、GPIO 可见状态与滚动操作。
- `demo-launcher` 约束统一圆角下的卡片阴影。

## Impact

涉及两种板型的共享视图、卡片预览、阴影烘焙和回放。不修改硬件驱动、引脚映射或音视频采集。
