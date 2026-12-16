## Why

TAB 上移、型号后缀横移和主页侧向展开连续改变运动方向。先让 TAB 原位淡入，再让型号后缀沿原轨迹渐显，减少连续的方向变化。

## What Changes

- TAB 和版本号原位淡入。5 或 5X 从右侧飞入并同步淡入，接近落点时播放开机音。
- 移除 TAB 的纵向弹簧。沿用后缀的横向弹簧、启动总时长、主页透视和 AP 按需启动。

## Capabilities

### New Capabilities

无。

### Modified Capabilities

- `demo-launcher` 启动标识的出场方式和时序。

## Impact

共用启动视图、启动音触发、两种板型回放以及旧 Tab5 实机验证。
