#!/bin/bash
# It opens a URL with fork, so it is built with fork. SDL 2.32.8 with no display and no sound card (the dummy drivers), and its own test programs.
NAME=sdl2 KIND=fork URL=https://codeload.github.com/libsdl-org/SDL/tar.gz/refs/tags/release-2.32.8
SUM=dd35e05644ae527848d02433bec24dd0ea65db59faecf1a0e5d1880c533dac2c
. "$(dirname "$0")/common.sh"
# On the host, SDL is told there is no linux/input.h: its dummy video driver declares SDL_EVDEV_Init otherwise than evdev does,
# which WebAssembly traps on, and there is no input device to read.
OPTS="-DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=ON -DSDL_TESTS=ON -DSDL_VULKAN=OFF"
linux () { tree "$L" && cmake -G Ninja -S "$L" -B "$L/build" -DCMAKE_BUILD_TYPE=Release $OPTS && cmake --build "$L/build" -j "$JOBS"; }
host () { tree "$W/src" && wasm_env && WASIXCC_RUN_WASM_OPT=no wasm_cmake -S "$W/src" -B "$W/build" $OPTS -DHAVE_LINUX_INPUT_H=0 && cmake --build "$W/build" -j "$JOBS"; }
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
test_linux () { ctest --test-dir "$L/build" -j "$JOBS" --timeout 600 --output-on-failure ${ONLY:-}; }
test_host () { wasm_env && ctest --test-dir "$W/build" -j "$JOBS" --timeout 600 --output-on-failure ${ONLY:-}; }
recipe "$@"
