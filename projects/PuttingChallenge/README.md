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

Press Space to pause or resume. The player holds the closing shot. Press Escape to exit. The native camera uses the window aspect ratio. The film uses a 4:3 frame. Both use the same real-time cel shading and outlines.

## Render the film

Use the [Orion development tools](../../README.md#dependencies) and FFmpeg with the OpenH264 and AAC encoders. Supply the original 39.78 s WebM clip. The repository does not include the recording.

From the Orion root, run the following command with the path to the clip.

```sh
bash projects/PuttingChallenge/render.sh "/path/to/clip.webm"
```

The script builds the optional `putting_challenge` target. It writes `build/PuttingChallenge/PuttingChallenge.mp4` at 1280 × 960 and 30 frames per second. Set `LIBGL_ALWAYS_SOFTWARE=1` for Mesa software rendering.

## How the shot works

- [Stage](Stage.cpp), [Golfer](Golfer.cpp) and [Course](Course.cpp) build the meshes with Orion and register them under local keys (R03).
- [Action](Action.cpp) poses a 29-joint [Orion skeleton](../../docs/Extensions.md#animate-a-skeleton). The wrists follow the grip and the ankles follow the stance. The elbows and knees have hinge limits. The speech level controls the mouth.
- [Golfer](Golfer.cpp) weights the shirt between the pelvis and chest. Both trouser panels share a waist and bend across the knees. [Live](Live.cpp) publishes each deformed mesh on the same entity.
- [Course](Course.cpp) aims the camera at the ball. Each gravity arc uses the interval between recorded impacts. The shot uses authored contact times and a rolling stop.
- [Stage](Stage.cpp) sets [shade strength and contour opacity](../../docs/Extensions.md#cel-shading-and-outlines) for each part (R556 and R557). The face and hands use softer shadows than the cap. The scenery uses lighter contours.
- [Take](Take.cpp) advances the Orion sequence by two 60 Hz ticks per frame (R20) and reads the render target (R08). FFmpeg encodes the frames with the supplied audio.

The [sequence](Sequence.cpp) supplies the same poses to the exporter and player. Only the project build registers the camera behaviour and system (R10 and R11). No source video frames enter either presentation.

## Geometry checks

The first version scaled the arms to fit each pose. During the greeting the forearm changed from 0.245 m at 4.8 s to 0.354 m at 5.1 s. The [player tests](PlaybackTests.cpp) now check the length of each 0.312 m arm segment and the elbow connections on all 1,641 visible ticks. They also check the grip, the stationary shoes during the greeting and the change in shirt geometry. Run these tests after the native build.

```sh
ctest --test-dir build/putting -R '^Standalone[.]PuttingChallenge' --output-on-failure
```
