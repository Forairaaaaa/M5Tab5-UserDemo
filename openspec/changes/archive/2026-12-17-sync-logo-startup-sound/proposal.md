## Why

原来在标识落位时才触发开机音，声音比动作晚了 450 毫秒。两种板型的预览路径固定，浏览器还可能跨构建复用旧的脚本和 WebAssembly，难以判断实际效果。

## What Changes

- 开机音随标识起点触发，保留动画时长、落位、版本号和主页时序。
- 预览按资源内容区分版本，增加可选的有声启动预览。

## Capabilities

### New Capabilities

无。

### Modified Capabilities

- `demo-launcher` 开机音触发时机。
- `ui-build` 浏览器预览的资源更新和声音验证。

## Impact

共享启动视图、两种板型的 Web 构建、预览与测试。
