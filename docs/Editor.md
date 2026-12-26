# Editor and player

[Build Orion](../README.md#quick-start) and run these commands from the repository root. Both programs open the same saved world.

```sh
./build/release/editor Test.world
./build/release/player Test.world
```

## Controls

| Action | Control |
|---|---|
| Orbit, pan, zoom | Alt + left drag, middle drag, wheel |
| Fly | Hold right mouse and use WASD with Q/E for down/up. Shift speeds up |
| Select or focus | Click a mesh or hierarchy row. Double-click or press F to focus |
| Move, rotate, scale | W, E, R. Use Local for object axes and Snap for increments |
| Set precise values | Drag inspector numbers or Ctrl+click to type |
| Parent an entity | Choose Parent in Inspector. The local pose stays the same |
| Create a cube, duplicate a branch, delete a branch | Ctrl+1, Ctrl+D, Delete |
| Undo, redo | Ctrl+Z, Ctrl+Y or Ctrl+Shift+Z |
| New, open, save, save as | Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S |
| Link an asset | Drop an OBJ or press Ctrl+I. A dropped project opens it |
| Move in Play | Attach Move to an entity, then use WASD and Q/E on world axes |
| Stop | Esc or F5 in the editor. Esc exits the player and Space pauses it |

The panels dock and resize. **View → Reset layout** restores their initial arrangement.

## Preview a change

Select a cube and choose **Add component → Spin**. Set the rotation speed in the Inspector. Press **F5** to run a copy of the world, **F6** to pause and **Step** to advance one update. Press **F5** again to discard the preview and return to editing.

## Cameras and antialiasing

The player uses the first enabled camera in ID order. Without a camera, it uses the initial view of the origin. Create a **Camera** to capture the current editor viewpoint. The editor's free camera does not change a saved camera.

The editor and player default to **4× MSAA**. Choose **View → MSAA** in the editor or pass `--msaa 2`, `--msaa 4` or `--msaa 8` before the project path in either host. For example, run `./build/release/player --msaa 8 Test.world`. This setting lasts for the session and is capped by the device's support for colour, depth and picking buffers.

## Linked assets

Drop an OBJ file into the editor or press **Ctrl+I**. Orion reads positions and convex polygon faces and generates flat normals. It ignores UVs, external materials and supplied normals. Asset paths are relative to the world file, so keep the same directory structure when moving a project.

For procedural surfaces, see [material detail](Extensions.md#material-detail).

## Light cones

Select a light and enter its half angle in degrees. The cone points along local negative Z.
Enter a value from 1 inclusive to 90 exclusive. Use 180 for all directions.
An invalid entry leaves the last valid value intact. Saving a default light omits the angle.

## Required capabilities

A version 1 project can list exact installed keys at the root.

```yaml
version: 1
requires: [schema:orion.world/1, module:example/1]
entities: []
```

The base registry supplies the world schema. A trusted extension calls `registry.provide("module:example/1")` after registration.
A project cannot supply an executable path. Use a compatible host to open a project with missing capabilities.

The editor keeps its current draft on failure. It cannot save over an existing project with a conflicting list.
A legacy file without this list still opens with its usual registry.

## Local saves and conflicts

Use a controlled local Linux directory. Open a regular file directly. A symbolic link in the last path component is invalid.
A new project or **Save As** to another name requires a free path.
The editor accepts a replacement only while the last loaded or saved file still occupies that path with the same bytes.

On a conflict, keep the draft open. Use **Save As** to a fresh name and compare both versions before you reconcile them.
On a durability warning, inspect the named file before you retry. The replacement can already be visible.
Undo changes the draft. It does not change the parent used by the next save.

## Project migration

Use a new path. Keep the original project and its assets. The editor checks the result before it creates the file.
The first command allocates a namespace. The second repeats the migration with the retained assignment.
Give all contributors the same migrated baseline before they make independent edits.

```sh
./build/dev/editor --migrate source.world baseline.world
./build/dev/editor --migrate source.world retry.world baseline.world
./build/dev/player --smoke baseline.world
```

A retry needs the original source bytes. The map contains only objects present in the source.
Version 1 cannot reveal earlier deletions. Version 2 retains the next allocation and retired identities.
New projects still use version 1 until explicit migration. Ordinary saves preserve the loaded version.

An unknown optional field protects the file from save and conversion. Review that field before migration.
A missing required capability or incompatible component schema stops loading.
A successful conversion leaves the source untouched. Open the new file explicitly after review.

For a legacy consumer, request a separate lossy export. Keep the loss report with the copy.
The export omits identity history, component versions, logical connections and representation records.

```sh
./build/dev/editor --export-v1 baseline.world compatibility.world
```
