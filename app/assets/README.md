# Artwork

The repository stores tightly packed pixels. Each filename follows
`name.widthxheight.rgb565` or `name.widthxheight.argb8888`. Both formats use
little-endian words, starting at the top left. Rows have no padding.

- `images/common` contains the cursor and I²C artwork.
- `images/tab5` and `images/tab5x` provide the same names for the corresponding
  board. Only Tab5X provides `sw_s_on` and `sw_s_off`.
- RGB565 uses bits 15–11 for red, 10–5 for green and 4–0 for blue.
- ARGB8888 words use premultiplied channels, with alpha in bits 31–24.

The original color arrays from `3f1e630` were copied byte for byte for the
31 opaque images. The two model suffixes and the pointer used a separate
alpha plane following the RGB565 words. For each pixel, expand 5-bit channels
with `(v << 3) | (v >> 2)` and 6-bit channels with `(v << 2) | (v >> 4)`.
Store each expanded channel as `(channel * alpha + 127) / 255` with integer
division, retaining the original alpha.

The binary files are the source assets. CMake runs `tools/embed_images.py`
with Python 3 on the common and selected board directories. It checks sizes
and writes aligned arrays and MooncakeUI surface views into the build tree.
To change an image, replace its packed pixels and update its dimensions in
the filename and test. Reconfigure after adding or renaming files.

From the project root, run the standalone tests with just MooncakeUI present
in `dependencies/mooncake-ui`.

```sh
cmake -S tests -B build/tests
cmake --build build/tests -j
ctest --test-dir build/tests --output-on-failure
```
