# Working on Bellworks

[samrahimi/bellworks](https://github.com/samrahimi/bellworks) is the home for all new Bellworks work. The original StageKit example is a snapshot. This is a native macOS app built with C++17, Objective-C++ and Metal. [README.md](README.md) covers building and playing. [CUSTOM_PARTS.md](CUSTOM_PARTS.md) documents OBJ imports, textures, sockets and the `part.bell` language.

## Build and verify

On a Metal-capable Mac with Xcode Command Line Tools, run `./build`, then `open ./Bellworks.app`. Both `./build` and `./test` fetch StageKit from [samrahimi/godivas-hymn-metal](https://github.com/samrahimi/godivas-hymn-metal) as needed. No sibling checkout is required. The headless suite runs `check.cpp` and `workshop/*_check.cpp`.

The full upstream commit is pinned in [scripts/stagekit](scripts/stagekit). To upgrade StageKit, change `revision` to a reviewed commit containing the library and run `./build --fresh` and `./test`. The cache in `.build/` and the generated app are disposable. The compiler uses `<StageKit/...>` includes and the mesh module. Jolt is unused. `./.build/decal_check --render` adds a Metal check after the normal tests.

**Protect the user's draft.** All normal builds share `~/Library/Application Support/Bellworks/`. Edits, New and loading an example can replace `workspace.bellworks` immediately. Use an isolated profile or test account for GUI checks that change the table. Preserve user-installed parts under `Parts/`.

For a smoke test, open **Examples → Six-unit jump**, inspect the predicted arc, run three timed releases and scrub the speed graph. Try **F** to follow, **Space** to pause and **B** to return. Shift-click and Command-click to select multiple pieces, press **G** to group, drag, adjust height, then ungroup. Check undo with **Z**.

## Code map and behavior

- `App.mm` handles startup, native dialogs, resources, part reload and autosave. Most controls are drawn in `workshop/WorkshopUI.h`. Hit targets and input live in `workshop/Editor.h`. Keep the two aligned.
- In `workshop/Parts.h`, `Piece::part()` resolves per-piece adjustments. Connections depend on socket position and heading. The guide follows the marble centre from the local origin facing +X, with +Y up. Mesh triangles are visual. `Play.h` and `Diagnostics.h` use the same 120 Hz simulation for runs and jump predictions.
- `Layout.h` validates edits and stores undo history. Checkpoint once per accepted edit and call `Editor::changed()` to reset playback and autosave. A single height edit moves the connected run. Multi-selections and flat groups in `Groups.h` move, rotate and change height as rigid units. Ungroup before tuning individual shapes.
- `Project.mm` reads versions 1 and 2 and writes version 2. Projects embed decals and reference custom parts by stable ID. Reload remaps both current and historical plans. See `Import.mm`, `Wizard.mm`, `Script.h` and `Parts/TideBridge/`.
- `Playback.h` releases 1–8 independent marbles from one gate. They can pass through each other. **Start here** tests a selected inlet. In GUI testing, the speed overlay showed zero while another marble was rolling. Tracking stays with the finisher through the 2.2 seconds after the bell in `Play::ending()`.
- Classic uses the fixed machine in `Run.h` and `Machine.h`. Both modes share camera controls in `Controls.h` and synthesized audio in `Foley.h`.
