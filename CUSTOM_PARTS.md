# Add a custom track to Bellworks

Choose **Custom → Import OBJ** to set up a mesh with a visual guide. To build a part in a text editor, open **Custom → Parts folder**. Give each part its own folder with either a `part.bell` script or an OBJ and `part.json`. Click **Reload** after editing files.

A saved project stores the part ID. Share the whole part folder along with the `.bellworks` file. Install the folder before opening the project on another Mac. Keep an ID stable across cosmetic changes. Give a part a new ID if its size, path or exit changes so existing runs keep their connections.

## Import an OBJ with the wizard

1. Export a Wavefront OBJ with Y up and the inlet facing +X. Apply rotation and scale before export. Choose **Custom → Import OBJ** and select the file. Try the sample [bridge.obj](TideBridge/bridge.obj).
2. Give the part a short name. The two views show a wireframe, the proposed inlet in green and the outlet in orange. The shaded band shows the marble’s width. The initial straight guide estimates deck height near the ends of the mesh. Check both ends, especially on curved rails or models with decorative arches.
3. Enter one `X Y Z` point per line in the original OBJ coordinates. The first point is the inlet. The last is the outlet. These positions mark the **centre** of the marble. On a flat deck at Y = 2 the centre is at Y = 2.325. Intermediate points shape the collision guide. Add enough points to follow bends and slopes smoothly.
4. Choose the direction the marble will face at the outlet. The wizard snaps that socket to the nearest half unit relative to the inlet on all three axes. Check the snapped position against the wireframe. The first segment must point along +X and the last must match the exit direction.
5. Click **Add to library**. Invalid guides stay in the editor for correction. Each successful import creates a new folder with a copy of the original mesh and a generated manifest. Test the part between a **Start gate** and a **Bell**.

The wizard imports geometry. To include a colour map, copy a PNG or JPEG into the new folder, add the `texture` field to its `part.json` and click **Reload**. During a run the centreline controls contact and travel. Mesh triangles are for display. Check for intersections in slow motion.

## Script a chute

Create a folder called `Sunset` inside **Parts folder**. Save this as a plain UTF-8 text file called `part.bell` inside it. In TextEdit, use **Format → Make Plain Text** and check that the filename has no extra `.txt` extension.

```text
part custom.sunset Sunset chute
color #de563b
trim #ffce73
line 2 -0.5        // descend half a unit
right 2
color #116372
left 2 -0.5
line 2

// A little arch across the last straight
color #ffce73
box 7 0 4 0.14 0.14 1.32
beam 7 -1.36 3.56 7 0 3.42 0.12
beam 7 -1.36 4.44 7 0 4.58 0.12
```

Click **Reload**. On a new table connect **Start gate**, **Sunset chute** and **Bell**, then press **Space**. The exit is 8 units forward, 1 down and 4 to the right, facing the original direction. Try changing the colours and reloading to see the result on the same table.

Use one command per line. Commands are lowercase. Blank lines and text after `//` are ignored. Separate arguments with spaces. Brackets in the table mean the argument is optional.

| Command | Effect |
| --- | --- |
| `part custom.id Display name` | Required first line. Choose a unique ID starting with `custom.` followed by 1–48 lowercase letters, digits, hyphens or underscores. Names may contain spaces and fit in 24 UTF-16 units. |
| `line length [rise]` | Continue straight for the given horizontal distance, at least 0.5. |
| `left radius [rise]` or `right radius [rise]` | Turn 90° around a radius of at least 1. Later segments follow the new heading. |
| `color #rrggbb` | Set the colour for subsequent chute bodies, boxes and beams. The default is teal. |
| `trim #rrggbb` | Set the top edges of subsequent chutes. The default is gold. |
| `box x y z width height depth` | Add a box centred at a point, with full sizes along the three local axes. |
| `beam x1 y1 z1 x2 y2 z2 width` | Join two points with a square beam. |

Lengths and radii go up to 32. Use multiples of 0.5 for length, radius and rise. Rise defaults to zero. Positive values climb, negative values descend. A slope eases in and out. For a segment with horizontal travel `s` (a quarter circle travels `π × radius / 2`), the absolute rise can be at most the smaller of `s / 2` and `s² / 4`. Lengthen the segment if the slope is too steep.

The guide starts at the origin facing +X. +Y is up and +Z is right. Each travel command extends both the marble path and the visible chute. Boxes and beams use coordinates relative to the original inlet, even after a turn. They add decoration and leave the path unchanged. Keep them clear of the marble. Minimum decoration size and beam length are 0.01.

Scripts are limited to 64 KiB, 256 commands, 1,024 generated path points and 96 units of travel. The language only builds geometry. It cannot run system commands or open other files.

## Install the textured bridge by hand

1. In Finder, open `~/Library/Application Support/Bellworks/Parts/` with **Go → Go to Folder**. Create the folder if needed.
2. Copy the entire [TideBridge](https://github.com/samrahimi/bellworks/tree/main/Parts/TideBridge) folder into it. You can also find the sample in `Bellworks.app/Contents/Resources/Parts/` using **Show Package Contents**. Leave the app’s copy intact.
3. Rename your copy to `Harbour`. In its `part.json`, change `id` to `custom.harbour` and `name` to `Harbour bridge`. The folder name alone does not change the ID. For a visible difference, repaint [enamel.png](TideBridge/enamel.png) or remove the `texture` field for an untextured model.
4. Reload parts in the workshop or reopen Bellworks. Connect a **Start gate**, your **Harbour bridge** and a **Bell**. Press **Space**. The bridge carries the marble four units forward and half a unit down.

## Make a new OBJ part

Create one folder per type. Put all files directly inside it. The [sample manifest](TideBridge/part.json) looks like this.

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
| `origin` | Optional inlet `[x, y, z]` in OBJ coordinates, each from −1024 to 1024. The loader subtracts it from each mesh vertex. Defaults to zero. |
| `texture` | Optional colour map filename. Omit this field entirely for an untextured model. |
| `turn` | Outgoing heading in clockwise quarter turns when looking down with +X to the right and +Z at the bottom. |
| `path` | Consecutive `[x, y, z]` positions of the marble centre relative to the inlet. The wizard converts the original coordinates for you. |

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

The marble has a **0.325-unit radius**. On a flat chute with a centre path at Y = 0, put the deck at Y = −0.325. Leave at least 0.65 units between the side walls. On a slope, offset the deck perpendicular to the path. For example, [bridge.obj](TideBridge/bridge.obj) uses a deck at `y = −0.32753 − x / 8`, which keeps the marble in contact along the sample’s incline. Bellworks adds two support posts near the entrance and exit. Model the raised track itself and leave the space beneath it clear for those posts.

Export a Wavefront OBJ with counterclockwise faces viewed from outside. Use triangles or convex polygons. [StageKit’s mesh loader](https://github.com/samrahimi/godivas-hymn-metal/tree/main/StageKit/modules/mesh) accepts OBJ normals and UVs and generates flat normals where missing. Use one opaque colour map for the entire model. The UV origin is bottom left and coordinates repeat. The bridge puts the deck artwork in the upper half of its map and uses the lower swatches for the trusses. Bellworks ignores external MTL files.

Custom parts are passive guides. Gravity and rolling resistance act along the path. OBJ triangles do not supply collisions or trigger mechanisms. A wall crossing the path will visibly intersect the marble, so check the clearance from several angles in slow motion. For powered or moving parts, see the built-in types in [Parts.h](https://github.com/samrahimi/bellworks/blob/main/workshop/Parts.h) and their behaviour in [Play.h](https://github.com/samrahimi/bellworks/blob/main/workshop/Play.h).

## If a part is missing

- Check the folder level. Bellworks scans immediate, non-hidden subfolders. Use plain filenames in the manifest. Nested paths, absolute paths and symbolic links to assets are rejected.
- Check the ID. Bundled parts load first, then user folders in name order. The first valid definition wins. Up to 32 custom types can load, including the sample.
- Check the input limits. Keep the manifest within 256 KiB, the OBJ within 4 MiB and 100,000 triangles, and the PNG or JPEG within 8 MiB and 2048 × 2048 pixels.
- Use 2–1024 path points at least 0.001 units apart, with total length at most 96. Keep every coordinate of both path and mesh within [−32, 32] relative to the inlet.
- If the model loads but does not fit, check the exported vertex bounds, including decorative beams, then resize the table or move the entrance higher. If the marble stalls on a climb, try a **Booster** before the entrance.
