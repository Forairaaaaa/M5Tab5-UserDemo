# Proposal

## Why

现有界面把 LVGL 对象、显示锁和刷新回调带进了 BSP、输入和摄像头，删掉控件封装并不能移除旧依赖。此次只移植技术栈：让 Tab5 和 Tab5X 用户仍能按原来的位置、步骤和反馈测试硬件，同时让桌面和固件都能在没有旧库的环境中构建。

## What Changes

- 保留硬件业务，使用单应用启动流程和 MooncakeUI，桌面和设备共享同一套界面。
- 按提交 `47f05d0` 和[基准修正](design.md)还原开机、主页、15 个面板、弹窗、提示、音效触发和已有过渡。保留深色主题、Montserrat 22 和两种机型的屏幕 IC 留白，内部总线页不响应隐藏的供电控件。允许字体栅格、边缘和小幅位置差异，不重做视觉设计，不新增或优化动效。
- **BREAKING**：移除 LVGL、esp_lvgl_port、Smooth UI Toolkit、Mooncake Log 及对其内置 fmt 的依赖，替换资源描述、事件、格式化和日志调用。移除独立的 Mooncake 应用管理库和多应用生成器。旧 UI 接口不再可用，不提供兼容层或旧引擎开关。
- **BREAKING**：HAL 不再接收 UI 对象或暴露 UI 锁；板级显示和输入独立初始化，摄像头改为发布可安全借用的图像帧。使用 UI 的目标要求 C++20。
- 保留 SDL2、ESP-IDF 5.5.5 补丁基线、现有屏幕与触摸驱动、板型选择和外设功能。不迁移至另一套 BSP，不改变设备协议或分区。

## Capabilities

### New Capabilities

- `ui-build`: 可重现的双平台构建、独立资源和旧依赖清除。
- `ui-runtime`: 统一帧循环、横屏显示、触摸和鼠标输入、缓冲区同步。
- `demo-launcher`: 双板型开机、主页布局、仪表、开关、窗口和提示反馈。
- `peripheral-panels`: RTC、电源、存储、总线、GPIO 和音频测试的可操作流程。
- `camera-preview`: 相机启停、预览切换及跨任务帧所有权。

### Modified Capabilities

无。仓库此前没有 OpenSpec 主规格，以上首次记录需要保留的行为及新的构建和接口约束。

## Impact

涉及 `app/`、`platforms/desktop/`、`platforms/tab5/main/`、`platforms/tab5/components/m5stack_tab5/`、资源、依赖清单、构建配置与 README。交付需分别验证两种桌面布局、两种 P4 修订系列的独立固件和真机外设；完成规划不代表移植或硬件验证已经完成。
