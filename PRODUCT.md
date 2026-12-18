# Product

<!-- impeccable:product-schema 1 -->

## Platform

web

## Product Purpose

M5Tab5 User Demo lets people explore the Tab5 and Tab5X and check individual
components from the board diagram. The web demo opens on Tab5 and lets
people switch to Tab5X without losing either board's state.
The same MooncakeUI application runs on the device and in the desktop simulator.

## Operating Context

The board uses a 1280 × 720 touchscreen. The web demo scales that screen and
maps pointer and touch input back to its coordinates. A tap on P4, PSRAM or
Flash opens one system overview above the three symbols. Tap outside the
card, including on the same component, to return to the diagram.

## Capabilities and Constraints

Each board has its own launcher artwork and ESP32-P4 configuration. The
firmware reads device status through the HAL. Web and desktop simulate
the readings and track uptime from each board's own start. The overview
shows physical Flash capacity and the fraction of each memory pool
available to allocate.
