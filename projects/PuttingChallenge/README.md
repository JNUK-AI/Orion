# Lee Carvallo’s Putting Challenge

This demonstration runs once. The golfer selects the three wood, takes a power drive and watches the ball bounce into the car park. All the choices are part of the recording.

## Run the native player

Use the [Orion development tools](../../README.md#dependencies) and FFmpeg. Give the build script the absolute path to the supplied WebM recording. Run this command from the Orion root.

```sh
bash projects/PuttingChallenge/build.sh "/path/to/clip.webm"
```

The script builds the standard player with [the project extension](Live.cpp) and saves the mono soundtrack beside it. It runs a short offscreen check and prints the absolute launch command. Keep `PuttingChallenge.f32` beside the executable.

To start the demonstration from the Orion root, use the following command.

```sh
"$PWD/build/putting/player" "$PWD/projects/PuttingChallenge/PuttingChallenge.world"
```

Press Space to pause or resume. The player holds the closing shot. Press Escape to exit. The native camera uses the window aspect ratio. The film uses a 4:3 frame with an additional outline pass.

## Render the film

Use the [Orion development tools](../../README.md#dependencies) and FFmpeg with the OpenH264 and AAC encoders. Supply the original 39.78 s WebM clip. The repository does not include the recording.

From the Orion root, run the following command with the path to the clip.

```sh
bash projects/PuttingChallenge/render.sh "/path/to/clip.webm"
```

The script builds the optional `putting_challenge` target. It writes `build/PuttingChallenge/PuttingChallenge.mp4` at 1280 × 960 and 30 frames per second. Set `LIBGL_ALWAYS_SOFTWARE=1` for Mesa software rendering.

## How the shot works

- [Stage](Stage.cpp), [Golfer](Golfer.cpp) and [Course](Course.cpp) build the meshes with Orion and register them under local keys (R03).
- [Action](Action.cpp) poses the joints and club. [Take](Take.cpp) advances the Orion sequence by two 60 Hz ticks per frame (R20). The speech level controls the mouth.
- [Course](Course.cpp) aims the camera at the ball. Each gravity arc uses the interval between recorded impacts. The shot uses authored contact times and a rolling stop.
- [Take](Take.cpp) reads the Orion render target (R08) and adds dark outlines at colour boundaries. FFmpeg encodes the new frames with the supplied audio.

The [sequence](Sequence.cpp) supplies the same poses to the exporter and player. Only the project build registers the camera behaviour and system (R10 and R11). No source video frames enter either presentation.
