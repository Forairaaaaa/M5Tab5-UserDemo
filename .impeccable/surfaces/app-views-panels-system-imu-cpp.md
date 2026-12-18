---
version: 1
slug: "app-views-panels-system-imu-cpp"
primary_target: "app/views/panels/system/imu.cpp"
related_targets: []
---

## Direction contract

THESIS — Experience. Tilt the tablet and see gravity at work through a few colored balls. Their weight and collisions tell the whole story.

OWN-WORLD — Keep the IMU popup and its placement. Use the camera preview's 20 px inset and concentric corners. The #1a1a1a field sits one RGB565 shade below the #232323 card. The biggest ball shares the launcher's #ff589d.

STORY — Tap the 140 × 140 white crosshair panel around the pink dot. At 99% of the box’s travel, all six balls begin moving under gravity as the largest starts to appear. They fade in 36 ms apart over 120 ms each. A damped spring peaks at 106% of the resting size after 230 ms and settles at 460 ms. Flick one while level or tap outside to return the empty box to the same square. The blue symbol on the left stays inactive on the launcher.

FIRST VIEWPORT — A 648 × 348 dark case above the IMU frames a 608 × 308 charcoal field with six distinct sizes of balls, largest pink. No labels, models, readouts, controls or close dot inside the box.

FORM — seed: none (pinned) “背景色换个暗色的吧，白色有点抢。然后触发展开收起的就背景板上的 imu 板大小就好了，不要现在带上左边” “感觉有点太深了，稍微靠卡片底色试试”

FINISH — unreviewed and undocumented is unfinished; this build ends with the finish review, the verdict, DESIGN.md, and every shipping raster carrying its provenance
