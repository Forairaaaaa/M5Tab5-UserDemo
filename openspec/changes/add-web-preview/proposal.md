## Why

调试卡片动画时反复切换独立窗口不方便。浏览器需要能直接运行当前工作区的应用，并且不影响主机上的其他项目。

## What Changes

- 增加本地 WebAssembly 预览，支持 Tab5X 和 Tab5、鼠标和触摸。
- 共用现有应用、资源、渲染器和模拟外设，浏览器默认静音。
- 编译器、SDK 配置与缓存只放在项目内。

## Capabilities

### New Capabilities

无。

### Modified Capabilities

- `ui-build` 增加 Web 平台的构建与交互要求。

## Impact

影响模拟器的 CMake 入口、模拟 HAL 和预览说明。固件构建不使用 Web 工具链。
