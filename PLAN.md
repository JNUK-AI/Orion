# Orion workbench plan

## OR-01 — Portable geometry review

The reference revision is `440f4cc7d88a6f451e5a9e6ff163644a2e7085ce`.
The [renderer contract](model/Orion.sysml#L238) reserves zero for a miss.
The [host architecture](ARCHITECTURE.md) separates project content from the editor and player.
This review introduces no change to the existing renderer.

| Candidate | Dependencies and tests | Decision |
| --- | --- | --- |
| [FrameGraph point, shift and render](src/orion/Spatial.cpp#L89) | GLM, three-dimensional frames, simulation time. [RigidFrames](tests/CoreSpatialTests.cpp#L11) checks precision, lifting and admission. | Retain in Orion. The graph camera uses a two-dimensional translation and scale. |
| [CorridorNetwork search and route](src/orion/Routing.cpp#L257) | Standard containers, slope, capacity, exclusion and cost policies. [RouteOrdering and ConstrainedPaths](tests/RoutingTests.cpp#L146) check equal paths and limits. | Retain corridor logic. Reuse deterministic ordering by stable identifiers as a test criterion for graph layout. |
| [Renderer pick](src/orion/graphics/Renderer.cpp#L54) and [read](src/orion/graphics/RendererImpl.h#L738) | OpenGL integer attachment, frame size and a current context. [Raster](tests/GraphicsAudioTests.cpp#L193) checks visible object identity. | Extract the top-left bounds and miss conventions into VictoriOS. Keep pixel reads and depth resolution in Orion. |
| [Editor pickSelection and focus](editor/Viewport.cpp#L139) | ImGui, ImGuizmo, GLM, world state and renderer. Raster tests cover the underlying pick. The input gesture needs a dedicated replay. | Retain editor gestures. Reuse selection by identifier in the workbench and keep its camera history in the application. |

### Reference for VO-03

Use half-open rectangles with inclusive left and top edges. Exclude right and bottom edges like the framebuffer bounds check.
An empty rectangle never matches. Test the point on a shared edge and a point beyond the viewport.
At an overlap, return the last painted visible identifier. Return zero if no rectangle covers the point.
This explicit two-dimensional paint rule replaces the need for depth testing in the portable view.
Keep graphics, window management, file access and project metadata outside the geometry library.

Recheck the pinned sources and exercise the existing CPU tests from a configured development build.

```sh
git show 440f4cc7d88a6f451e5a9e6ff163644a2e7085ce:src/orion/graphics/RendererImpl.h | sed -n '738,747p'
ctest --test-dir build/dev --no-tests=error --output-on-failure -R 'RigidFrames|RouteOrdering|ConstrainedPaths'
```

## OR-02 to OR-05 — Portable workbench

Use base 440f4cc7d88a6f451e5a9e6ff163644a2e7085ce with the local Scene changes.
The producer libraries use the VictoriOS worktree based on 935db0a43f2a9fecf995baba2cb69cf0434f1292.
The script input is Warspite WS-05 on base 7de0b949540564188ad6406ad62866a3cda06def.

* OR-02 adds [Scene](include/orion/Scene.h) and [three CPU tests](tests/CoreSceneTests.cpp).
  See R553 to R555 in [the model](model/Orion.sysml) and [the proof limits](verification/TCB.md).
  The CPU suite contains 508 cases. Selection survives a level change and a return to the saved camera.
* OR-03 uses [Replay](projects/workbench/Replay.cpp). Seven manual and scripted transitions agreed on grants, selection, highlights and visibility.
* OR-04 uses [Canvas](projects/workbench/Canvas.cpp). [Parity](projects/workbench/parity.mjs) compares native output with the browser ABI.
  The isolated module imports nothing. The browser draws labels, owns input and passes integral pixels to the module.
  Clang uses C++23, wasm32, -O2, -nostdlib, -mbulk-memory, -fno-rtti and -fno-exceptions.
  LLD has no entry point. The [build script](projects/workbench/build.sh) declares the exports and a 262144 byte stack.
  Run the commands below. Keep both generated assets identical to the Vanguard copies.
* OR-05 ports [grid cuts and interpolation](projects/workbench/Rim.ws) from edge_points.
  The host enumerates grid lines, sorts cuts and removes duplicate parameters.
  The two saved features retained all identifiers and point counts. Coordinates matched within 1e-9 grid units.
  See Vanguard data/migration/v1 for inputs and the independent Shapely reference. Raster processing stays with Orion.

```sh
sh projects/workbench/build.sh
cmp build/workbench/scene.wasm ../Vanguard/vanguard/workbench_assets/scene.wasm
cmp build/workbench/rules.mjs ../Vanguard/vanguard/workbench_assets/rules.mjs
(cd ../Vanguard && sh scripts/migration/clean.sh && python3 -m tests.accept_explorer)
```
