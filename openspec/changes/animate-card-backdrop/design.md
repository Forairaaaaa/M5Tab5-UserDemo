## Context

首页同时显示电路图与动态读数。AP 原来与底图一起绘制，需要拆分到前景。

## Goals / Non-Goals

突出展开的卡片，保留原弹簧、布局和手势。模拟器使用 96% 缩放，空出的区域延续原画底色，无边框和圆角。首轮不改刷屏和摄像头驱动。

## Decisions

- 保留 Flash 中按板型嵌入的 RGB565 原画，在启动过渡时捕获完整主页。两种板型使用各自原图的底色扩展边缘。
- 对比全屏浅色材质和大范围渐进虚化后，改为窄范围暗色投影。参考 [Luke Meyrick 的灵动岛复刻](https://codepen.io/lukemeyrick/pen/poVyEdZ)，其展开状态把半透明黑色投影和带渐变蒙版的轻微背景虚化分开处理。按示例设备高度 80em 换算到 720 像素，投影下移 9 像素、标准差 18 像素、黑色不透明度 50%，背景虚化标准差上限 1.8 像素。参数来自第三方示例和本项目的尺度换算，未取得 iOS 系统实测值。
- [投影的高斯标准差作用于形状的透明度蒙版](https://www.w3.org/TR/filter-effects-1/#funcdef-filter-drop-shadow)。参考 [Evan Wallace 的圆角投影分析](https://madebyevan.com/shaders/fast-rounded-rectangle-shadows/)，直边用高斯累积分布计算，四角扣除预先积分的圆角缺口。随卡片当前轮廓移动，GPIO 双卡取两组投影的较大值。
- 参考 [VariableBlur 的逐像素蒙版用法](https://raw.githubusercontent.com/nikstar/VariableBlur/main/Sources/VariableBlur/VariableBlur.swift)，项目用投影覆盖度驱动局部高斯标准差，覆盖度达到一半时取上限，远处只做双线性缩放。对原图采样后合成黑色投影，最后抖动量化到 RGB565。保留原画色彩，去掉白色着色层和全图饱和度调整。
- 模拟器缓存冻结源图、带边缘扩展的采样图、合成图、圆角积分表和高斯核，合计约 5.68 MiB。只在卡片完全不透明时跳过被遮挡的内部，保留抗锯齿边缘和圆角。停稳后直接复用合成图。设备端需要在此画质基准上验证预烘焙与缓存策略。
- 主页采样暂停到完全退出，通知和卡片独立推进。换卡保留背景连续性。缓存不足时仍能打开和关闭窗口。
- 分开验证桌面手感、固件编译与实机带宽和 PSRAM 预算。

## Risks / Trade-offs

大范围缩放需要刷新全屏。背景稳定后应恢复前景局部更新，设备性能需单独测量。
