#!/usr/bin/env bash
set -eo pipefail
cd "$(dirname "$0")/../.."
version=4.0.23
sdk="$PWD/.cache/emsdk"
cache="$PWD/.cache/web"
export HOME="$cache/home" TMPDIR="$cache/tmp" XDG_CACHE_HOME="$cache" npm_config_cache="$cache/npm"
mkdir -p "$HOME" "$TMPDIR"

pages=OFF
case "${1:-both}" in
    tab5|tab5x) boards=("$1") ;;
    both) boards=(tab5x tab5) ;;
    pages) boards=(tab5x tab5); pages=ON ;;
    *) echo "Usage: $0 [tab5x|tab5|both|pages]" >&2; exit 2 ;;
esac

if [[ ! -d "$sdk" ]]; then
    git clone --depth 1 --branch "$version" https://github.com/emscripten-core/emsdk.git "$sdk"
fi
if [[ ! -x "$sdk/upstream/emscripten/emcc" || ! -f "$sdk/.emscripten" ]]; then
    "$sdk/emsdk" install "$version"
    "$sdk/emsdk" activate "$version"
fi
if ! grep -Fxq "\"$version\"" "$sdk/upstream/emscripten/emscripten-version.txt"; then
    echo "Expected Emscripten $version in $sdk" >&2
    exit 1
fi
unset CMAKE_TOOLCHAIN_FILE
source "$sdk/emsdk_env.sh" >/dev/null
export EM_CONFIG="$sdk/.emscripten" EM_CACHE="$sdk/upstream/emscripten/cache"
for board in "${boards[@]}"; do
    variant=ON
    build="build/web/$board"
    output="$PWD/build/web/site"
    if [[ "$board" == tab5 ]]; then
        variant=OFF
        output="$output/tab5"
    fi
    if [[ "$pages" == ON ]]; then
        build="build/web/pages-$board"
        output="$PWD/build/web/site/pages/$board"
    fi
    "$sdk/upstream/emscripten/emcmake" cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DTAB5_WEB_PAGES="$pages" -DTAB5_BOARD_TAB5X="$variant" -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$output"
    cmake --build "$build" --target app_web_build --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-8}"
done
if [[ "$pages" == ON ]]; then
    cmake -Dsite="$PWD/build/web/site/pages" -P platforms/web/pages/bundle.cmake
fi
