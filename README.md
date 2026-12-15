# Bellworks

Build tabletop marble runs, drop a marble and orbit the machine in real time. Bellworks uses StageKit and Metal on macOS.

[Make a custom part](CUSTOM_PARTS.md) · [Watch the 27-second Classic run](https://samrahimi.github.io/godivas-hymn-metal/#bellworks) · [StageKit examples](../README.md)

![Workshop showing the Action library, a selected pinwheel and a connected run with an imported bridge](Workshop.jpg)

## Play

On a Metal-capable Mac with Xcode Command Line Tools, run these commands from the repository root. The build script enables StageKit’s [mesh module](../../StageKit/modules/mesh/README.md) and creates **Bellworks.app** in this folder. It needs no Jolt or FFmpeg installation.

```sh
./examples/marble-run/build
open ./examples/marble-run/Bellworks.app
```

The workshop opens with an editable example the first time. Click **Test run** to release the marble. Press **F** to follow it, **Space** to pause or resume, and **B** to go back to building. Select **Classic** for the original hand-built machine.

## Build a run

1. Click **New**. On the default 24 × 16 table, click **Start gate** and **Steep drop** under **Rails**.
2. In **Action**, click **Booster**, **Loop** and **Domino finish** in order. The green arrow marks the open end. Click **Test run**.
3. Back in the workshop, select the booster, click **Swap** and choose **Straight**. Test it again. Without the extra speed, the marble loses contact near the top of the loop. Press **B**, then **Z** to undo the swap.

The library has 21 built-in types plus the [Tide bridge](Parts/TideBridge) OBJ example. Three straight lengths, two turn radii, slopes, U-turns, spirals, a lift and other mechanisms can share a single run.

- **Connect** by clicking a tile. Bellworks follows the selected piece to an open end. If none is available, click the scene to place the new piece. The start gate is unique.
- **Position** by dragging a tile from the library or moving a piece on the board. The inlet snaps to a nearby open outlet, matching height and direction. Hold **X** to bypass connector snapping. Free positions use a half-unit grid.
- **Edit** a selected piece with the bottom toolbar. Copy puts a duplicate on the pointer. Swap replaces the piece and reconnects the rest of the run if it fits. Height moves all connected pieces together. To rotate a connected piece independently or make a gap, drag it clear first.
- **Resize** width and depth separately from 8 to 64 units. Shrinking stops at the outermost parts. A project can contain up to 160 pieces.
- **Save** writes a separate `.bellworks` JSON project. Use **Open** to load it. After each edit the current draft is saved to `~/Library/Application Support/Bellworks/workspace.bellworks`. Save a named copy before starting another project if you want to keep both.
- **Extend** under **OBJ**. Open **Parts folder**, add a subfolder with an OBJ, a guide path in `part.json` and an optional texture, then click **Reload**. See the [custom part guide](CUSTOM_PARTS.md) for measurements and examples. Share external part folders alongside your project.

| Workshop shortcut | Action |
| --- | --- |
| Space or Return | Test the layout |
| Click a piece, then Q or E | Rotate a quarter turn |
| [ or ] | Lower or raise by 0.5 |
| Delete | Remove selection |
| Escape | Cancel placement or clear selection |
| Z or Y | Undo or redo |
| T | Toggle top view |
| C or Home | Frame the table |

Drag empty space to orbit, right-drag to pan and scroll to zoom. These camera controls also work during a run or while paused.

## Playback and Classic

![The original Bellworks machine](Bellworks.jpg)

In Classic, click **Drop marble** or press **Space** to start. For a closer look, try **Follow** before dropping the marble. The camera follows the action all the way to the bell. You can still orbit and zoom.

To inspect the jump, press **V** twice from normal speed to slow the run to ¼×. Press **Space** in midair, drag to look down the landing ramp, then press **Space** again to resume.

| Control | Action |
| --- | --- |
| Space or Return | Drop, pause, resume or play again |
| R | Return the marble to the gate and reset the mechanisms |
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

[Parts.h](workshop/Parts.h) defines local tracks and connectors. [Play.h](workshop/Play.h) advances the marble along the connected path at 120 Hz using gravity, rolling resistance and a loss-of-contact check in the loop. An open end launches the marble into free flight. A lower track can catch a descending marble within the first unit of its guide. Off-track impacts stop at the table or floor so you can inspect the miss. Placement checks track clearance and bounds. Decorative supports and mesh surfaces do not act as physical colliders.

In Classic, [Run.h](Run.h) advances the machine at 120 steps per simulated second. On the rails, the marble follows a constrained path with speed derived from height, rolling inertia and resistance. It flies freely between the ramp and the lift. The lift and seesaw use triggered motion, and each falling domino starts its neighbour on contact. This makes the chain repeatable at every speed.

[Machine.h](Machine.h) sweeps the running rails along those same curves. [Chime.h](Chime.h) builds the bell and mallet. [Foley.h](Foley.h) synthesizes the sound effects. The rolling layer excites damped rail resonances as the marble travels. It follows speed and fades out during jumps, lifts and pauses. The app needs no network connection or media files.

Run `./examples/marble-run/test` from the repository root to check the editor, camera tracking, rolling sound, file round trips, imported parts, workshop runs and the original chain at every speed. The checks run without a display or audio device.
