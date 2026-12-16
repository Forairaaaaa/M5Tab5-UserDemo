## Context

此前 HIGH 的按钮底色带有明显橘调。

## Goals / Non-Goals

调整 HIGH 的色相，保留 LOW、布局和操作行为。

## Decisions

使用红色按钮和浅红色计数，按压时降低按钮明度。文字使用深红以便在两种背景上阅读。

## Risks / Trade-offs

RGB565 量化会改变通道值，回放通过通道差值验证红色色相。
