# Bellworks

An interactive tabletop marble run built with StageKit and Metal. Start the run whenever you like. You can move the camera before release, during the run and while paused.

[Watch the 27-second run](https://samrahimi.github.io/godivas-hymn-metal/#bellworks) · [StageKit examples](../README.md)

[![The marble waits at the release gate above the loop, counterweight lift and dominoes.](Bellworks.jpg)](https://samrahimi.github.io/godivas-hymn-metal/#bellworks)

## Play

On a Metal-capable Mac with Xcode Command Line Tools, run these commands from the repository root. The build script enables StageKit’s [mesh module](../../StageKit/modules/mesh/README.md) and creates **Bellworks.app** in this folder. It needs no Jolt or FFmpeg installation.

```sh
./examples/marble-run/build
open ./examples/marble-run/Bellworks.app
```

Click **Drop marble** or press **Space**. For a closer look, try **Follow** before dropping the marble. The camera follows the action all the way to the bell. You can still orbit and zoom.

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
| Escape | Show controls and restore the opening view |
| Command-W | Close the window |

## How the machine works

[Run.h](Run.h) advances the machine at 120 steps per simulated second. On the rails, the marble follows a constrained path with speed derived from height, rolling inertia and resistance. It flies freely between the ramp and the lift. The lift and seesaw use triggered motion, and each falling domino starts its neighbour on contact. This makes the chain repeatable at every speed.

[Machine.h](Machine.h) sweeps the running rails along those same curves. [Chime.h](Chime.h) builds the bell and mallet. [Foley.h](Foley.h) synthesizes the sound effects. The app needs no network connection or media files.

Run `./examples/marble-run/test` from the repository root to check the controls, camera tracking and full chain at every speed. The checks run without a display or audio device.
