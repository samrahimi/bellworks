# Bellworks

Build a tabletop marble run on your Mac. Snap rails together, send a marble flying across a gap, then follow it through a loop and into a row of dominoes. Pause mid-jump, orbit the machine in 3D or scrub back through the run.

[Build and play](#play) · [Make a custom part](CUSTOM_PARTS.md) · [Classic walkthrough](docs/CLASSIC.md) · [Developer guide](AGENTS.md)

![Workshop showing a selected group, the parts library and a connected run with an imported bridge](Workshop.jpg)

## Play

Use a Metal-capable Mac with a current version of macOS. If you need Apple's Command Line Tools, run `xcode-select --install` in Terminal and finish the installer first. You need internet access for the first build. A GitHub account, Homebrew and the full Xcode app are optional.

```sh
git clone https://github.com/samrahimi/bellworks.git
cd bellworks
./build
open ./Bellworks.app
```

The workshop opens with an editable example the first time. Click **Test run** to release the marble. Press **F** to follow it, **Space** to pause or resume, and **B** to go back to building. Select **Classic** for the original hand-built machine.

You can move **Bellworks.app** to Applications and play offline. It includes the example run, custom part guide, bridge mesh and texture. If you used the earlier StageKit example, this build reopens the same draft and custom parts. **Save** a named copy before choosing **New** or loading an example.

### How the build works

`./build` and `./test` download only the [StageKit library](https://github.com/samrahimi/godivas-hymn-metal/tree/main/StageKit) from GitHub. They use a tested commit pinned in [scripts/stagekit](scripts/stagekit) and cache it under `.build/stagekit/`. The build enables the [mesh module](https://github.com/samrahimi/godivas-hymn-metal/tree/main/StageKit/modules/mesh), embeds the shaders and signs the app locally. You can build without installing Jolt or FFmpeg.

To update an existing checkout, quit Bellworks, run `git pull --ff-only`, then run `./build` again. If the StageKit revision changes, the build fetches it automatically. Use `./build --fresh` to download the pinned revision again and recompile it, for example after a toolchain change. This leaves your saved runs and custom parts alone.

## Build a run

1. Click **New**. On the default 24 × 16 table, click **Start gate** and **Steep drop** under **Rails**.
2. In **Action**, click **Booster**, **Loop** and **Domino finish** in order. The green arrow marks the open end. Click **Test run**.
3. Back in the workshop, select the booster, click **Swap** and choose **Straight**. Test it again. Without the extra speed, the marble loses contact near the top of the loop. Press **B**, then **Z** to undo the swap.

The library has 22 built-in types plus the [Tide bridge](Parts/TideBridge) OBJ example. Click a tile to extend the selected track at its open end. Drag a tile or a placed part to position it yourself. The inlet snaps to a nearby outlet, matching height and direction. Hold **X** to place freely on the half-unit grid. Each table can hold one start gate and up to 160 pieces in total.

### Tune a part

Select a piece and use **−** or **+** in the bottom toolbar, or click a dimension to type a value. Changing the shape or using **Swap** reconnects the pieces that follow. If they would overlap or leave the table, the original layout stays intact.

| Setting | What changes |
| --- | --- |
| Height | Raise or lower the connected run. Drag a piece clear first to change its height independently. |
| Length | Set the horizontal span of a straight, ramp or gate, the length of a booster or pinwheel track, or the approach to a finish. |
| Rise | Set the outlet height relative to the inlet. Negative values descend. For a gentler grade, increase the length or bend radius. |
| Radius | Widen or tighten a turn, spiral or vertical loop. A larger loop needs more speed. |
| Travel | Move the top of a lift 0.5 to 20 units above its inlet. Taller lifts take longer. |
| Strength | Set a booster's minimum speed from 3 to 18 units per second. Faster marbles keep their speed. |

### Select and reuse parts

**Shift-click** or **Command-click** a piece to add it to or remove it from the selection. Drag a selected piece to move the whole selection. Once you select two or more pieces, click **Group** or press **G** to keep them together. You can move, rotate or change the height of the group. Click **Ungroup** or press **G** again to separate the pieces.

A group keeps its shape, including any gaps between pieces. Height shifts only the selection. Grouping existing groups merges them. After ungrouping, click one piece to edit its dimensions.

**Duplicate** puts a copy on the pointer. Click to place it. Press **V** for another copy, even after starting or opening a different project. Reloading the parts library clears the copy.

### Check connections and preview jumps

Choose **Examples → Six-unit jump**. It opens with **Check track** already on. The dotted arc shows the marble's path from takeoff to landing. Mint marks a successful catch. Red marks a miss. Change the **Launch ramp** rise or booster strength, then press **K** again to see where the marble lands.

![The dotted flight path in the Six-unit jump example](Jump.jpg)

The check follows one marble from the gate for up to four simulated minutes. Use the arrows to inspect gaps, misaligned inlets, disconnected sections, stalls and failed loops. For a short test, select a piece and click **Start here** or press **P**. The marble enters at 3 units per second, so test from the gate to check the actual approach speed.

### Customize the table and save

- Under **Base**, adjust width and depth separately from 8 to 64 units. Shrinking stops at the outermost parts. **Add decal** fits a PNG or JPEG inside the trim, preserving its proportions. Projects include a copy scaled to at most 1,536 pixels on the longest side.
- **Save** writes a separate `.bellworks` JSON project. **Open** accepts versions 1 and 2. New saves use version 2. Bellworks autosaves each edit to `~/Library/Application Support/Bellworks/workspace.bellworks`. Save a named copy before starting another project to keep both.
- **Custom → Import OBJ** opens a wizard to position the sockets and enter points along the marble's path. To generate a mesh and path together, write a `part.bell` script in a subfolder of **Parts folder**, then click **Reload**. See the [custom part guide](CUSTOM_PARTS.md) for a working script, socket measurements and textures. Share custom part folders alongside the project.

| Workshop shortcut | Action |
| --- | --- |
| Space or Return | Test the layout |
| K | Check the track or close the results |
| P | Test from the selected inlet |
| G | Group the selection or ungroup |
| V | Place another copy |
| Click a piece, then Q or E | Rotate a quarter turn |
| [ or ] | Lower or raise by 0.5 |
| Delete | Remove selection |
| Escape | Cancel placement or clear selection |
| Z or Y | Undo or redo |
| T | Toggle top view |
| C or Home | Frame the table |

Drag empty space to orbit, right-drag to pan and scroll to zoom. These camera controls also work during a run or while paused.

## Playback and Classic

For timed releases, click the sliders beside **Test run**. Choose 1–8 marbles and an interval from 1 to 15 seconds in half-second steps. Bellworks raises the minimum to allow every lift and domino finish on the table to reset. Marbles move independently and can pass through one another.

During a workshop test, the graph shows the tracked marble's speed and elapsed time. Replay also shows the recorded duration. Click or drag on the graph to pause and inspect a moment. Press **Space** to continue. **Replay** or **P** plays from the earliest recorded moment. The current test keeps up to 30 minutes of history.

![The original Bellworks machine](Bellworks.jpg)

In Classic, click **Drop marble** or press **Space** to start. For a closer look, try **Follow** before dropping the marble. The camera follows the action all the way to the bell. You can still orbit and zoom.

To inspect the jump, press **V** twice from normal speed to slow the run to ¼×. Press **Space** in midair, drag to look down the landing ramp, then press **Space** again to resume.

| Control | Action |
| --- | --- |
| Space or Return | Drop, pause, resume or play again |
| R | Reset mechanisms and return to the gate or chosen checkpoint |
| Drag, arrow keys or WASD | Orbit |
| Right-drag | Pan and leave Follow mode |
| Scroll or + / − | Zoom |
| F | Toggle Follow |
| C or Home | Restore the opening view |
| V or the speed button | Cycle through 1×, ½×, ¼× and 2× |
| M | Toggle sound |
| H | Hide or show controls |
| B or Escape | Return to the workshop |
| Command-W | Close the window |

## How the machine works

[Parts.h](workshop/Parts.h) defines local tracks and connectors. [Play.h](workshop/Play.h) advances the marble along the connected path at 120 Hz using gravity, rolling resistance and a loss-of-contact check in the loop. An open end launches the marble into free flight. A track facing the direction of travel can catch a descending marble within the first unit of its guide. Off-track impacts stop at the table or floor so you can inspect the miss. Placement checks track clearance and bounds. Decorative supports and mesh surfaces do not act as physical colliders.

In Classic, [Run.h](Run.h) advances the machine at 120 steps per simulated second. On the rails, the marble follows a constrained path with speed derived from height, rolling inertia and resistance. It flies freely between the ramp and the lift. The lift and seesaw use triggered motion, and each falling domino starts its neighbour on contact. This makes the chain repeatable at every speed.

[Machine.h](Machine.h) sweeps the running rails along those same curves. [Chime.h](Chime.h) builds the bell and mallet. [Foley.h](Foley.h) synthesizes the sound effects. The rolling layer excites damped rail resonances as the marble travels. It follows speed and fades out during jumps, lifts and pauses. The app needs no network connection or media files.

## Test and develop

Run `./test` from the repository root to check editing, playback, jumps, rolling sound, project round trips, decals, scripts, mesh imports and the original chain at every speed. The checks run without a display or audio device. You can run them before building the app. For a clean dependency download, use `./test --fresh`.

On a Mac with Metal available, run `./.build/decal_check --render` after `./test` to check texture orientation and transparency on the GPU. See [AGENTS.md](AGENTS.md) for the source map, project format, simulation details and manual checks.
