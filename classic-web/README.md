# Bellworks Workshop lab

[Open Workshop](https://samrahimi.github.io/bellworks/) · [Watch Classic](https://samrahimi.github.io/bellworks/#classic)

Run `./serve` here and open [Workshop](http://127.0.0.1:48627/) in desktop Chrome with graphics acceleration enabled. [Classic](http://127.0.0.1:48627/#classic) opens the original looping machine. The server binds to loopback and serves only `public/`. The included WebAssembly build runs offline. Use Ctrl-C to stop the server or `./serve 8080` to choose another port.

## Try it

Install from the welcome dialog or continue in the browser. On iPhone, use **Share → Add to Home Screen** in Safari. To reopen the installation instructions, choose **Install Bellworks** from the Studio menu or from **Building tips** on desktop. Standalone launches and the direct Classic link skip this dialog. Installation uses the web manifest without an offline cache.

Each Studio panel has an arrow to hide it. Tap the panel name to restore it. On phones, look in the top left menu for files and examples. Use the arrows beside Parts to page through the library, and drag a tile directly to the table. Select a piece to see its properties. Each pair of minus and plus buttons changes the number between them. More actions are under **…** when space is tight.

The first session opens an editable 19-piece run. Click a part to inspect it or drag to move it. Click a number to type a dimension. Shift-click to select multiple pieces, press **G** to group, and **Z** or **Y** to undo or redo. **T** toggles top view and **C** frames the table.

For a quick simulation check, choose **Examples → Six-unit jump**. Inspect the predicted arc, start **Test × 3**, press **F** to follow, drag across the speed graph and press **P** to replay. **Space** pauses or resumes and **B** returns to the editor. Sound starts muted. During playback **M** toggles sound, **Q** cycles quality and **V** changes speed. Use the eye button or **H** to hide the graph and other controls. Pause or resume from the top right, and use the eye or **H** again to restore the full controls.

On touch devices, rotating from portrait to landscape requests fullscreen when the browser supports it. If the browser requires a tap, a short-lived button appears. Returning to portrait exits only an automatically entered fullscreen session. The fullscreen button during playback reflects the browser’s actual state. Browsers without element fullscreen keep the scene in the available viewport.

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
node test-fullscreen.mjs
./test-mac --render
npm install --prefix .tools --no-audit --no-fund playwright-core@1.58.2
node test-browser.mjs
node test-install.mjs
```

Use a recent Node release. The first test drives the compiled WebAssembly module. The second exercises rotation and fullscreen events with a simulated browser. The Mac suite runs the existing Bellworks tests with the lab codec in a temporary fixture folder and optionally checks decal orientation in Metal. The browser test opens installed Chrome with a disposable profile and its own loopback port. It exercises touch placement, independent panels, per-field adjustments, picking and control alignment on desktop and in both phone orientations, grouped moves, numeric settings, undo, OBJ and script imports, a decal, save/open, draft recovery, jump diagnostics, timed releases, hidden controls, scrubbing, replay and Classic. The install test checks the manifest with Chrome and exercises the dialog, tap activation, simulated iPhone instructions and standalone launch without installing an app.
