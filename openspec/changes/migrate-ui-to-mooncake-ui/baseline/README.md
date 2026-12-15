# Tab5 与 Tab5X 移植前视觉基准

基准提交为 `c888efc`，包含 `47f05d0` 和[设计中的基准修正](../design.md)。2026-12-15 从桌面程序的 RGB565 显示缓冲采集，每种板型 17 张 1280×720 无损 WebP。解码后逐张与原始帧比对，像素一致。新界面按同板型、同状态对照，允许字形栅格、抗锯齿和少量位置差异。

[15 个面板的热区和交互](panels.md) · [固件构建与回退](firmware.md) · [移植验证记录](../verification.md)

| Tab5 | Tab5X |
| --- | --- |
| ![Tab5 主页](tab5/launcher.webp) | ![Tab5X 主页](tab5x/launcher.webp) |

## 画面与复现入口

坐标以左上角为原点。每行默认从主页进入，打开后等控件稳定再比较。相机、开机和供电提示按表中时机取帧。

| 画面 | Tab5 | Tab5X | 操作与关注点 |
| --- | --- | --- | --- |
| 开机定格 | [查看](tab5/boot.webp) | [查看](tab5x/boot.webp) | 后缀就位后、进入主页前，核对型号和右下角版本 |
| 主页 | [查看](tab5/launcher.webp) | [查看](tab5x/launcher.webp) | 亮度 100、音量 60，核对电路图、开关、传感器和屏幕 IC |
| 三位数 | [查看](tab5/controls_max.webp) | [查看](tab5x/controls_max.webp) | 点两次音量加号，检查两行 100 和四个热区 |
| RTC | [查看](tab5/rtc.webp) | [查看](tab5x/rtc.webp) | (1076,137)，核对日历、今天的描边、时间滚轮和冒号 |
| GPIO | [查看](tab5/gpio.webp) | [查看](tab5x/gpio.webp) | (1052,249)，检查两列窗口、引脚号和 LOW 按钮 |
| 串口 | [查看](tab5/rs485.webp) | [查看](tab5x/rs485.webp) | (1139,368)，再点 (820,535) 发送，检查深灰底上的消息 |
| 相机启动 | [查看](tab5/camera_opening.webp) | [查看](tab5x/camera_opening.webp) | (1235,360)，在首帧到达前检查打开提示 |
| 音乐 | [查看](tab5/music.webp) | [查看](tab5x/music.webp) | (867,645)，检查闲置时的播放按钮和回采波形 |
| 双麦 | [查看](tab5/microphone.webp) | [查看](tab5x/microphone.webp) | (488,39)，检查两路波形和录音键 |
| 耳机 | [查看](tab5/headphone.webp) | [查看](tab5x/headphone.webp) | (320,662)，检查未连接提示及录音键 |
| 内部总线 | [查看](tab5/i2c_internal.webp) | [查看](tab5x/i2c_internal.webp) | Tab5 点 (135,589)，Tab5X 点 (42,540)，两者默认选择 INTERNAL |
| Port A | [查看](tab5/i2c_port_a.webp) | [查看](tab5x/i2c_port_a.webp) | 在内部总线页点 (180,216)，检查地址和 5V 开关 |
| Port A 断电 | [查看](tab5/i2c_power_off.webp) | [查看](tab5x/i2c_power_off.webp) | 从三位数主页进 Port A，点 (72,215)，核对地址清空、开关与提示 |
| SD 卡 | [查看](tab5/sd.webp) | [查看](tab5x/sd.webp) | (590,657)，检查目录和文件的图标、颜色与滚动区域 |
| SD 卡空目录 | [查看](tab5/sd_empty.webp) | [查看](tab5x/sd_empty.webp) | 相同入口，已挂载且无条目，检查居中提示 |
| 关机确认 | [查看](tab5/power.webp) | [查看](tab5x/power.webp) | (1203,39)，检查倒计时和两个按钮，随后取消 |
| Wi-Fi | [查看](tab5/wifi.webp) | [查看](tab5x/wifi.webp) | (331,177)，核对板型对应的 SSID、地址及天线状态 |

## 构建和采集条件

使用独立的旧版源目录，保留以上修正。按 `repos.json` 获取 Mooncake v2.1.0、Mooncake Log v1.0.0、LVGL v9.5.0 和 Smooth UI Toolkit v2.14.0。以 Tab5 为例，Tab5X 使用另一个源目录并把 `OFF` 改为 `ON`。旧版 CMake 的可执行文件固定输出到源目录的 `build/desktop`。

```sh
python3 fetch_repos.py
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DTAB5_BOARD_TAB5X=OFF
cmake --build build --target app_desktop_build
TZ=Asia/Shanghai ./build/desktop/app_desktop_build
```

普通桌面构建会读取当前时间并模拟传感器。采集时在独立副本中固定以下输入，使用 SDL2 软件渲染并通过鼠标按下及释放事件操作。没有给发布程序添加测试入口。

- 本地时间固定为 2026-12-15 10:08:36，电源为 7.86 V 和 −0.48 A，温度 45 °C，三轴加速度均为 0，屏幕型号 ILI9881C。
- 内部地址为 `10 18 34 51 68 76`，Port A 为 `29 3C`，均采用十六进制。SD 卡依次返回目录 DCIM、Music、Documents 和文件 readme.txt、demo.wav、image.jpg、data.csv、log.txt、video.mp4。空目录单独采集。
- 主页就绪约 1.25 秒后取帧，按下约 65 ms 后释放。普通窗口打开约 1.6 秒后取帧，关机倒计时显示 14 秒。开机标志就位约 250 ms 后取帧，外部供电关闭约 700 ms 后取帧。

## 验收要点和已验证范围

- **文字**　两套桌面均确认默认字体指向 Montserrat 22，RTC 时间滚轮使用 24 号。日历、GPIO 编号、串口正文、相机和 SD 卡空目录提示继承浅色文字 `#FAFAFA`。保留首页和显式着色控件的原色。
- **屏幕 IC**　Tab5 底图保持不变。Tab5X 仅调整原图右下角，原矩形左上角为 (1099,431)，尺寸 176×285。按 RGB565 各通道面积加权缩至 166×269，放在 (1109,445)，原位置空余部分使用周围的底色 `0xE73C`。区域外像素不变。两种机型均实测 ILI9881C、ST7121 和 ST7123，型号与上下文字、色块之间有间隙。
- **交互**　分别点击 (1149,536)、(1235,536)、(1149,674)、(1235,674) 检查亮度及音量加减，单次调整 20。内部总线首次打开和从 Port A 切回后点击 (72,215) 均无供电命令。Port A 在同一位置可关断并恢复供电。
- **固件配置**　用 ESP-IDF v5.5.5、项目默认配置和 LVGL v9.5.0 做了两种 ESP32-P4 修订的独立编译检查。两者均选中深色主题、Montserrat 22 和 C 库分配器，绘制缓冲对齐分别为 64 和 128 字节。桌面仍使用 1 MiB 内存池。
- **边界**　相机截图仅覆盖启动提示。音频、存储和总线为桌面模拟，完整固件、实机触摸、供电及相机采集仍需另验。音乐按钮的过渡态与错误态文案留待后续修复。
