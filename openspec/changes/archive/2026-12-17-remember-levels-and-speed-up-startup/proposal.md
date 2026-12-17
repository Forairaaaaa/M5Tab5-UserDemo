## Why

每次开机都会覆盖用户调过的亮度和音量。按键旋律每按一次便换音。Tab5X 从启动到可以操作主页约需 7 秒。

## What Changes

- 用 NVS 分别保存亮度和音量，静音在重启后也生效。
- 每个旋律音级连续用于两次按键，每次按键只发一个音。
- 根据实机分段计时缩短固件启动，保留两段扇入和开机音的同步关系。

## Capabilities

### New Capabilities

无。

### Modified Capabilities

- `demo-launcher` 启动、主页调节和按键音。

## Impact

两种板型的共享应用、ESP-IDF 固件及回归测试。沿用现有 NVS 分区。
