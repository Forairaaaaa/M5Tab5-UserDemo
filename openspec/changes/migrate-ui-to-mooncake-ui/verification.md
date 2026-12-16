# 移植验证记录

## 2026-12-16 · 当前状态

以 `b4bacef` 为本次代码基线。桌面和固件均由 [App](../../../app/app.cpp) 驱动，项目依赖清单只保留 MooncakeUI。原有[双板型视觉对照](previews/README.md)和分条回放见 `6b9de56`。下文按阶段保留历史构建记录，当前目录和构建步骤见[项目说明](../../../README.md)。

| 规格 | 已取得的证据 | 仍需验证 |
| --- | --- | --- |
| ui-build | 仅固定 MooncakeUI、两种桌面布局、两种正式固件、板型资源、错误配置拒绝 | 构建项已覆盖 |
| ui-runtime | 单更新入口、输入回放、DMA 槽位模拟、分条和全帧对比、关闭回收 | 4.4 三种面板 IC、旋转、真实触摸、鼠标和背光 |
| demo-launcher | 两版桌面开机、主页仪表和开关、LCD IC 与双 100、提示叠加 | 8.4 启动音、AP、开关、供电、传感器和唤醒 |
| peripheral-panels | RTC、四种电源流程、SD、I²C、GPIO、RS485、双麦、耳机与音乐回放 | 8.4、8.5 硬件读写、音频通道、退出复位 |
| camera-preview | 两槽借还、居中裁剪、全屏往返、延迟停止、故障和重试 | 5.3、8.6 相机与显示并发、实拍取景、内存和栈余量 |

环境中未发现 USB 总线、串口或连接的开发板。未刷机，未执行真实电源、总线、录放或摄像头操作。8.7 保持开放，待两种板型实机验证后再做最终验收和归档。

## 2026-12-15 · 依赖固定与日志迁移

对照提交 `c888efc`，使用同一组[输入和桌面操作](baseline/README.md)。原版与本轮均以 Release 模式分别构建两种桌面布局。设备端使用[相同的双板型配置](baseline/firmware.md)分别重新配置、编译并链接至应用镜像。以下结果不包含刷机。

| 板型 | 原版应用字节数 | 移除日志库后 | 减少字节数 | 桌面逐像素一致 |
| --- | ---: | ---: | ---: | ---: |
| Tab5 | 5,654,976 | 5,447,072 | 207,904 | 17 / 17 |
| Tab5X | 5,681,792 | 5,474,240 | 207,552 | 17 / 17 |

- **依赖获取**　使用匹配上游提交的本地 Git 镜像测试首次获取和重复运行。保留本地未跟踪文件或请求不同提交时，脚本返回非零，原文件和 HEAD 不变。不可达仓库返回非零，不留下半成品目录。未测试公网下载速度与可用性。
- **依赖选择**　桌面在无旧日志库的目录构建。Tab5 故意保留旧日志库目录，Tab5X 移走该目录再构建。检查两版 IDF 组件清单、编译命令、链接映射和桌面可执行文件符号，均未发现旧日志库或其 fmt 实现。旧版 UI 引擎仍显式用于运行中的程序，待切换后移出清单。
- **文本与诊断**　主机断言覆盖日期 `2026/3/4`、时间 `7:08:09`、负温度、`-0.48A`、`7.86V`、`X:-0.0`、两位大写十六进制地址和含百分号的路径。检查标准错误输出的级别和消息。设备端采用 ESP 日志，保留默认 WARN 级别下可见的一次性相机校准结果。
- **画面**　将两版程序按基准的固定输入与鼠标事件回放。读取原始 RGB565 帧，按相同规则展开颜色后与对应无损图比较，34 张差异像素数均为零。

## 资源试绘

在隔离的 C++20 验证程序中，将 MooncakeUI 固定到 `38d4fe32c47649fe7b9d2b7941e51c7337fb7708`，使用 render、core 和 kit，关闭附加解码和特效。读取现有资源数组的原始数据，核对宽、高和字节数。用 `Canvas::BlitSurface` 和软件光栅器验证 34 张图。

- 31 张 RGB565 数据按小端字序、每行宽度 × 2 字节读取，单独绘制后逐像素相等。
- 另 3 张为连续 RGB565 平面和尾部 Alpha8 平面。将 5/6 位色通道扩展到 8 位，用 `Color::ToPremulArgb8888` 预乘。对两个型号后缀与鼠标指针分别检查全透明和全不透明像素。
- 在两版主页排除动态标签与 IMU 圆点的实际矩形，每版对照 905,635 个底图和开关像素，差异均为零。开机画面排除版本文字，Tab5、Tab5X 分别有 487、1,245 个像素不同，均位于型号后缀内，RGB565 的单通道差值最多为 1、2 个量化级。

该试验未切换发布程序的绘制路径。资源独立化还需要替换原描述符、按板型选择链接输入并保留可复现的转换方式。

## 2.3 · 图像资源

以 `3f1e630` 为输入，按[资源说明](../../../app/assets/README.md)保存 4 张共用图、14 张 Tab5 图和 16 张 Tab5X 图。逐字节比对 31 张 RGB565 图，逐通道复算其余 3 张预乘图的所有像素，均匹配。独立 CTest 的 `images_tab5` 与 `images_tab5x` 使用固定版本 MooncakeUI 软件光栅器逐张检查尺寸、跨度、颜色、透明和不透明区域，均通过。

两套桌面程序和固件构建通过。按完整底图字节序列检查四个产物，均只出现一次对应板型底图，另一版出现零次。应用镜像分别为 5,460,016 和 5,491,664 字节。当前旧视图仍用原来的 `assets.h` 绑定图像，切换绘制入口时一并删除。独立测试和生成过程不含该头。

## 2.4 · 字体和图标

从 `1e49bd2` 继续。按[字体来源及烘焙说明](../../../app/assets/README.md#text-and-file-icons)重建两次，六个头文件的 SHA-256 一致。两种板型共用同一份字形。独立 CTest `fonts` 禁用系统字体配置，程序只链接标准运行库，未链接任何系统字体库。检查六种字号各 101 个字符、默认 Montserrat 22、深色底板与明亮前景、文件和目录的遮罩与颜色。以 254 字节文件名和 4096 字节日志验证帧存储和截断计数。检查 `build/tests/fonts preview.565` 的 960 × 432 画面，六行数字、单位、图标均可辨，长行只在画面右边界裁切。文件列表最终滚动与串口窗口换行另见任务 7.3 与 7.6。

## 3.3 · 独立合成验证

在 `9ba3bd1` 上先准备两平台切换所需的合成器。独立 CTest `renderer` 用同一组输入驱动 1280 × 720 全帧重绘和两块 1280 × 37 缓冲的局部更新，逐帧比较最终的 RGB565 画面。首帧、静止两帧、移动和移除前景、同地址不同版本图像、256 与 4096 字节文字、模拟传输失败及帧空间不足后的恢复均通过。静止帧未提交，两个失败场景均返回失败并在恢复时提交全帧。

四项 Release 测试通过。另用 Debug、AddressSanitizer、LeakSanitizer 和 UndefinedBehaviorSanitizer 运行同组测试通过。因上游禁用 RTTI，未启用 vptr 检查。独立合成验证不覆盖设备传输时序与应用生命周期。

## 2.5、3.1 至 3.4 · 两版主页的独立桌面路径

`51dc39f` 将应用与两个宿主的源码改为显式清单并要求 C++20，`4652f7f` 拆出无图形依赖的设备服务、时间戳输入和 SDL2 显示。两种桌面配置均通过构建。强制重编依赖 HAL 头的固件对象后，Tab5 和 Tab5X 的应用镜像分别为 5,460,256 和 5,491,904 字节。这两套固件仍使用原视图。当时尚未拆出共享设备服务，后续进展见下文。

独立测试使用新的 `Home`、MooncakeUI 合成器和 SDL2 主线程后端，输入来自 SDL 事件队列。对照基准时只排除原文字框（左右各放宽 3 像素）和 IMU 圆点。每个板型的主页和双 100 画面分别核对 903,985 和 903,715 个像素，差异均为零。新字体与原版存在字距及抗锯齿差异。目检两种底图的 IC 标签、亮度和音量均留有间隙。

| 画面 | Tab5 | Tab5X |
| --- | --- | --- |
| 主页 | [新](previews/tab5-home.webp) · [基准](baseline/tab5/launcher.webp) | [新](previews/tab5x-home.webp) · [基准](baseline/tab5x/launcher.webp) |
| 亮度与音量 100 | [新](previews/tab5-max.webp) · [基准](baseline/tab5/controls_max.webp) | [新](previews/tab5x-max.webp) · [基准](baseline/tab5x/controls_max.webp) |

按[独立测试说明](../../../app/assets/README.md)构建，以下命令回放两版并保存原始 RGB565 帧。

```sh
TZ=Asia/Shanghai SDL_VIDEODRIVER=dummy build/tests/home_tab5 build/tab5
TZ=Asia/Shanghai SDL_VIDEODRIVER=dummy build/tests/home_tab5x build/tab5x
```

- 以 100 亮度点击 (1105,494)，上限只发提示音。点击 (1279,578) 五次，四次写入后停在 20。点击 (1145,536) 五次，四次写入后回到 100。单独松手、拖出再松手、失焦、两键之间 (1186,536) 均无写入。
- 从 60 点击 (1145,674) 三次到 100，再点击 (1239,674) 六次到 0，共七次写入。模拟亮度请求 80、回读 75，整帧与直接初始化为 75 时相同。另绘制 ST7121 与 ST7123 读数，验证 SDL 退出并释放显示。
- 六个 Release 和六个 Debug 内存检查用例均通过，检查范围与 3.3 相同。这里覆盖独立桌面窗口的亮度、音量和定时读数。其余开关交互、窗口和设备测试仍在对应任务中。

## 3.2、6.1 · 开机与主页更新入口

以 `6d71ea8` 为起点，独立桌面路径使用同一个 `Runtime::update` 调度 Mooncake 启动应用和主页应用。按 10 ms 步进模拟时钟，从 32 位毫秒计数回绕前 256 ms 开始。两版均验证开机中退出、TAB 从下方出现、后缀从右侧出现、音量 80 → 开机音 → 启动 AP → 音量 60 各一次、主页响应亮度点击并退出。模拟设备记录 AP 在 2460 ms、主页在 3480 ms。该时序包含调度步长，未测量硬件启动耗时。

- [Tab5 开机](previews/tab5-boot.webp) 和 [Tab5X 开机](previews/tab5x-boot.webp) 对照各自基准。排除版本文字区域，差异仍限于型号后缀半透明边缘，分别为 487 和 1,245 个像素。
- 按[测试构建说明](../../../app/assets/README.md)运行 `runtime_tab5` 或 `runtime_tab5x`。加 `--preview` 可在有图形环境的主机上交互预览。无参数执行回放，传输出文件路径可保留开机定格帧。两版均通过 Release 与 Debug 内存检查。
- 预览使用模拟设备，开机音和热点是命令记录。当前发布程序仍运行原视图，完整入口替换和真机验证分别计入 3.2 与 8.4。

## 5.1 · 相机帧交接

`6b1b8f9` 引入两槽交接及并发测试。本轮将固件采集接到此接口，保留初始化、ISP、SC202CS 校准、V4L2 格式校验和 PPA 水平镜像。相机任务不再持有控件、注册屏幕回调或等待 UI 刷新。两版桌面和固件均编译通过，应用镜像分别为 5,459,504 和 5,491,152 字节。

- 一个会话对应一个池，两个预览槽各 1280 × 720、每行 2560 字节，128 字节对齐。采集只写空闲槽，阻塞镜像成功才发布。每次只留一张未取帧；两个槽均忙时直接归还驱动缓冲。
- 画面持有只读、只能移动的 `CameraFrame`。最后一次读取之后再替换或销毁，释放时才允许再次写入。会话停止后禁止发布和获取，已借出的帧可活到会话结束之后。当前视图只在持显示锁时将画布换到新数据再归还原帧。新引擎的预览窗口仍待验证。
- CTest `camera` 覆盖旧未读帧替换、两槽占满、地址复用、持帧停止、首帧前取消、重复停止、迟到发布和重开。双线程写入 120 张编号帧并逐像素核对取得的画面。九项 Release 和 Debug 内存检查用例均通过。
- 本地驱动默认以 `portMAX_DELAY` 等待出队。为相机设置 200 ms 出队超时，使没有首帧时仍能重新检查停止状态。这是单次等待上限，实际停止时间还取决于初始化、PPA 和驱动清理。尚未连接摄像头或验证 PPA 并用。

## 3.1 · 设备服务与显示分离

在 `6873d3e` 上将显示锁留给尚在使用的旧视图，桌面将旧窗口初始化移到宿主入口。共享设备服务及两平台实现头文件已去掉绘制引擎头、控件、输入句柄和显示锁。应用通过 `hal::InputSource` 接收带毫秒时间戳的横屏事件，通过 `ui::Display` 呈现画面。相机只交换带会话号和序号的只读帧。

用两种板型宏独立编译共享头及桌面服务头。将源码复制到只含 Mooncake 和 MooncakeUI 两个项目依赖的目录，重新配置并运行独立测试，9 项全部通过，检查编译命令没有旧库。现有两套完整桌面程序和两份固件均重建通过。此结果只说明共享边界已拆除，固件显示和旧窗口还有各自的依赖。

## 3.2 · 桌面服务退出

在 `12c45b4` 上将交互预览接到桌面 HAL，音效使用 SDL 队列，录放、音乐和串口模拟由主循环时钟推进。串口读取先取得接收内容，再交给视图。无参数的开机回放仍使用命令记录，交互预览可以播放开机音，热点只模拟启动。

`services_tab5` 和 `services_tab5x` 用例均使用 SDL 虚拟音视频设备，检查时钟回绕、录放阶段、串口数据，以及播放、录音和串口活动时退出后重新启动。Release 和 Debug 内存检查各 11 项通过，两版完整桌面和固件构建通过。旧视图的后台刷新仍随正式入口一起替换，3.2 保持待完成。

## 4.1 · BSP 独立构建

在 `30ba399` 上拆除 BSP 的图形库绑定、类型、配置开关和触摸全局变量。沿用原 DSI 时序、单扫描帧、背光和触摸复位。面板和触摸构造函数共用一次识别结果，GT911 使用备用地址和退出休眠，0x55 分支保留 ST7121、ST7123 固件号判断与回退。未接硬件，探测与触摸的实际结果仍待 4.4 确认。

[最小程序](../../../tests/panel/main/panel.c)只初始化硬件和查询扫描帧，使用与原版相同的 IDF 5.5.5 环境。从项目根目录执行以下命令，分别使用空构建目录和独立配置。

```sh
cd tests/panel
export IDF_TARGET=esp32p4
for board in tab5 tab5x; do
    out="$PWD/build/$board"
    idf.py -B "$out" -D SDKCONFIG="$out/sdkconfig" \
        -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.$board" build || exit 1
    grep -E 'ESP32P4_REV_(MIN|MAX)_FULL=|L2_CACHE_LINE_SIZE=' "$out/sdkconfig"
    if grep -ilE 'lvgl|smooth_ui_toolkit|mooncake_log' "$out/project_description.json" \
         "$out/compile_commands.json" "$out/panel_test.map"; then exit 1; fi
done
```

| 最小程序 | 芯片修订范围 | L2 缓存行 | 镜像字节数 | 组件、编译及链接检查 |
| --- | --- | --- | ---: | --- |
| Tab5 | 100–199 | 64 B | 322,656 | 无旧库 |
| Tab5X | 301–399 | 128 B | 324,880 | 无旧库 |

现有两套完整固件仍由主应用绑定旧视图。构建回归覆盖这个过渡入口，旧依赖清零按 2.5 和 8.1 另行验收。

## 4.2 · 横屏分条传输

`6304590` 的分条队列接到 ESP32-P4 PPA 和 BSP 的单个 DSI 扫描帧。逻辑点 (x, y) 落在物理点 (y, 1279 − x)。每条最多 32 行，最后一条 16 行。绘制区和两个独立 DMA 槽共占 240 KiB，复制一次以隔离超时后不可阻止的下一次光栅写入。启动时检查对齐，硬件传输沿用 IDF 5.5.5 SRM 的输入回写和输出失效，CPU 路径显式同步改动行。

- CTest `scanout` 为每行编码，核对 921,600 个像素，覆盖两条并发、末条、带行间填充的 2×3 右下角更新、越界、拒绝、等待失败、缓存同步失败和全量恢复。模拟传输到完成时才读取数据，期间逐槽检查内容。主机也执行和测试固件相同的[方向图](../../../tests/panel/main/pattern.h)，首帧 23 条，第二帧只送一块。Release、Debug 内存检查和移除旧库的独立目录均通过 12 项。
- 单槽等待 500 ms 后报错，未确认的槽继续保留到完成通知，后续尝试先等待再全量重绘。提交被拒后等其余槽全部完成才使用 CPU。若销毁时仍无法确认，保留 DMA 缓冲、回调信号量与客户端，避免迟到的中断访问已释放内存。
- 在 4.1 的同一环境中，用下面命令构建。Tab5 和 Tab5X 镜像分别为 467,360、470,528 字节。编译及链接可见 MooncakeUI、DsiDisplay 和 PPA，无旧图形库。实机方向、PPA 吞吐、触摸和相机并用仍待 4.4、5.3。

```sh
cd tests/panel
export IDF_TARGET=esp32p4
for board in tab5 tab5x; do
    out="$PWD/build/$board-display"
    idf.py -B "$out" -D TEST_SCANOUT=ON -D SDKCONFIG="$out/sdkconfig" \
        -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.$board;sdkconfig.scanout" build || exit 1
done
```

## 4.3 · 统一指针输入

以 `ddbe99e` 的指针队列和光标绘制为基础，将 GT911 轮询、ST712x 中断通知和 USB HID 左键报告接到同一输入源。触点换算为 (1279 − y, x)，鼠标位移直接加到横屏坐标，范围限制在 0–1279、0–719。触摸唤醒依次等原触点释放、再次触摸和抬起，唤醒流程独占触摸读取，USB 和电源组件不再读取控件或取得显示锁。

- CTest `pointer` 验证四角和中心、时间回绕、按下拖动、输入冲突、越界和读错、断连、队列溢出、休眠前未释放、唤醒中鼠标点击和恢复后的第一笔操作。
- 两版 `runtime` 都用同一套输入回放亮度操作，验证鼠标拔出只发取消，逐像素比较隐藏光标前后的底图。触摸拖出后松手无命令，重连左击、触摸和 SDL 单击各只调整一次。
- Release、Debug 内存检查及无旧库的独立目录均通过 13 项。两版原完整桌面与固件均编译成功。旧窗口入口仍需消费事件，最终移除该入口计入 2.5。尚未验证硬件中断时序、USB 热插拔和实际休眠。

## 5.2 · 相机会话停止与重试

从 `8adeba9` 抽出固件与主机测试共用的 `CameraSession`。开始、接入帧池、停止、收尾由同一会话号关联。采集任务只在当前会话可运行时开始初始化或继续取帧。请求停止会立即禁止交付，重复请求没有副作用。采集任务退出循环后先停止发布，完成驱动和 PPA 清理后再结束会话，UI 无需等帧归还。已借出的只读帧保留自己的槽，不能用于下一次会话的发布。

两版现有固件重建成功。CTest `camera` 注入启动前取消、分配不完整、处理失败、旧会话迟到的停止和结束、持帧时取消另一线程正在写入的帧。重开 20 次均取到新会话第一帧，最终缓冲计数为零。13 项 Release 与 Debug 内存检查通过。测试使用同步点模拟传输结束，未对真实驱动的释放和 PPA 中断作结论。

## 2.5、4.3 · 独立开机与主页固件

以下为过渡期记录，脚本最后保留于 `6a5b8a6`。现行入口见[设备主程序](../../../platforms/tab5/main/app_main.cpp)，复现请按[正式构建说明](../../../README.md#idf-build)。

在 `607ce98` 的基础上，将开机渐变的上限显式设为毫秒计数类型，修复 RISC-V 工具链中 `uint32_t` 与 `unsigned int` 不一致导致的模板推导错误。用当时的测试入口 `tests/firmware/app_main.cpp`连接真实设备服务、两个 Mooncake 应用、指针队列、分条显示和独立资源。绘制历史分配在 PSRAM，首帧提交后点亮背光。此固件若在硬件上运行会播放开机音并启动 AP。

当时的构建脚本 `tests/firmware/stage.sh` 只在临时目录准备已移植的源码与组件，保留正式主组件的硬件版本约束、板型和 ESP-Hosted 检查。从仓库根目录在已激活的 IDF 5.5.5 环境中运行，两个板型分开构建。

```sh
set -eu
demo=$(tests/firmware/stage.sh)
cd "$demo"
export IDF_TARGET=esp32p4
printf 'CONFIG_ESP32P4_SELECTS_REV_LESS_V3=y\n' > tab5.defaults
for board in tab5 tab5x; do
    defaults=sdkconfig.defaults
    if [ "$board" = tab5 ]; then defaults="$defaults;tab5.defaults"; fi
    out="$demo/build/$board"
    idf.py -B "$out" -D SDKCONFIG="$out/sdkconfig" -D "SDKCONFIG_DEFAULTS=$defaults" build
    if grep -ilE 'lvgl|smooth_ui_toolkit|mooncake_log|/fmt/' dependencies.lock \
        "$out/project_description.json" "$out/compile_commands.json" "$out/m5stack_tab5.map"; then exit 1; fi
done
```

| 预览固件 | 修订范围 | 缓存行 | ESP-Hosted | 镜像字节数 |
| --- | --- | --- | --- | ---: |
| Tab5 | 100–199 | 64 B | PSRAM | 4,323,632 |
| Tab5X | 301–399 | 128 B | 内部 RAM | 4,354,336 |

两版检查均未找到旧库，链接映射包含 `Runtime::update`、`HalEsp32::init`、`DsiDisplay::start` 和 `DeviceInput::poll`。无刷写或真机运行结果。该验证覆盖预览入口，正式应用仍待迁移其余窗口并移除旧依赖。

## 6.3 · 动态仪表

在 `3eb3412` 追加主页回放。Tab5 和 Tab5X 各自固定亮度、音量为 100，切换 ILI9881C、ST7121、ST7123，核对型号区域更新，两块白色数字区域保持一致。按钮、提示音与回读覆盖见 3.4。

从毫秒计数回绕前 256 ms 开始，将 2026 年 12 月 31 日 23:59:59 推进到次年零点。99 ms 前无新采样，100 ms 时电压、电流与箭头改变。加速度 (1, −1) 与陀螺仪 Z 轴 2 令指示点移到目标并放大。999 ms 时电流转负，箭头隐藏，时钟、日期与温度仍保持原画面。1000 ms 时这三块同时更新。两版均通过 Release 和 Debug 内存检查。

## 6.2 · 公共窗口与提示

以 `db23b38` 为起点，沿用窗口和提示的弹簧参数、窗口 800 ms 收起淡出、20 像素关闭点和 80 像素点击区。深色提示保留 640 × 80 的顶层尺寸与三层堆叠。超宽消息在 580 像素内滚动，适当延长停留时间，让末尾可见。

CTest `overlay` 从毫秒回绕前开始，检查窗口中间尺寸、快速重复打开、背景按下后拖入窗口、背景正常关闭、收起中误触、仅关闭点可退出、四条连续消息、点击关闭和到期关闭。按住时消息消失仍会消费松手，前景消失后逐像素核对旧窗口和背景。14 项 Release 与 Debug 内存检查通过。

## 6.4 · 供电、连接和 Wi-Fi

从 `1f6ddd7` 接入开关、插拔与热点说明。运行 `TZ=Asia/Shanghai build/tests/switches_tab5 build/tab5` 或相应的 `tab5x` 命令可保存定格帧。

| 板型 | 原版 | 新版 | 新版切换天线后 |
| --- | --- | --- | --- |
| Tab5 | [热点](baseline/tab5/wifi.webp) | [内置天线](previews/tab5-wifi.webp) | [外置天线](previews/tab5-antenna.webp) |
| Tab5X | [热点](baseline/tab5x/wifi.webp) | [内置天线](previews/tab5x-wifi.webp) | [外置天线](previews/tab5x-antenna.webp) |

窗口保留原色、字号、SSID、地址和关闭点，字宽和圆角边缘有细小差异。点击 (331,177) 打开，背景不关闭、不调整亮度、不切换被遮住的充电开关。点击 (257,170) 两次验证天线说明随实际开关刷新。点击 (943,152) 关闭并等提示退场后，整帧与之前一致。

两版逐次核对充电、快充、USB-A 和外部 5V 命令及被拒绝的写入回读。Tab5X 的 Ext.Port1 从 x=95 起响应，x=94 不切换，Tab5 无该热区。USB-C 只更新指示，USB-A 与耳机分别验证插入 84→88、拔出 88→84 和 200 ms 采样。16 项 Release 及 Debug 内存检查通过，独立预览固件分别为 4,330,800 和 4,361,392 字节，组件和链接检查仍无旧库。I²C 窗口联动及真实设备反馈留待 7.4 和 8.4。

## 7.1 · RTC 设置

基于 `ebf8f22`。`TZ=Asia/Shanghai build/tests/rtc_tab5 build/tab5` 和 `rtc_tab5x` 验证关闭放弃、更改年月、2024 年闰日、非闰年回退到 28 日、23→0、59→0、0→59、一次 Apply 一次写入、重复松手无效。按 RX8130 的两位年份加 2000 的读回规则，年份选择覆盖 2000–2099。桌面在进程内模拟设置并确认宿主时钟不变。两版截图对齐日历、选中框和按钮，局部与完整重绘相同。18 项 Release 和 Debug 内存检查全过，预览固件 4,336,720 / 4,367,328 字节。硬件持久化留待 8.4。

[tab5 rtc](previews/tab5-rtc.webp) · [tab5x rtc](previews/tab5x-rtc.webp)

## 7.2 · 电源确认

基于 `8c76040`。`power_tab5`、`power_tab5x` 从毫秒回绕附近开始，模拟 15 秒到 0，15,999 ms 取消、16,000 ms 触发、背景退出、按下未释放、连续确认、四种命令与关闭音。各次动作记录符合预期，桌面无宿主机电源操作。20 项 Release 测试通过，唤醒硬件留待 8.4。

[tab5 power](previews/tab5-power.webp) · [tab5x power](previews/tab5x-power.webp)

## 7.3 · SD 根目录

基于 `0c9b0fd`。`sd_tab5`、`sd_tab5x` 固定目录与基准一致。两版检查无卡不扫描、空卡、65 行、253 字节长文件名横向滑到最后一个字节、末页限位、关闭重开不留旧数据。硬件 HAL 原挂载检查固定返回成功，现以实际挂载结果区分缺卡和空卡，扫描返回后统一卸载。只提交可见行，完整重绘与局部帧一致。22 项 Release 通过。

[tab5 sd](previews/tab5-sd.webp) · [tab5x sd](previews/tab5x-sd.webp) · [tab5 sd_empty](previews/tab5-sd_empty.webp) · [tab5x sd_empty](previews/tab5x-sd_empty.webp)

## 7.4 · 两条 I²C 总线

基于 `b60de87`。`i2c_tab5`、`i2c_tab5x` 以基准地址和重复、越界地址回放。内部页点击 (72,215) 无声音、写入或画面变化。切到 Port A 后核对 299 / 300 ms 边界，停电 5 秒无外部扫描、再供电恢复，页面与主页回读同一开关。切回内部页并等待提示退出后逐像素还原。主动关闭与直接销毁各释放一次。24 项 Release 和 Debug 内存检查通过。

[tab5 i2c_internal](previews/tab5-i2c_internal.webp) · [tab5x i2c_internal](previews/tab5x-i2c_internal.webp) · [tab5 i2c_port_a](previews/tab5-i2c_port_a.webp) · [tab5x i2c_port_a](previews/tab5x-i2c_port_a.webp) · [tab5 i2c_power_off](previews/tab5-i2c_power_off.webp) · [tab5x i2c_power_off](previews/tab5x-i2c_power_off.webp)

## 7.5 · GPIO 双窗口

基于 `26fbab9`。`gpio_tab5`、`gpio_tab5x` 记录 24 个引脚复位、初始化及 LOW 的顺序。分别翻动两窗并切换 G49、G17、G18、G53、G16、G51，命令与 87/84 音阶只对应目标按钮。点击两窗之间后联动退出，两组各复位一次，主页帧恢复原状。销毁未关闭的窗口也释放全部已初始化引脚。26 项 Release 通过。

[tab5 gpio](previews/tab5-gpio.webp) · [tab5x gpio](previews/tab5x-gpio.webp)

## 7.6 · RS485 监视器

基于 `dff31a3`。`serial_tab5`、`serial_tab5x` 检查单次点击只发送一次 `Hello M5Stack!` 及 LF，CRLF 收到的文字和同一条回显一致。连续 35 行能上下滚动。按设备接收队列方式保留最近 4096 字符，验证第 4097 字符、超长连续换行和关闭重开。端口、波特率、正文和发送键对照基准。28 项 Release 通过。

[tab5 rs485](previews/tab5-rs485.webp) · [tab5x rs485](previews/tab5x-rs485.webp)

## 7.7 · 麦克风和耳机

基于 `8df7fbf`。`mic_tab5`、`mic_tab5x` 注入不同的四路数据和不完整帧，读回波形像素，双麦对应 0 / 2，耳机对应 3。验证录音与回放禁重入、离开后不再采样、重新打开仍反映设备状态、耳机插拔和恢复录音。两版 30 项 Release 通过。原版 512 点历史按图表有效宽度绘制，曲线抗锯齿略有差异。真实录放时长和硬件通道由 8.5 验证。

[tab5 microphone](previews/tab5-microphone.webp) · [tab5x microphone](previews/tab5x-microphone.webp) · [tab5 headphone](previews/tab5-headphone.webp) · [tab5x headphone](previews/tab5x-headphone.webp)

## 7.8 · 音乐和扬声器回采

基于 `b187520`。`music_tab5`、`music_tab5x` 验证打开时一次增益 20，19 ms 不取样、20 ms 取通道 1，启动中取消、正常停止、停止中重复点击、失败重试、退出与重开状态。保留常态布局，STARTING 和 STOPPING 使用 16 号和较宽的圆按钮，避免压字。32 项 Release 通过。

[tab5 music](previews/tab5-music.webp) · [tab5x music](previews/tab5x-music.webp)

## 7.9 · 相机窗口

基于 `cde28ba`。`preview_tab5`、`preview_tab5x` 验证展开时取消、首帧前关闭、延迟停止、重复点击、故障、重开与无残影。原版画布继承图像的默认居中对齐，按源 (260,140) 到 (1019,579) 的两个角标记核对小窗，按对角标记核对全屏。往返只启动一次，八次交替写入两槽均能看到新序号的内容。34 项 Release 和 Debug 内存检查通过。实拍方向、PPA 并发和内存留待 5.3 与 8.6。

[tab5 camera_opening](previews/tab5-camera_opening.webp) · [tab5x camera_opening](previews/tab5x-camera_opening.webp)

## 3.2 · 两平台共用启动和主页入口

基于 `6a5b8a6` 切换正式目标。桌面与真机共用 `app/sources.cmake` 和 `ui::Runtime`，显示与输入分别由 SDL2 和板上 DSI、触屏、HID 实现。两种桌面程序在含旧依赖的工作区使用 Release 构建，SDL dummy 视频、音频运行 5 秒，均记录音量 80 和 60，向各自进程发送 SIGTERM 转为 SDL 退出，返回值均为 0。34 项 Release 回放验证开机、主页和相机窗口内退出，重复建立和释放 SDL、音频和应用状态。临时目录运行应用生成器生成 Demo Check，链接产物含 `AppDemoCheck` 各生命周期方法。

## 2.5 · 正式构建和旧视图清理

`62e1d7b` 将两端切到 C++20、Mooncake 与 MooncakeUI 的 core 和 render，并移除过渡期固件入口。随后删除旧启动和主页实现、工具包封装、显示锁、资源描述符和配置头。两端统一使用项目内深色主题与 Montserrat 22，保留两个 SDK 补丁。README 同步依赖获取、升级、分板型配置和回放命令。资源文档仍保留原始字库来源与许可，生成过程只用仓库内的字体和已固定的烘焙器。过渡期 `tests/firmware` 的复现说明适用于 `6a5b8a6`，后续以正式目标为准。

## 8.2 · 两版完整桌面回放

以 `881b9f0` 为应用基线。[34 组原版与新版对照](previews/README.md)覆盖开机、15 个面板、不同供电与文件列表状态。对齐开关初值和提示显示时机后，34 组全屏归一化平均绝对误差均低于 1%。字体栅格化、文件图标、圆角及波形线条有小幅差异。该指标仅用于排查明显错位，行为与可读性按 6、7 两节分别核对。

`tests/panel_test.h` 在每次状态推进后分别走 32 行分条局部刷新和整屏强制重绘，两张 RGB565 帧逐像素相同。两版外设回放的峰值分别为 468 和 469 条命令，均为双麦场景，容量 512。所有回放提交成功，无意外文本截断，渲染器单测另行注入容量不足和显示失败并检查恢复。34 项 Release 及 Debug ASan、UBSan、LSan 检查通过，按上文约定关闭依赖不支持的 vptr 检查。

在仓库根目录按 README 构建后，以下命令复现外设帧和峰值计数。开机、主页及 Wi-Fi 见第 6 节。

```sh
for board in tab5 tab5x; do
    for panel in rtc power sd i2c gpio serial mic music preview; do
        TZ=Asia/Shanghai "build/tests/${panel}_${board}" "build/$board"
    done
done
```

## 8.1、8.3 · 正式构建与依赖核对

以 `881b9f0` 的正式应用和 `6b9de56` 的回放程序核对。空目录由 `python3 fetch_repos.py` 从上游获取 Mooncake `0dfc177b72fc` 和 MooncakeUI `38d4fe32c476`，再次运行复用两份正确的检出。原工作区保留两个旧依赖目录。两个环境的 Release 桌面都能完成开机并处理 SDL 退出，Tab5 和 Tab5X 的可执行文件分别为 3,151,304 和 3,176,080 字节。

使用带两份补丁的 ESP-IDF 5.5.5，各板型单独设置 `SDKCONFIG` 和构建目录。按 README 的默认选择构建 Tab5X，Tab5 追加 `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=y`。空目录构建后再次加入旧依赖目录并重新配置两版，组件选择不变。以下是本次实际产物，不包含刷机验证。

| 板型 | P4 修订范围 | CPU / PSRAM | L2 缓存行 | ESP-Hosted 缓冲 | 应用镜像字节数 | 10 MiB 分区剩余字节 |
| --- | --- | --- | --- | --- | ---: | ---: |
| Tab5 | 1.00–1.99 | 360 / 200 MHz | 64 B | PSRAM | 5,044,752 | 5,441,008 |
| Tab5X | 3.01–3.99 | 400 / 250 MHz | 128 B | 内部 RAM | 5,075,488 | 5,410,272 |

- 两个平台的编译命令各含 `app/ui` 的 14 个实现文件，仅包含所选板型的图像。校验桌面符号及两版固件的组件清单、依赖锁、配置、Ninja 输入和链接映射，未发现旧图形库、端口、日志或 fmt 链接。Tab5X 的 Ext.Port1 开关图仅出现于 Tab5X。两版映射均包含运行循环、仪表、开关、Wi-Fi 与所有外设入口。
- 对正确配置分别复制后作单项修改。Tab5 关闭 `ESP_HOSTED_MEMPOOL_PREFER_SPIRAM` 后重新配置报内部 RAM 不足。Tab5X 保留 128 B 缓存行并开启该选项后报 PSRAM 缓冲需要 64 B。两次均按预期停止于主组件 CMake 检查。
- 应用镜像 SHA-256 分别为 `9007c20d78a5394441b6ee5e27088f74795c6c10abed4e2b91551bdc3d60e44a` 和 `ac48320b7f2b55136afd9d22eceb83bbc49863909d6f5de16c813b50bb2dbd07`。哈希对应本次构建，重新编译时构建时间等元数据可能变化。
- `openspec validate migrate-ui-to-mooncake-ui --strict` 与 `openspec validate --all --strict` 通过，未归档。

## 9.1 · 单应用启动

以 `fc943a2` 为结构调整前的参照，分别保存两版开机、主页、双 100、Wi-Fi、天线和外设回放的 36 张 RGB565 原始帧。移除独立的应用管理器、安装器和模板后，两个板型共 34 项 Release 测试通过，36 张原始帧逐字节相同。10 ms 步进下，两版均在 2460 ms 发出一次 AP 请求，主页由 3480 ms 提前到 3460 ms，保留 1000 ms 停留，省去两个调度周期。开机期间强制重绘并点击亮度区域，未产生额外音效、主页命令或重复 AP 请求。

## 9.2–9.5 · 目录和应用入口

- `d3ddaeb` 拆分主页。HAL 提供数据与命令，[HomePresenter](../../../app/views/home/presenter.cpp) 处理交互和窗口寿命，[HomeView](../../../app/views/home/view.cpp) 根据只读状态绘制并返回命中的控件。两版 [home_view](../../../tests/views/home/home_view.cpp) 都验证了热区、时钟刷新、Ext.Port1 差异和全量重绘。检查可执行文件符号，均未链接设备服务、音效、外设窗口和 Presenter。
- `d56e0f9` 将共用更新循环和一次性设备命令移到 App。[开机回放](../../../tests/app.cpp) 覆盖提前退出、重绘和长帧。长帧用一次更新跨过后缀到位和动画停止两个节点，音量 80、启动音和热点按顺序各触发一次。再经过 999 ms 仍停留在开机画面，第 1000 ms 设置音量 60 并进入主页。
- `b4bacef` 将页面和窗口归入 [views](../../../app/views)，通用控件归入 [widgets](../../../app/widgets)，渲染、字体选择和颜色归入 [graphics](../../../app/graphics)。测试同步归组，原有 CTest 名称和回放命令保持可用。

## 9.6 · 单应用构建和视觉复核

在新目录仅放入固定提交 `38d4fe32c476` 的 MooncakeUI，运行 `python3 fetch_repos.py` 校验，并逐文件比对工作区与新目录的构建输入。两种桌面版本在该目录和保留旧依赖检出的工作区均可启动并响应 SDL 退出。

- 两个目录各通过全部 36 项 Release 测试。Debug 下同一组 36 项测试通过 ASan、LSan 和 UBSan 检查。MooncakeUI 以 `-fno-rtti` 编译，UBSan 关闭 `vptr` 子项。
- 从 `fc943a2` 重新导出 36 张 RGB565 帧，与工作区和隔离目录逐字节比较均相同。10 ms 步进时，两版热点均在 2460 ms 启动，进入主页的时间从 3480 ms 变为 3460 ms。差异来自省去两个应用调度周期。
- 桌面与固件编译命令均包含 [共享清单](../../../app/sources.cmake) 的全部 18 个实现文件，每个文件编译一次。只嵌入目标板型的图片，Ext.Port1 的开关图片仅出现在 Tab5X。检查编译命令、桌面符号、固件组件清单、链接映射、配置及依赖锁，未发现独立 Mooncake、LVGL、Smooth UI Toolkit、Mooncake Log 或 fmt 参与构建。
- 使用带项目补丁的 ESP-IDF 5.5.5 分别生成正式镜像和开启 `TEST_SCANOUT` 的显示测试镜像。两版正式镜像的引导程序、分区表和应用都通过 SHA-256 校验。

| 板型 | P4 修订范围 | 正式应用字节数 | 显示测试字节数 | 正式应用 SHA-256 |
| --- | --- | ---: | ---: | --- |
| Tab5 | 1.00–1.99 | 5,042,624 | 467,360 | `954f889b28f21240205b20715b80a6d0855ace131570fddd526198c347796c1c` |
| Tab5X | 3.01–3.99 | 5,073,232 | 470,528 | `2ab3fc5f0f308a58423064038ceef6f855757e380179d05d0c7d36d39c0e94f4` |

`openspec validate migrate-ui-to-mooncake-ui --strict` 和 `openspec validate --all --strict` 均通过。当前环境未检测到 USB 总线和设备串口，未刷机。真机项 4.4、5.3、8.4–8.6 和最终验收 8.7 仍开放。
