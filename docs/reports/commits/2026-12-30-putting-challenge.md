# Putting Challenge in the Orion player

30 December 2026

## 1. Executive Summary

The Putting Challenge project plays a scripted golf shot in the native Orion player.
The player and the film exporter use the same scene and timing.
All nine standalone checks passed.
The default editor stays empty.

## 2. Architectural and Behavioural Analysis

The [project](../../../projects/PuttingChallenge/README.md) supplies the meshes, camera, poses and sound cues.
The extension waits for a visible root camera with the `PuttingChallenge` behaviour.
It creates the scene in the Play copy and keeps the final view after the ball stops.
The original world keeps its single camera.

```mermaid
flowchart LR
    A[Local recording] --> B[Mono samples]
    B --> C[Speech level]
    B --> D[One sound cue]
    C --> E[Shared sequence]
    F[Course and golfer] --> E
    E --> G[Native player]
    D --> G
    E --> H[Offscreen renderer]
    H --> I[Outline and encode]
    A -->|Audio| I
```

The project uses the existing mesh and render interfaces under `R03` and `R08`.
The registry and simulation supply the extension points under `R10`, `R11` and `R20`.

## 3. Mathematical and Scientific Formulation

Each film frame advances the simulation by two ticks.
The speech calculation uses a 50 ms window.
The sequence closes the mouth during the menu tones.

$$
\Delta t = \frac{2}{60}\,\mathrm{s} = \frac{1}{30}\,\mathrm{s},
\qquad N = 48\,000\,\mathrm{Hz} \times 0.050\,\mathrm{s} = 2\,400
$$

## 4. Quantitative Findings and Visualisations

The exported film contains 1,193 frames at 1,280 by 960 pixels.
Six sampled player frames matched the earlier build byte for byte after the code changes.

![Lines added and removed by directory](figures/2026-12-30-putting-challenge-diff-profile.svg)

## 5. Verification Evidence

| Check | Result |
| --- | --- |
| `build/putting/player --smoke projects/PuttingChallenge/PuttingChallenge.world` | Passed with Mesa software rendering |
| `ctest --test-dir build/putting -R '^Standalone[.]'` | All 9 tests passed in 0.37 s |
| `clang-tidy` with `build/putting` and `build/dev` | Cleared all 55 findings in `Live.cpp`, `PlaybackTests.cpp` and `Sequence.cpp` |
| `ffprobe` on the local export | Confirmed the frame count, dimensions and frame rate |

The [playback tests](../../../projects/PuttingChallenge/PlaybackTests.cpp) check the camera, the single audio cue and the final view.
A fresh session returns to the opening shot.
An empty project creates no scene and plays no sound.

## 6. Risks and Limitations

The contact times follow the supplied performance.
The demonstration accepts no club or power input.
The build script needs the local recording to prepare the sound file.
The repository contains the source and project data only.
The rendering checks used software rendering and leave physical hardware performance unmeasured.
