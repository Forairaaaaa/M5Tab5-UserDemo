## Why

开发预览需要保持简单。面向访客的静态页面则需要在一个地址体验两种板型，用实机轮廓和实际触屏内容说明可以操作的范围。

## What Changes

- 默认构建双板 Web 应用，按需构建独立的 Canvas 2D 单板开发页面。
- 显示型号、白色机身、深色玻璃面板与两枚分页点。待机时轻微漂浮，悬停时回正并静止。
- 支持指针、触摸和键盘切换板型，保留两边的应用状态。

## Capabilities

### New Capabilities

### Modified Capabilities

- `ui-build` 统一默认 Web 入口与 GitHub Pages 部署产物。

## Impact

涉及 Web 构建、浏览器渲染和输入、共享绘制提交接口及浏览器测试。无需发布站点或烧写设备。
