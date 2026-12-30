#!/bin/bash
# Build Orion's standard player with the putting extension and a local soundtrack.
set -eu -o pipefail
clip=$(realpath "${1:?Supply the original WebM file}")
cd "$(dirname "$0")/../.."
out="$PWD/build/putting"
project="$PWD/projects/PuttingChallenge"
cmake --preset release -B "$out" -DORION_EXTENSION="$project/Live.cpp"
cmake --build "$out" --parallel 4 --target player
ffmpeg -v error -nostdin -y -i "$clip" -map 0:a:0 -ac 1 -ar 48000 -f f32le "$out/PuttingChallenge.f32.tmp"
mv "$out/PuttingChallenge.f32.tmp" "$out/PuttingChallenge.f32"
SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=offscreen LIBGL_ALWAYS_SOFTWARE=1 \
    "$out/player" --smoke "$project/PuttingChallenge.world"
printf '%q %q\n' "$out/player" "$project/PuttingChallenge.world"
