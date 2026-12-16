## Why

GPIO 的两组引脚同时显示许多滑动开关，每行的圆点与底色都占据注意力。将当前电平直接写在按钮中央，可以减少重复图形，方便对照引脚编号。

## What Changes

用低调的 LOW 按钮和高亮的 HIGH 按钮替代滑动开关，保留两组计数和点按反馈。

## Capabilities

### New Capabilities

无。

### Modified Capabilities

- `peripheral-panels` 规定 GPIO 电平按钮的外观和状态。

## Impact

仅调整 GPIO 引脚行与相应回放，沿用触区、引脚顺序、音效与电平写入逻辑。
