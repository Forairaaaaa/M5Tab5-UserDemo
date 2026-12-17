## Why

现有标识的两段原位淡入让型号晚于主体出现。希望整枚标识像早期 Windows Phone 的翻页动效一样扇入，在一个动作中同时呈现品牌和型号。

## What Changes

- 启动时把字标合成一张图，复用主页的透视轨迹和时长，按字标尺寸展开。
- 版本号留在原位。保持原有字标、开机音、白底停留和主页展开。

## Capabilities

### New Capabilities

无。

### Modified Capabilities

- `demo-launcher` 两种板型的开机标识入场。

## Impact

共享启动视图、标识投影、浏览器预览和回归测试。
