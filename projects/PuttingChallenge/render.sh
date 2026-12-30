#!/bin/bash
# Render the picture in Orion and use only the supplied audio stream.
set -eu -o pipefail
clip=$(realpath "${1:?Supply the original WebM file}")
cd "$(dirname "$0")/../.."
cmake --preset dev
cmake --build --preset dev --target putting_challenge

out="$PWD/build/PuttingChallenge"
mkdir -p "$out"
renderer="$PWD/build/dev/projects/PuttingChallenge/putting_challenge"
work=$(mktemp -d "$out/take.XXXXXXXX")
cd "$work"
ffmpeg -v error -nostdin -i "$clip" -map 0:a:0 -ac 1 -ar 48000 -f f32le sound.raw
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy "$renderer" 1280 0 1193 |
    ffmpeg -nostdin -v warning -f rawvideo -s 1280x960 -pix_fmt rgb24 -framerate 30 -i - \
        -i "$clip" -map 0:v:0 -map 1:a:0 -t 39.767 \
        -vf 'gblur=sigma=0.54:steps=2,scale=out_color_matrix=bt709,format=yuv420p' \
        -colorspace bt709 -color_trc bt709 -color_primaries bt709 \
        -c:v libopenh264 -b:v 8500k -g 90 -profile:v high -c:a aac -b:a 192k \
        -movflags +faststart -metadata title="Lee Carvallo’s Putting Challenge | Orion" film.mp4
frames=$(ffprobe -v error -select_streams v:0 -count_frames -show_entries stream=nb_read_frames -of csv=p=0 film.mp4)
test "$frames" = 1193
mv film.mp4 "$out/PuttingChallenge.mp4"
printf 'Wrote %s/PuttingChallenge.mp4\n' "$out"
