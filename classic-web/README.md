# Bellworks Workshop lab

[Open Workshop](https://samrahimi.github.io/bellworks/) · [Try Circuits](https://samrahimi.github.io/bellworks/circuits.html) · [Watch Classic](https://samrahimi.github.io/bellworks/#classic)

Run `./serve` here and open [Workshop](http://127.0.0.1:48627/) in desktop Chrome with graphics acceleration enabled. [Classic](http://127.0.0.1:48627/#classic) opens the original looping machine. The server binds to loopback and serves only `public/`. The included WebAssembly build runs offline. Use Ctrl-C to stop the server or `./serve 8080` to choose another port.

## Try it

Install from the welcome dialog or continue in the browser. On iPhone, use **Share → Add to Home Screen** in Safari. To reopen the installation instructions, choose **Install Bellworks** from the Studio menu or from **Building tips** on desktop. Standalone launches and the direct Classic link skip this dialog. Installation uses the web manifest without an offline cache.

Each Studio panel has an arrow to hide it. Tap the panel name to restore it. On phones, look in the top left menu for files and examples. Use the arrows beside Parts to page through the library, and drag a tile directly to the table. Select a piece to see its properties. Each pair of minus and plus buttons changes the number between them. More actions are under **…** when space is tight.

The first session opens an editable 19-piece run. Click a part to inspect it or drag to move it. Click a number to type a dimension. Shift-click to select multiple pieces, press **G** to group, and **Z** or **Y** to undo or redo. **T** toggles top view and **C** frames the table.

For a quick simulation check, choose **Examples → Six-unit jump**. Inspect the predicted arc, start **Test × 3**, press **F** to follow, drag across the speed graph and press **P** to replay. **Space** pauses or resumes and **B** returns to the editor. Sound starts muted. During playback **M** toggles sound, **Q** cycles quality and **V** changes speed. Use the eye button or **H** to hide the graph and other controls. Pause or resume from the top right, and use the eye or **H** again to restore the full controls.

On touch devices, rotating from portrait to landscape requests fullscreen when the browser supports it. If the browser requires a tap, a short-lived button appears. Returning to portrait exits only an automatically entered fullscreen session. The fullscreen button during playback reflects the browser’s actual state. Browsers without element fullscreen keep the scene in the available viewport.

## Circuits

Choose **Examples → Logic gates & neural networks**. Tap an input or a truth-table row to rebuild and run that machine. Its URL keeps the selected inputs. **Edit in Studio** opens a separate copy with autosave disabled. Use **Save** there to keep your experiments as a normal project. The demos and Studio share the same 120 Hz simulation. A bell strike is a 1, and an absorbed input is a 0. The simulator computes the truth-table cells by running each input pattern.

The **Custom** shelf includes three signal parts. They have built-in behavior in the web and Mac lab engines because an imported mesh or script only supplies a single guide. Open projects containing these parts in a lab build that supports them.

- **Weighted branch** has two outlets. The turquoise arm turns left relative to the incoming marble and the amber arm turns right. Edit either chance from 0 to 1 in steps of 0.01. The other chance is its complement. Each visit gets a fresh draw. Scrubbing reuses those draws. Select the fork again to attach a piece to the other free arm, or drag directly to either outlet. Check track follows one sample through a random fork.
- **Synapse** absorbs the incoming sphere. Its average stopping force is modeled as momentum divided by 0.10 s, using a 1 kg sphere. If the force is strictly greater than the threshold (0–120 N, default 25 N), the emitter produces a new sphere after 0.16 s with the same mass and speed, a fresh orientation and a different color. Equal or weaker hits end that signal.
- **Accumulator** combines hits from two inlets into one running sum. It absorbs every input and stores the sum without decay. When the sum exceeds its threshold (0–120 N, default 50 N), it clears the charge and emits one new marble after 0.16 s with the triggering marble's mass and speed and a different color. The dial shows the charge. Each device keeps its own state. A new run clears it and scrubbing restores it.

For a quick build, tap **Start gate** twice, then **Custom → Accumulator** and **Action → Bell**. Both rails snap into one receptor. The two sockets are three units apart and also match a Weighted branch. Add up to eight gates. The total number of marbles increases to cover each gate. Gates take turns in placement order at the interval set beside **Test run**. An extra release can revisit the same inlet. **Start here** sends every release to the selected checkpoint.

| Machine | Construction |
| --- | --- |
| [Sum](https://samrahimi.github.io/bellworks/circuits.html?circuit=accumulator&in=11) | Two gates feed one Accumulator. Each hit contributes about 36.7 N. Try a 30 N threshold for either input, 50 N for both, or 90 N to store both hits. A disabled input has a 120 N Synapse in place of its straight rail. |
| [Branch](https://samrahimi.github.io/bellworks/circuits.html?circuit=branch) | Eight releases meet a weighted fork. A booster clears the 50 N receptor on the left. A pinwheel keeps the right impact below 50 N. |
| [AND](https://samrahimi.github.io/bellworks/circuits.html?circuit=and) and [OR](https://samrahimi.github.io/bellworks/circuits.html?circuit=or) | Each 1 lowers a 2.5-unit rail by a metre. The two drops add kinetic energy. A threshold of 57 N needs both drops. At 44 N either one is enough. |
| [Majority](https://samrahimi.github.io/bellworks/circuits.html?circuit=majority) | Three equally weighted inputs feed one threshold neuron. Two or more votes make it fire. |
| [XOR](https://samrahimi.github.io/bellworks/circuits.html?circuit=xor) | The first layer computes OR. A booster normalizes each emitted pulse. The same two inputs feed the next layer with negative weights through matching uphill rails. One climb clears 65 N, two do not. |

These are hand-set threshold networks. Vary a rail's rise to change its weight, or edit a receptor threshold to change which patterns get through.

## Where your work goes

- Chrome stores a draft and imported parts in IndexedDB for the current profile, address and port. New, edits and loading examples update this draft. Use **Save** to download a portable `.bellworks` file before clearing site data or switching browsers.
- Both lab targets read versions 1 and 2 and write version 2. Decals travel with the file. Custom pieces refer to their stable IDs. Install each custom part on the receiving device before opening the run. Tide bridge is bundled.
- Use **Custom** for the OBJ wizard, part folders, scripts and source downloads. The browser stores copies. Reload reads the chosen folder again when access is available. See the [part format](public/CUSTOM_PARTS.md).
- The Mac build creates `Bellworks Lab.app` here. It keeps its own `Lab Workspace/` beside the bundle. The production app, production workspace and browser do not share autosaves.

## Build

Run these commands from `classic-web/`. Everything generated stays here, including the compiler cache and a private copy of StageKit for native compilation.

```sh
./build           # WebAssembly, shaders and browser assets in public/
./build mac       # Apple Silicon app with Metal
./build both      # Both targets
open 'Bellworks Lab.app'
```

Use Python 3 and, on Mac, the Xcode command line tools. The build reads the parent's cached StageKit revision from `../scripts/stagekit`, falling back to a sibling `music-videos/StageKit` checkout. Set `STAGEKIT_ROOT` to the directory containing `StageKit/` to override. The first build fetches the checksum-verified nlohmann JSON header. Web builds use Emscripten 4.0.23 in `.tools/emsdk` or an existing compiler specified by `EMXX`. The browser needs WebGPU, WebAssembly SIMD and exception handling.

## Shared source

[stage.py](stage.py) copies the parent headers and Workshop sources to the ignored `.tools/shared/` directory. It applies [workshop.patch](workshop.patch) only to that copy. This keeps the lab's C++ parts, graph, rendering, impact model, replay and diagnostics identical across WebAssembly and Metal while leaving the main app untouched. Changes to the staged copy are overwritten by the next build. Update the patch when changing those shared features. The web demos use [circuits.js](public/circuits.js) to compose ordinary version 2 projects.

| Change | Where it lives |
| --- | --- |
| Placement, validation, settings, history, groups, camera, picking and commands | Both targets compile Bellworks' existing C++ headers, starting at `../workshop/Editor.h`. |
| Parts, scripts, scene, gallery, Classic, diagnostics, 120 Hz playback and Foley | Both use the original C++ definitions. `prepare.py` lifts the portable sections of mixed Mac files into ignored includes for the browser. |
| Project fields, limits and compatibility | [ProjectCodec.h](ProjectCodec.h) is compiled into both lab builds. [NativeProject.mm](NativeProject.mm) and [WebProject.h](WebProject.h) connect files and images to the codec. |
| Browser integration | [studio.cpp](studio.cpp) exposes editor state and target rectangles to [workshop.js](public/workshop.js). [app.js](public/app.js) forwards events. [meshes.h](meshes.h) and [gpu.js](public/gpu.js) send StageKit geometry and textures to WebGPU. |
| Mac integration | [native](native) builds the existing AppKit host with a private bundle ID, local draft location and the shared project codec. |

The lab reads parent sources without modifying them. Keep new shared work in this folder while the experiment is separate. UI presentation, GPU backends and shaders, storage, image decoding, audio output and some custom-part import checks are platform-specific. A new editor action can share its behavior and hit target but still needs browser styling and a label. Before merging upstream, move the plain C++ scene, decal and wizard functions into shared headers and let the OBJ reader accept a stream directly. That will remove the temporary dependence on source boundaries in `prepare.py`.

## Publish

GitHub Pages serves the root of the `gh-pages` branch. That branch contains only the committed `classic-web/public/` directory, including the compiled WebAssembly and `.nojekyll`. After rebuilding and testing, commit the changes on `main`. Publish from the Bellworks repository root with these commands.

```sh
git push origin main
git subtree push --prefix=classic-web/public origin gh-pages
```

The hosted site and the local preview have separate browser storage. Use Save and Open to move a project between them.

## Verify

```sh
node test.mjs
node test-circuits.mjs
node test-fullscreen.mjs
./test-mac --render
npm install --prefix .tools --no-audit --no-fund playwright-core@1.58.2
node test-browser.mjs
node test-circuits-browser.mjs
node test-install.mjs
```

Use a recent Node release. The first test drives the compiled WebAssembly module. The circuit tests exercise the probability endpoints, replay, the 20 logic patterns and all four Accumulator patterns at three thresholds. The fullscreen test simulates browser rotation. The Mac suite runs the existing Bellworks tests with the lab codec in a temporary fixture folder and optionally checks decal orientation in Metal. The browser test opens installed Chrome with a disposable profile and its own loopback port. It exercises touch placement, independent panels, per-field adjustments, picking and control alignment on desktop and in both phone orientations, grouped moves, numeric settings, undo, OBJ and script imports, a decal, save/open, draft recovery, jump diagnostics, timed releases, hidden controls, scrubbing, replay and Classic. The Circuits browser test runs the demos and checks that opening a project copy protects the original draft. Set `BELLWORKS_URL` to the published Studio root to repeat it on Pages. The install test checks the manifest with Chrome and exercises the dialog, tap activation, simulated iPhone instructions and standalone launch without installing an app.
