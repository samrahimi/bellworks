# Add a custom track to Bellworks

A part has two jobs. Its OBJ mesh is the track you see. Its JSON path guides the centre of the marble. A PNG or JPEG can supply colour. Bellworks loads these files at runtime, so you can add a new shape without compiling the app.

## Try the bridge

1. In Finder, open `~/Library/Application Support/Bellworks/Parts/` with **Go → Go to Folder**. Create the folder if needed.
2. Copy the entire [TideBridge](Parts/TideBridge) folder into it. You can also find the sample in `Bellworks.app/Contents/Resources/Parts/` using **Show Package Contents**. Leave the app’s copy intact.
3. Rename your copy to `Harbour`. In its `part.json`, change `id` to `custom.harbour` and `name` to `Harbour bridge`. The folder name alone does not change the ID. For a visible difference, repaint [enamel.png](Parts/TideBridge/enamel.png) or remove the `texture` field for an untextured model.
4. Reload parts in the workshop or reopen Bellworks. Connect a **Start gate**, your **Harbour bridge** and a **Bell**. Press **Space**. The bridge carries the marble four units forward and half a unit down.

A saved project stores the part ID. Share the whole part folder along with the `.bellworks` file. Install the folder before opening the project on another Mac. Keep an ID stable across cosmetic changes. Give a part a new ID if its size, path or exit changes so existing runs keep their connections.

## Make a new shape

Create one folder per type. Put all files directly inside it. The [sample manifest](Parts/TideBridge/part.json) looks like this.

```json
{
  "version": 1,
  "id": "custom.tide-bridge",
  "name": "Tide bridge",
  "mesh": "bridge.obj",
  "texture": "enamel.png",
  "turn": 0,
  "path": [[0, 0, 0], [4, -0.5, 0]]
}
```

| Field | Meaning |
| --- | --- |
| `version` | Use the number `1`. |
| `id` | `custom.` followed by 1–48 lowercase ASCII letters, digits, hyphens or underscores. The ID must be unique. |
| `name` | Library label, up to 24 UTF-16 units on one line. |
| `mesh` | OBJ filename. Apply rotation and scale to the vertices before export. |
| `texture` | Optional colour map filename. Omit this field entirely for an untextured model. |
| `turn` | Outgoing heading in clockwise quarter turns when looking down with +X to the right and +Z at the bottom. |
| `path` | Consecutive `[x, y, z]` positions of the marble centre, in the same local coordinates as the mesh. |

### Align the connectors

Place the entrance at `[0, 0, 0]` with the marble moving toward **+X**. **+Y** points up and **+Z** points to the marble’s right. Bellworks rotates the mesh, path and outgoing direction together when you rotate a piece.

The last point is the next piece’s entrance. Snap **all three coordinates** of this point to multiples of 0.5. Set `turn` to match the direction the marble is moving at the exit.

| `turn` | Exit | Example |
| --- | --- | --- |
| 0 | +X | Straight, ramp or S-bend |
| 1 | +Z | Right turn |
| 2 | −X | U-turn |
| 3 | −Z | Left turn |

A flat two-unit straight uses `[[0, 0, 0], [2, 0, 0]]` and `turn: 0`. For a right-hand bend of radius 2, sample `[2 sin(a), 0, 2 (1 − cos(a))]` from 0 to π/2 in 32 steps. Write the actual numbers to JSON and set the final point exactly to `[2, 0, 2]` with `turn: 1`.

Bellworks connects path points with straight segments. It subdivides long spans to at most 0.125 units and preserves corners. Supply more samples where the shape curves. The first and last segments must have a horizontal component and point within about 26° of the connector headings when viewed from above. The exit must differ from the entrance.

### Model the running surface

The marble has a **0.325-unit radius**. On a flat chute with a centre path at Y = 0, put the deck at Y = −0.325. Leave at least 0.65 units between the side walls. On a slope, offset the deck perpendicular to the path. For example, [bridge.obj](Parts/TideBridge/bridge.obj) uses a deck at `y = −0.32753 − x / 8`, which keeps the marble in contact along the sample’s incline. Bellworks adds two support posts near the entrance and exit. Model the raised track itself and leave the space beneath it clear for those posts.

Export a Wavefront OBJ with counterclockwise faces viewed from outside. Use triangles or convex polygons. [StageKit’s mesh loader](../../StageKit/modules/mesh/README.md) accepts OBJ normals and UVs and generates flat normals where missing. Use one opaque colour map for the entire model. The UV origin is bottom left and coordinates repeat. The bridge puts the deck artwork in the upper half of its map and uses the lower swatches for the trusses. Bellworks ignores external MTL files.

Custom parts are passive guides. Gravity and rolling resistance act along the path. OBJ triangles do not supply collisions or trigger mechanisms. A wall crossing the path will visibly intersect the marble, so check the clearance from several angles in slow motion. For powered or moving parts, see the built-in types in [Parts.h](workshop/Parts.h) and their behaviour in [Play.h](workshop/Play.h).

## If a part is missing

- Check the folder level. Bellworks scans immediate, non-hidden subfolders. Use plain filenames in the manifest. Nested paths, absolute paths and symbolic links to assets are rejected.
- Check the ID. Bundled parts load first, then user folders in name order. The first valid definition wins. Up to 32 custom types can load, including the sample.
- Check the input limits. Keep the manifest within 256 KiB, the OBJ within 4 MiB and 100,000 triangles, and the PNG or JPEG within 8 MiB and 2048 × 2048 pixels.
- Use 2–1024 path points at least 0.001 units apart, with total length at most 96. Keep every coordinate of both path and mesh within [−32, 32].
- If the model loads but does not fit, check the exported vertex bounds, including decorative beams, then resize the table or move the entrance higher. If the marble stalls on a climb, try a **Booster** before the entrance.
