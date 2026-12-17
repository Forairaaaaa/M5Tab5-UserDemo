## ADDED Requirements

### Requirement: Tab5X Web 卡片方向预览

Tab5X Web SHALL 在 RTC、SD Card 和 Camera 的快速展开阶段，根据入口与落点的相对位置让远侧先展开，逐渐恢复原始轮廓。

#### Scenario: 不同方向的开卡

- **WHEN** 分别从主页打开 RTC、SD Card 和 Camera
- **THEN** RTC 向左下方舒展，SD Card 上沿先展开，Camera 左沿先展开，内容和阴影跟随轮廓，停稳后恢复原始布局
- **AND** 开合及反向过程中，外圆角在屏幕坐标中保持 36 像素，Camera 内框保持 20 像素留白和 16 像素圆角

#### Scenario: 回弹和停稳

- **WHEN** 卡片边界已停止移动，弹簧仍在落点两侧微幅回弹
- **THEN** 轮廓外的阴影和局部虚化保持稳定，关闭后恢复原来的主页

#### Scenario: 打断和减弱动态效果

- **WHEN** 展开中重复点击、点击外部或在收起时重新打开
- **THEN** 卡片从当前形状连续反向，收起仍使用骨架
- **AND** 浏览器偏好减少动态效果时保留原有展开，跳过新增形变
