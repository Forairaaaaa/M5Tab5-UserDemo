---
version: 1
slug: "app-views-panels-system-chip-cpp"
primary_target: "app/views/panels/system/chip.cpp"
related_targets: []
---

## Direction contract

THESIS — Operate. A person checking a Tab5 in room light can read the running board's identity, physical capacities and available memory in one glance, without navigating a settings tree.

OWN-WORLD — The panel repeats the red P4 mark from the board's launcher at native resolution. Fine dividers follow the RTC panel. White Montserrat numerals and mint tracks distinguish total capacity from free memory.

STORY — Tap P4, PSRAM or Flash. The same read-only view expands from that component. Check free memory and watch uptime advance. Tap the original component again or anywhere outside to close.

FIRST VIEWPORT — A 560 × 344 panel sits 50 pixels above P4 on the 1280 × 720 screen. The left column groups the mark, model, board revision, CPU specs and firmware version. The right column pairs each memory bar with its capacity and free readings. Flash, CPU temperature and uptime align below.

FORM — seed: none (pinned) “一张总览卡，显示芯片、内存、Flash 和实时系统状态” “三个图标都打开同一张总览卡”

FINISH — unreviewed and undocumented is unfinished; this build ends with the finish review, the verdict, DESIGN.md, and every shipping raster carrying its provenance
