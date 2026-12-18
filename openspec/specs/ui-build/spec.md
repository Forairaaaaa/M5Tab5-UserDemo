# ui-build Specification

## Purpose

开发者需要在没有旧 UI 工具链的环境中构建同一套演示应用，并能确定桌面预览与固件选用的板型、图像和字体完全对应，不依赖某台开发机的本地文件。

## Requirements

### Requirement: 独立构建与依赖边界

项目 MUST 以 MooncakeUI 为唯一 UI 引擎，使用单应用流程，获取清单和构建目标均不依赖单独的 Mooncake 应用管理库。桌面和固件的依赖获取、资源生成、编译和链接均不得要求 LVGL、esp_lvgl_port、Smooth UI Toolkit、Mooncake Log 或其附带的 fmt；不得用旧接口兼容层或双引擎开关绕过此限制。

#### Scenario: 全新目录构建

- **GIVEN** 本地未安装旧库，项目没有旧依赖目录、构建缓存或生成的配置
- **WHEN** 按仓库说明获取固定版本的依赖并构建桌面程序与固件
- **THEN** 两个平台均能构建，获取清单、实际组件图、编译和链接输入均不含旧库，日志及数值格式化仍然可用

#### Scenario: 从旧工作区更新

- **GIVEN** 工作区残留曾经拉取的旧组件目录
- **WHEN** 按升级说明重新配置并构建
- **THEN** 未选中的旧目录不会因自动发现而参与构建，也不需要修改或删除其他项目使用的 SDK

### Requirement: 板型选择与产物

构建系统 SHALL 保持桌面板型选择和固件芯片修订选择的一致含义。Tab5X 为默认板型，Tab5 和 Tab5X 分别产生匹配其硬件的固件，不改变现有 Flash 分区及 Wi-Fi 缓冲配置约束。

#### Scenario: 桌面切换布局

- **WHEN** 分别以默认配置和 `TAB5_BOARD_TAB5X=OFF` 构建并启动
- **THEN** 前者显示 Tab5X、后者显示 Tab5，均使用 1280×720 横屏，不依赖另一个板型的构建产物

#### Scenario: 分别构建两种固件

- **WHEN** 在独立配置中分别选择项目支持的 P4 修订版低于 3.0 和不低于 3.0
- **THEN** 分别生成 Tab5 和 Tab5X 固件，每个应用镜像都能装入现有 10 MiB 应用分区
- **AND** 不兼容的 ESP-Hosted 缓冲位置与缓存行配置仍在构建阶段被拒绝

### Requirement: 资源自包含

项目 SHALL 从仓库内的独立资源或固定来源可复现地提供两套画面、必要字形及图标，不要求旧图形库的类型、工具或运行时，不依赖目标机系统字体。

#### Scenario: 未安装字体的环境

- **WHEN** 在无额外桌面字体的环境中显示开机、主页、文件列表、开关与鼠标指针
- **THEN** 版面文字、单位、目录和文件标记可辨，透明区域没有黑边或色块，贴图没有字节序错误或板型混用

### Requirement: Web 构建与单板开发预览

项目 SHALL 默认构建可切换 Tab5 和 Tab5X 的 Web 应用，开发者可按需构建独立的单板页面。两种模式共用工程内的工具链、应用层和 MooncakeUI 渲染器。

#### Scenario: 构建和启动

- **WHEN** 开发者运行 `./platforms/web/build.sh` 并用静态服务打开 `build/web/site/` 根目录
- **THEN** 编译器、配置与缓存均保存在工程内，无需全局安装或修改 shell 启动文件
- **AND** 默认进入 Tab5，切换到 Tab5X 时才加载对应的模拟器。GitHub Pages 直接发布同一目录

#### Scenario: 单板开发

- **WHEN** 开发者运行 `./platforms/web/build.sh standalone`
- **THEN** `build/web/standalone/tab5/` 和 `build/web/standalone/tab5x/` 分别提供独立的 Canvas 2D 页面，均无需 WebGL 或设备外框
- **AND** 追加 `tab5` 或 `tab5x` 只构建对应板型，不依赖另一板型的产物，也不改动默认站点

#### Scenario: 浏览器中的卡片操作

- **WHEN** 用户在不同缩放比例下用鼠标或触摸操作画布
- **THEN** 按实际画布位置映射到 1280×720 逻辑坐标，支持滑动、打断开合、点击周边关闭和取消手势
- **AND** 页面使用共享的卡片和背景渲染逻辑，保持静音，浏览器失焦或取消触摸后可继续操作

#### Scenario: 预览新构建

- **WHEN** 任一板型的预览资源发生变化，用户重新打开预览
- **THEN** 页面按构建内容区分脚本和 WebAssembly 的缓存，加载对应板型的最新资源
- **AND** 两个板型的预览均直接播放开机动画，无需点击开始或启用音频
