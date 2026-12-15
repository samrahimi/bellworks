# The Classic machine

[Back to Bellworks](../README.md) · [27-second recording](media/bellworks.mp4) · [English sound captions](media/bellworks.vtt)

[![The red marble in the original Bellworks machine](media/bellworks.jpg)](media/bellworks.mp4)

Open [Bellworks](../README.md#play) and click **Classic**. Press **F** to follow the action, then **Space** to drop the marble. Press **V** twice for quarter speed. Pause with **Space** during the jump and drag to look down the landing ramp. Press **B** to return to the editable workshop.

## Follow the chain reaction

The times below refer to the [recording](media/bellworks.mp4), which also plays [with captions on the StageKit site](https://samrahimi.github.io/godivas-hymn-metal/#bellworks).

| Time | What to watch for |
| --- | --- |
| 0:02 | The marble accelerates into the vertical loop. |
| 0:05 | The marble leaves the rails, crosses the gap and lands in the lift. The catch releases the counterweight. |
| 0:11 | A seesaw tips to send the marble down the next ramp. |
| 0:15 | The marble winds down the spiral. |
| 0:22 | The first domino starts a chain of fifteen. |
| 0:23 | The last domino trips the mallet. Listen for the slow pulse of the brass chime. |

## Trace it in the code

[Run.h](../Run.h) defines the curves and advances the machine at 120 Hz. [Machine.h](../Machine.h) sweeps the rails along those same curves. [Chime.h](../Chime.h) builds the shell and mallet. [Foley.h](../Foley.h) generates the rolling sound and the chime, including two tones only 1.6 Hz apart.

To try a closer follow camera, change the distance in `Orbit::toggle()` in [Controls.h](../Controls.h), rebuild with `./build` and press **F**. Run `./test` to check the chain at all four playback speeds.
