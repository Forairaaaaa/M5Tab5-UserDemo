# M5Tab5 User Demo

User demo source code of [M5Tab5](https://docs.m5stack.com/en/products/sku/k145) and M5Tab5X (SKU: C145-X/K145-X).

## Application layout

The [desktop entry](platforms/desktop/main.cpp),
[browser entry](platforms/web/main.cpp) and
[device entry](platforms/tab5/main/app_main.cpp) prepare the hardware,
input and renderer. All three drive [App](app/app.h) through the same
[update loop](app/app.cpp). The TAB letters open in perspective over 450 ms
as the version fades in. The 5 or 5X then slides in from the right and
settles with a small rebound. On the boards, the startup sound plays once
when the suffix first comes within eight pixels of its final position.

The first time the Wi-Fi card fully opens, the device starts its access
point and HTTP server in the background. They stay active when the card closes.

Tap the P4, PSRAM or Flash symbol to open the same [system overview](app/views/panels/system/chip.cpp).
It opens above the three symbols. Tap the same symbol again or anywhere
outside the panel to dismiss it. The left column groups the board's P4 icon,
chip revision, core count, CPU clock and the firmware version shown at
startup. The right column shows the PSRAM clock and Flash capacity. Each
memory bar shows how much of the PSRAM or internal byte-addressable heap
is free, both in bytes and as a percentage. The opening preview includes
the first readings. Memory, uptime and CPU temperature refresh once a
second while the card is open. Web and desktop use simulated readings.

Tap the white crosshair panel around the pink IMU dot to open the
[ball box](app/views/panels/system/imu.cpp). The box expands from and
returns to the same square. The blue symbol to its left stays inactive.
As the box reaches its full size, the balls fade in from largest to smallest
with a gentle spring. On a tilted board they start rolling as the first ball
appears. Closing the box clears the balls immediately.
Tilt the board to roll the balls downhill, or flick one to set it moving.
In the Web gallery, move the pointer off the tablet to let it tilt again.
Standalone previews and the desktop simulator start level. Tap outside the
box to close it.

| Directory | What to change here |
| --- | --- |
| [views](app/views) | Boot animation, home screen and peripheral windows |
| [widgets](app/widgets) | Reusable popups, notices and scrolling |
| [graphics](app/graphics) | Renderer, text drawing and theme |
| [assets](app/assets) | Images, fonts and icons |
| [audio](app/audio) | Feedback tones and melodies |
| [hal](app/hal) | Device state, commands and input events |

The [home view](app/views/home/view.cpp) owns layout and touch targets.
The [presenter](app/views/home/presenter.cpp) handles gestures and reads
the HAL directly. Its [switch handlers](app/views/home/switches.cpp)
manage device commands and connection notices.

The [home clock](app/views/home/clock.cpp) uses MooncakeUI NumberFlow for
the six digits in `HH:MM:SS`. The colons stay fixed while changed digits roll
up. Opening a card freezes a complete reading. Closing it shows the current
time immediately, as does the Web preview with reduced motion enabled.

When adding a panel, check how similar panels prepare their opening preview.
[RTC](app/views/panels/system/rtc.cpp) and [P4](app/views/panels/system/chip.cpp)
populate readouts on the first update. [SD](app/views/panels/media/sd_card.cpp)
waits until the panel opens before mounting the card and scanning files.

Implement the window alongside related panels, declare
its factory in [panel.h](app/views/panels/panel.h) and list its source in
[sources.cmake](app/sources.cmake). Connect the touch target in the home
view to the factory in `HomePresenter::activate`. Add a replay under
[tests/views/panels](tests/views/panels) and register it in
[tests/CMakeLists.txt](tests/CMakeLists.txt) for both boards.

## Build

### Fetch Dependencies

```bash
python3 fetch_repos.py
```

The script fetches the exact commits in `repos.json`. Re-running it reuses
clean checkouts at those commits. A different commit, local changes or a
non-Git directory stop setup without overwriting that directory. Move the
conflicting checkout aside before retrying if you want a fresh copy.

The demo has one boot sequence and one home screen. MooncakeUI provides
rendering, hit testing and animation. All three platforms use the pinned
`dependencies/mooncake-ui` checkout.

When upgrading a previous checkout, keep your existing SDK. Move any
conflicting pinned checkout aside and rerun the script. Use a fresh CMake
build directory and a fresh firmware configuration for each board. Back up
any custom board settings first. Other old dependency folders can stay in
place.

## Web Build

On Linux, WSL or macOS, use Bash, Git, Python 3, CMake 3.21 or later and Ninja.
After fetching dependencies, run

```bash
./platforms/web/build.sh
python3 -m http.server 8125 --bind 127.0.0.1 --directory build/web/site
```

Open [Tab5X](http://127.0.0.1:8125/) or [Tab5](http://127.0.0.1:8125/tab5/).
The app runs locally in the browser. Click, tap or drag on the canvas.
The silent startup takes about 1.6 seconds after loading, or 0.75 seconds
with reduced motion enabled.
The preview uses simulated peripherals and does not access the host camera,
microphone or filesystem.

Both Web builds simulate battery discharge near the demo reference of
7.86 V and −0.48 A at full brightness. Dimming the backlight gradually
reduces current draw and lets voltage rise slightly. These values are
illustrative. Mic Test shows independent filtered noise on the two channels.
Recording increases the amplitude. Music Test shows a low noise floor at
rest and follows the speaker volume during simulated playback.

The first build downloads Emscripten 4.0.23 and its Node runtime into
`.cache/emsdk`. The script keeps its configuration and caches under the
repository's `.cache/` and only sets environment variables for the build.
To iterate, leave the server running, rebuild with `./platforms/web/build.sh tab5x`
or `./platforms/web/build.sh tab5`, then refresh the corresponding page.

### Widget gallery

Run `./platforms/web/build.sh pages` and open the
[gallery](http://127.0.0.1:8125/pages/) on the same server.
The self-contained `build/web/site/pages/` directory can also be served under
a repository path. The gallery loads Tab5 first and starts Tab5X only when
selected. WebGL 2 reuses the frozen home and card textures while animating
popup shapes and shadows. Canvas 2D handles browsers without WebGL 2.

Hover over the device to steady it. Use the dots, the adjacent bezels or the
left and right arrow keys to change boards. Swipe on the bezel or in the white
space to switch without interfering with touchscreen gestures. Each board
keeps its current panel and settings while parked at the side. Only the
selected board runs the simulator and updates its floating pose.

The Web IMU shows the projection of 1 g onto the tablet's axes to one decimal
place. The dot and readings follow the same tilt as the case. When the tablet
rests face up, the readings settle at X=0.0, Y=0.0 and Z=1.0. Both standalone
previews and the reduced-motion gallery use this level pose.

The gallery follows the system appearance by default. Use the moon or sun in
the top right to switch themes. Choosing the system's current theme restores
automatic switching. The GitHub icon opens the project in a new tab.

### Deploy to GitHub Pages

Once the [workflow](.github/workflows/pages.yml) is on the default branch,
set **Settings → Pages → Build and deployment → Source** to **GitHub Actions**.
Open **Actions → Deploy gallery to GitHub Pages → Run workflow**, select the
branch to publish and confirm. Each manual run publishes `build/web/site/pages/`
at the site root. Pushes and pull requests do not trigger deployment.

### Browser tests

The optional [browser smoke test](tests/web/preview.cjs) exercises both
layouts, including scaled touch input, interrupted transitions, GPIO and SD
scrolling, and music controls. The [gallery test](tests/web/gallery.cjs) also
checks tilt, hover, paging, state retention, reduced motion and WebGL context loss.
With both previews and the gallery served, run these from the project root.

```bash
(
  source .cache/emsdk/emsdk_env.sh
  export PATH="$(dirname "$EMSDK_NODE"):$PATH"
  export npm_config_cache="$PWD/.cache/web/npm" NODE_PATH="$PWD/.cache/web/node_modules"
  export PLAYWRIGHT_BROWSERS_PATH="$PWD/.cache/web/browsers"
  npm install --prefix .cache/web --no-save --ignore-scripts playwright-core@1.64.1
  if [ "$(uname)" = Darwin ]; then
    export PLAYWRIGHT_CHANNEL=chromium
    node .cache/web/node_modules/playwright-core/cli.js install chromium --no-shell
  else
    node .cache/web/node_modules/playwright-core/cli.js install chromium --only-shell
  fi
  node tests/web/preview.cjs
  node tests/web/gallery.cjs
)
```

## Desktop Build

#### Tool Chains

Use CMake 3.21 or later, a C++20 compiler, Python 3 and SDL2.
Optional FFmpeg support converts the bundled music to a WAV next to the desktop executable at build time.

```bash
sudo apt install build-essential cmake libsdl2-dev python3
```

#### Build and run

From the repository root, build the default Tab5X layout or select Tab5.
Each executable stays in its own build directory.

```bash
cmake -S . -B build/tab5x
cmake --build build/tab5x --target app_desktop_build -j8
./build/tab5x/desktop/app_desktop_build
```

```bash
cmake -S . -B build/tab5 -DTAB5_BOARD_TAB5X=OFF
cmake --build build/tab5 --target app_desktop_build -j8
./build/tab5/desktop/app_desktop_build
```

The desktop simulates device commands and uses the process clock for RTC
settings. Audio, camera hardware and power management need device verification.

Run the headless interaction tests for both layouts with the same dependencies.

```bash
cmake -S tests -B build/tests -DCMAKE_BUILD_TYPE=Release
cmake --build build/tests -j8
ctest --test-dir build/tests --output-on-failure
```

See the [asset notes](app/assets/README.md) for image and font generation.

## IDF Build

#### Tool Chains

Use ESP-IDF **v5.5.5** with the two patches below, and that SDK's own Python
environment and toolchain. Load the SDK environment before configuring or building.

The component versions are pinned to the existing dependency set, including
`esp_video 2.5.0`, `esp_ipa 2.4.0` and `esp_cam_sensor 2.6.0`.
ESP-IDF 6.x is not supported: with the pinned IPA component, camera initialization
on P4 revisions below 3.0 may panic with an illegal instruction
([esp-video-components issue #99](https://github.com/espressif/esp-video-components/issues/99)).

#### Required ESP-IDF Patches

Both patches are official Espressif fixes from the ESP-IDF `release/v5.5` branch
that are not included in v5.5.5. The bundled files are the unmodified upstream patches.

- [PPA rotation patch](patches/esp-idf-e106b16-ppa-rotation.patch), from
  [commit e106b16](https://github.com/espressif/esp-idf/commit/e106b16b9adf5af60785a3ee8032cf6e877edfe4).
  The DSI output path uses PPA for rotation. This patch corrects the DIG-734
  workaround's width/height calculations for 90/270-degree rotation, preventing
  affected PPA transfers from missing the completion interrupt and leaving the UI
  frozen while waiting for the transfer to finish.
- [MPLL calibration patch](patches/esp-idf-f957936-mpll-calibration.patch), from
  [commit f957936](https://github.com/espressif/esp-idf/commit/f9579368e4e8786336bf9a02aae6da07b60e6373).
  It fixes ESP32-P4 MPLL calibration failures. The MPLL clocks PSRAM; on P4
  revision 3.x the patch uses a revision-specific MPLL configuration at startup
  and after light sleep.

The PPA commands below check and apply only the driver file; the patch's test
changes are not needed to build the firmware.

From this repository root, with the ESP-IDF environment loaded, check whether the
patches are already applied. Skip each patch whose reverse check succeeds:

```bash
ppa_patch_path="$PWD/patches/esp-idf-e106b16-ppa-rotation.patch"
mpll_patch_path="$PWD/patches/esp-idf-f957936-mpll-calibration.patch"
git -C "$IDF_PATH" apply --reverse --check --include='components/esp_driver_ppa/src/ppa_srm.c' "$ppa_patch_path"
git -C "$IDF_PATH" apply --reverse --check "$mpll_patch_path"
```

For each patch that is not applied yet, run its check and apply it only if the
check succeeds, then rebuild and flash the firmware:

```bash
git -C "$IDF_PATH" apply --check --include='components/esp_driver_ppa/src/ppa_srm.c' "$ppa_patch_path"
git -C "$IDF_PATH" apply --include='components/esp_driver_ppa/src/ppa_srm.c' "$ppa_patch_path"

git -C "$IDF_PATH" apply --check "$mpll_patch_path"
git -C "$IDF_PATH" apply "$mpll_patch_path"
```

#### Build

```bash
cd platforms/tab5
```

```bash
idf.py build
```

#### Flash

```bash
idf.py flash
```

### Device Build Configuration

Run menuconfig from `platforms/tab5`:

```bash
idf.py menuconfig
```

Then open
`Component config -> Hardware settings -> Chip revision`.

| Hardware | Select ESP32-P4 revisions < 3.0 | CPU | PSRAM |
|---|---|---|---|
| Tab5 with P4 revision < 3.0 | Enable | 360 MHz | 200 MHz |
| Tab5X with P4 revision >= 3.0 | Disable | 400 MHz | 250 MHz |

The default configuration targets Tab5X. For Tab5, enabling the option is the
only change needed: the project then selects Rev v1.0 as the minimum supported
revision, and ESP-IDF switches the CPU and PSRAM to the values above. Keep the
minimum revision at v1.0 or later, because the camera's lens shading and
white-balance correction are only built for those revisions.

The option also places the ESP-Hosted Wi-Fi buffers: PSRAM with a 64-byte L2
cache line on Tab5, which has less internal RAM, and internal RAM with a 128-byte
line on Tab5X. An existing `sdkconfig` keeps its values when you switch boards;
if they do not match, the build stops and names the menuconfig settings to change.

Build separate firmware for the two revision families. ESP-IDF selects the
MIPI DSI PHY reference clock from this revision configuration automatically.
The configuration is saved in the project's `sdkconfig`. The defaults use
`-Os` with `-O3` for the entrance and card compositor. The demo skips the
boot-time PSRAM memory test. Enable `CONFIG_SPIRAM_MEMTEST` for board
diagnostics. Existing configurations keep their previous setting.

The firmware remembers brightness and volume in NVS. With no saved settings,
brightness starts at 100, the startup sound plays at 80 and home volume is 60.
Once set, the saved volume also applies to the startup sound, including mute.

The [shared theme](app/graphics/theme.h) provides dark surfaces and Montserrat 22.
Images and bitmap fonts are compiled into the application. The display
uses RGB565 strips. Both boards draw into two alternating 16-row DMA strips in
internal SRAM (80 KiB total). If internal memory is tight, the display uses
32-row strips in PSRAM. Both boards commit complete frames to the DSI back
buffer and wait for scanout before reusing the old page.

The browser and both boards use the last 450 ms of startup for the home
screen entrance. The browser renders the perspective transform live. With
reduced motion enabled, the browser fades the wordmark in place and cuts to
the home screen. The boards prepare RGB565 frames in PSRAM during startup,
reduce resolution during fast motion and release the frames when the live
home screen takes over. Once the wordmark has settled and the frames are
ready, the firmware can start the entrance early. The original timing remains
the fallback for a slow or incomplete bake.

All 15 cards expand from their launcher buttons. The far edge moves first,
and the near edge catches up before the spring settles. Taps can reverse
the motion at any point. The launcher stays frozen at its original size
and brightness until the last card closes. Only the area under the card
shadow softens as the card settles.

Both boards show a lightweight skeleton while opening, then reveal the
preview at 99% of the spring's travel. The animation and camera share two
full-screen RGB565 buffers in PSRAM. Desktop and Web show the preview
earlier. The browser respects reduced motion by skipping the bend.
All platforms use a skeleton when closing.

Tab5 and Tab5X use a lightweight shadow during fast travel and dismissal.
The PPA blends a cached alpha mask over the frozen launcher. While the card
moves, the second core prepares two sets of edge strips for its destination,
using five full-resolution Gaussian images in PSRAM. The renderer reuses
these strips during rebound and skips pixels behind opaque content.
`tools/bake_shadow.py` generates the shadow and blend tables at build time.
The simulator uses floating-point rendering throughout the transition.

Keep the main task stack at the project default of 24 KiB when moving custom settings
into a fresh configuration.

For separate build trees, run the following from `platforms/tab5` in a
fresh checkout. The Tab5 setup creates a small defaults file under
the build directory.

```bash
mkdir -p build/config
idf.py -B build/tab5x -D SDKCONFIG="$PWD/build/config/tab5x.sdkconfig" build
printf '%s\n' 'CONFIG_ESP32P4_SELECTS_REV_LESS_V3=y' > build/config/tab5.defaults
idf.py -B build/tab5 -D SDKCONFIG="$PWD/build/config/tab5.sdkconfig" \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;$PWD/build/config/tab5.defaults" build
```

#### ESP32-C6 Coprocessor

Wi-Fi runs on the on-board ESP32-C6 through ESP-Hosted, and the host side uses
`esp_hosted` 2.12.12. If the C6 still runs older ESP-Hosted firmware, opening
the Wi-Fi card can log a version mismatch such as `Co-proc [0.0.0]`. Update the C6 to the
matching ESP-Hosted slave firmware to clear it. The merged image for the C6
(ESP-Hosted 2.12.12, SDIO, written at offset 0x0) and its flash command are in
`platforms/tab5/wifi_c6_fw`.

## Acknowledgments

This project references the following open-source libraries and resources:

- https://www.heroui.com
- https://github.com/Forairaaaaa/mooncake-ui
- https://github.com/alexreinert/piVCCU/blob/master/kernel/rtc-rx8130.c
- https://components.espressif.com/components/espressif/esp_cam_sensor
- https://components.espressif.com/components/espressif/esp_ipa
- https://components.espressif.com/components/espressif/esp_sccb_intf
- https://components.espressif.com/components/espressif/esp_video
- https://github.com/jarzebski/Arduino-INA226
- https://github.com/boschsensortec/BMI270_SensorAPI
