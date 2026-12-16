# 桌面视觉对照

每组左右链接分别打开修正后的原版和当前 MooncakeUI 的 1280×720 画面。原版输入和行为对照见[基准](../baseline/README.md)与[面板验收表](../baseline/panels.md)。当前截图来自与正式应用共用代码和资源的回放程序。

表中数值为两张图全屏 RGB 归一化平均绝对误差，使用 ImageMagick 的 `compare -metric MAE` 计算，数值越低越接近。文字可读性、选择状态、热区与硬件命令另行检查。

| 场景 | Tab5 | Tab5X | 检查重点 |
| --- | --- | --- | --- |
| 开机 | [原版](../baseline/tab5/boot.webp) / [新版](tab5-boot.webp) · 0.003% | [原版](../baseline/tab5x/boot.webp) / [新版](tab5x-boot.webp) · 0.004% | 型号后缀、版本、白底 |
| 主页 | [原版](../baseline/tab5/launcher.webp) / [新版](tab5-home.webp) · 0.338% | [原版](../baseline/tab5x/launcher.webp) / [新版](tab5x-home.webp) · 0.344% | 静态电路图、读数、开关和指示箭头 |
| 双 100 | [原版](../baseline/tab5/controls_max.webp) / [新版](tab5-max.webp) · 0.336% | [原版](../baseline/tab5x/controls_max.webp) / [新版](tab5x-max.webp) · 0.342% | 亮度、音量、LCD IC 与上下留白 |
| 热点 | [原版](../baseline/tab5/wifi.webp) / [新版](tab5-wifi.webp) · 0.606% | [原版](../baseline/tab5x/wifi.webp) / [新版](tab5x-wifi.webp) · 0.597% | 按板型选择 SSID，保留地址与天线说明 |
| RTC | [原版](../baseline/tab5/rtc.webp) / [新版](tab5-rtc.webp) · 0.650% | [原版](../baseline/tab5x/rtc.webp) / [新版](tab5x-rtc.webp) · 0.650% | 深色日历、选中日期和三列滚轮 |
| 关机 | [原版](../baseline/tab5/power.webp) / [新版](tab5-power.webp) · 0.601% | [原版](../baseline/tab5x/power.webp) / [新版](tab5x-power.webp) · 0.605% | 倒计时 14 秒、两键与提示 |
| 相机 | [原版](../baseline/tab5/camera_opening.webp) / [新版](tab5-camera_opening.webp) · 0.434% | [原版](../baseline/tab5x/camera_opening.webp) / [新版](tab5x-camera_opening.webp) · 0.435% | 打开提示。实拍方向与色序仍需真机确认 |
| 双麦 | [原版](../baseline/tab5/microphone.webp) / [新版](tab5-microphone.webp) · 0.729% | [原版](../baseline/tab5x/microphone.webp) / [新版](tab5x-microphone.webp) · 0.734% | 两列波形和三秒录音键 |
| 耳机 | [原版](../baseline/tab5/headphone.webp) / [新版](tab5-headphone.webp) · 0.444% | [原版](../baseline/tab5x/headphone.webp) / [新版](tab5x-headphone.webp) · 0.448% | 耳机未连接提示，录音键和波形 |
| 文件 | [原版](../baseline/tab5/sd.webp) / [新版](tab5-sd.webp) · 0.663% | [原版](../baseline/tab5x/sd.webp) / [新版](tab5x-sd.webp) · 0.663% | 目录、文件的颜色和图标，末行和滚动条 |
| 空目录 | [原版](../baseline/tab5/sd_empty.webp) / [新版](tab5-sd_empty.webp) · 0.657% | [原版](../baseline/tab5x/sd_empty.webp) / [新版](tab5x-sd_empty.webp) · 0.658% | 空目录文案和对比度 |
| 内部 I²C | [原版](../baseline/tab5/i2c_internal.webp) / [新版](tab5-i2c_internal.webp) · 0.850% | [原版](../baseline/tab5x/i2c_internal.webp) / [新版](tab5x-i2c_internal.webp) · 0.853% | 内部表和隐藏供电按钮 |
| Port A | [原版](../baseline/tab5/i2c_port_a.webp) / [新版](tab5-i2c_port_a.webp) · 0.826% | [原版](../baseline/tab5x/i2c_port_a.webp) / [新版](tab5x-i2c_port_a.webp) · 0.829% | 外部地址、供电状态 |
| Port A 断电 | [原版](../baseline/tab5/i2c_power_off.webp) / [新版](tab5-i2c_power_off.webp) · 0.980% | [原版](../baseline/tab5x/i2c_power_off.webp) / [新版](tab5x-i2c_power_off.webp) · 0.979% | 地址表已清空，关闭提示仍在屏幕上 |
| GPIO | [原版](../baseline/tab5/gpio.webp) / [新版](tab5-gpio.webp) · 0.480% | [原版](../baseline/tab5x/gpio.webp) / [新版](tab5x-gpio.webp) · 0.475% | 两窗口、M-Bus 列序、引脚编号和 LOW 状态 |
| 音乐 | [原版](../baseline/tab5/music.webp) / [新版](tab5-music.webp) · 0.477% | [原版](../baseline/tab5x/music.webp) / [新版](tab5x-music.webp) · 0.482% | 输出回采图、说明与播放键 |
| RS485 | [原版](../baseline/tab5/rs485.webp) / [新版](tab5-rs485.webp) · 0.497% | [原版](../baseline/tab5x/rs485.webp) / [新版](tab5x-rs485.webp) · 0.500% | 发送回显、端口、波特率和消息按钮 |

## 差异说明

两种板型沿用各自底图和色板。字形栅格、圆角、波形线条和部分居中坐标有细小差异。I²C 的断电图在两版都保留供电提示，基准中之前调高的音量在独立回放中为启动默认值。文件图标为独立绘制的蒙版。另有切到外部天线后的 [Tab5](tab5-antenna.webp) 和 [Tab5X](tab5x-antenna.webp) 画面。

程序构建和回放命令见[验证记录](../verification.md)。硬件未连接，图像对照未覆盖实拍、面板旋转、背光和设备唤醒。
