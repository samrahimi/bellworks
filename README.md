# Bellworks

An interactive tabletop marble run built with StageKit and Metal. Start the run whenever you like. You can move the camera before release, during the run and while paused.

![The marble waits at the release gate above the loop, counterweight lift and dominoes.](Bellworks.jpg)

## Play

Open **Bellworks.app** in this folder. To build it from source on a Metal-capable Mac with Xcode Command Line Tools, run the following from the repository root.

```sh
./examples/marble-run/build
open ./examples/marble-run/Bellworks.app
```

Click **Drop marble** or press **Space**. For a closer look, try **Follow** before dropping the marble. The camera follows the action all the way to the bell. You can still orbit and zoom.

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
