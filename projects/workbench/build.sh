#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
out="$PWD/build/workbench"
app=projects/workbench
libs=${VICTORIOS_LIBS:-../victorios/userspace/libs}
ws=${WARSPITE:-../Warspite/build/warspite}
cxx=${CXX:-/usr/bin/clang++}
mkdir -p "$out"
set -- -std=c++23 -Wall -Wextra -Wpedantic -Werror -O2 -Iinclude -I"$libs/diagram/include" \
    "$app/Canvas.cpp" src/orion/Scene.cpp "$libs"/diagram/src/*.cpp
"$cxx" "$@" "$app/Native.cpp" -o "$out/native"
"$cxx" "$@" --target=wasm32 -nostdlib -mbulk-memory -fno-rtti -fno-exceptions \
    -Wl,--no-entry -Wl,--strip-all -Wl,--export=addNode -Wl,--export=addLink -Wl,--export=arrange -Wl,--export=change -Wl,--export=activeId -Wl,--export=navigate -Wl,--export=positionCamera -Wl,--export=coordinate -Wl,--export=resize -Wl,--export=paint -Wl,--export=bound -Wl,--export=hit -Wl,-z,stack-size=262144 -o "$out/scene.wasm"
node "$app/parity.mjs" "$out/scene.wasm" "$out/native"
"$ws" --target=bc "$(dirname "$ws")/../examples/scene.ws" >"$out/scene.wsbc"
"$ws" --target=js "$(dirname "$ws")/../examples/scene.ws" >"$out/rules.mjs"
cmake -S "$libs/wsbc" -B "$out/runtime" -G Ninja -DCMAKE_CXX_COMPILER="$cxx" -DBUILD_TESTING=OFF
cmake --build "$out/runtime" --target wsbc
"$cxx" -std=c++23 -Wall -Wextra -Wpedantic -Werror -Iinclude -I"$libs/wsbc/include" \
    "$app/Replay.cpp" src/orion/Scene.cpp "$out/runtime/libwsbc.a" -o "$out/replay"
"$out/replay" "$out/scene.wsbc"
