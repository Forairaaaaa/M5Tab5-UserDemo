## Why

主页时钟按整行文字居中，数字变宽或变窄会带动其余数字和冒号左右移动。逐位翻动时需要固定读数的位置，并正确处理时分秒的进位。

## What Changes

- 让 MooncakeUI NumberFlow 驱动主页时钟，使用 Montserrat 等宽数字，保留原有日期格式和 RTC 设置入口。
- 实时时钟变化时只滚动改变的数位，打开卡片时保留完整读数，返回主页直接显示当前时间。

## Capabilities

### Modified Capabilities

- `demo-launcher` 主页动态仪表中的时钟。

## Impact

共享主页、字体烘焙、设备阴影的绘制编号和三个平台的 MooncakeUI Kit 构建配置。
