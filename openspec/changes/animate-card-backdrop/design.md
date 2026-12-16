## Context

首页同时显示电路图与动态读数。AP 原来与底图一起绘制，需要拆分到前景。

## Goals / Non-Goals

突出展开的卡片，保留原弹簧、布局和手势。模拟器使用 96% 缩放，空出的区域延续原画底色，无边框和圆角。首轮不改刷屏和摄像头驱动。

## Decisions

- 保留 Flash 中按板型嵌入的 RGB565 原画，在启动过渡时捕获完整主页。两种板型使用各自原图的底色扩展边缘。
- 参考 [Dominic 对 UIKit 滤镜和着色层的实测记录](https://gist.github.com/dominicstop/adf7c5178fe7e18d1ddc69eff880b9b1)，浅色 regular 依次使用半径 30 的高斯、1.8 倍饱和度和 30% 白色 source-over 着色。对比的 prominent 使用半径 20、1.8 倍饱和度和 80% 浅灰着色，电路图的色块过淡，预览选用 regular。三项参数随开合进度变化，不额外调整明暗。
- 依据 [Flutter 团队的原生模糊对照实验，第 14 页](https://files.flutter-io.cn/flutter-design-docs/Flutter_iOS_PlatformView_BackdropFilter.pdf#page=14)，用 inputRadius 作为高斯标准差。桌面预览保留原始分辨率做分离卷积，核半径为四倍标准差。缩放使用双线性插值，合成后抖动量化到 RGB565。使用可选的 OpenMP 并行加速。
- 开合期间复用冻结的源图、单通道浮点中间缓冲及两张 16 位色彩平面，合计约 8.94 MiB。红色平面复用为合成图，停稳后直接复用合成图。设备端需要在此画质基准上验证预烘焙与缓存策略。
- 主页采样暂停到完全退出，通知和卡片独立推进。换卡保留背景连续性。缓存不足时仍能打开和关闭窗口。
- 分开验证桌面手感、固件编译与实机带宽和 PSRAM 预算。

## Risks / Trade-offs

大范围缩放需要刷新全屏。背景稳定后应恢复前景局部更新，设备性能需单独测量。
