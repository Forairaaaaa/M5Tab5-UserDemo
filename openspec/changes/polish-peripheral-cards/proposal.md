## Why

相机小窗和 I²C 图内的直角与附近圆角控件不协调，GPIO 滑块的两端贴近卡片外沿。电源卡片上的动作靠右堆在一起，部分浅色按钮的白字对比度偏低。

## What Changes

- 为相机内窗、I²C 地址表和 Ext5V 开关补齐抗锯齿圆角。
- 四个电源确认窗采用并列、等宽的取消和确认按钮，沿用各自入口的配色。
- 两个 GPIO 列表独立计算滑块位置，轨道上下避开圆角。

## Capabilities

### New Capabilities

无。

### Modified Capabilities

- `camera-preview` 约束小窗轮廓和全屏边界。
- `peripheral-panels` 补充电源、GPIO 和 I²C 卡片细节。

## Impact

调整两个板型共用的面板绘制、按钮命中和回放测试。保留原图资源、外设命令、手势语义、相机帧所有权和扫描同步。
