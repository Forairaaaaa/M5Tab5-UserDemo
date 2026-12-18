# Artwork

The repository stores tightly packed pixels. Each filename follows
`name.widthxheight.rgb565` or `name.widthxheight.argb8888`. Both formats use
little-endian words, starting at the top left. Rows have no padding.

- `images/common` contains the cursor and I²C artwork.
- `images/tab5` and `images/tab5x` provide the same names for the corresponding
  board. Only Tab5X provides `sw_s_on` and `sw_s_off`.
- RGB565 uses bits 15–11 for red, 10–5 for green and 4–0 for blue.
- ARGB8888 words use premultiplied channels, with alpha in bits 31–24.

The 31 opaque images were originally copied byte for byte from `3f1e630`.
The Tab5 launcher, switches and arrows now use the Tab5X background
(`0xE73C`, or `#E7E7E7`). In those layers, RGB565 values with red and blue
in 28–29 and green in 57–58 map to that single gray. Other values are unchanged.

The two model suffixes and the pointer used a separate
alpha plane following the RGB565 words. For each pixel, expand 5-bit channels
with `(v << 3) | (v >> 2)` and 6-bit channels with `(v << 2) | (v >> 4)`.
Store each expanded channel as `(channel * alpha + 127) / 255` with integer
division, retaining the original alpha.

The binary files are the source assets. CMake runs `tools/embed_images.py`
with Python 3 on the common and selected board directories. It checks sizes
and writes aligned arrays and MooncakeUI surface views into the build tree.
To change an image, replace its packed pixels and update its dimensions in
the filename and test. Reconfigure after adding or renaming files.

From the project root, run the standalone tests with SDL2 installed and MooncakeUI present
under `dependencies/`.

```sh
cmake -S tests -B build/tests
cmake --build build/tests -j
ctest --test-dir build/tests --output-on-failure
```

## Text and file icons

Montserrat Medium is by [the Montserrat Project authors](https://github.com/JulietaUla/Montserrat).
The unmodified TTF and its [SIL Open Font License](fonts/OFL.txt) are bundled
in `fonts/`. The source matches the typeface used for the baseline, distributed
in `scripts/built_in_font` at LVGL commit
`85aa60d18b3d5e5588d7b247abf90198f07c8a63`. The baker verifies its SHA-256.

The checked-in bitmap headers are sufficient for normal builds. To regenerate
them with the pinned MooncakeUI font baker, use Python 3.12 with Pillow 12.2.0
(FreeType 2.14.3 with RAQM support) and run `python3 tools/bake_fonts.py`. The script preserves
the baseline line heights and baselines for sizes 16, 18, 22, 24, 28 and 36.
Each size contains printable ASCII plus ° ± µ × Ω … at 4 bits per pixel.
The home clock and system uptime share a [22 px subset](fonts/clock_22.h)
with tabular figures (`tnum`), a colon, and the `d` and space used after the
day count. Each digit advances 15 pixels so the separators stay fixed.
The [20 px power monitor](fonts/readout_20.h) and [16 px IMU](fonts/readout_16.h)
use the same tabular figures. The V and A suffixes share an advance, as do
the IMU's minus sign and leading space, keeping the decimal points stationary.
Characters outside this set fall back to a question mark. The default text
style is Montserrat 22 on a dark panel. The file and folder icons are original
monochrome masks in `file_icons.h`, drawn in the list's blue and yellow.

The standalone `fonts` test accepts an optional output path for a 960 × 432
RGB565 preview. It uses only compiled glyphs, including for the long file name
and serial log samples.

For the interactive SDL2 demo, follow the [desktop build instructions](../../README.md#desktop-build).
Both layouts use the same compiled bitmap fonts, including the calendar,
file browser and serial monitor.
