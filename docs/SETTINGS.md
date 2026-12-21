# Operating Astra

All examples use `ascii-render` below. In PowerShell use `.\Runtime\ascii-render.exe` from the portable Windows folder or `.\launch.ps1` from this project. In Linux use `./ascii-render`. Paths containing spaces should be quoted. All file writing commands reject an existing destination by default. Specify `--overwrite` only for files you want to replace.

## Choose a frontend

| Command | Use |
| --- | --- |
| `devices` | Query the installed Vulkan loader, adapter IDs, capabilities and reasons for rejection. |
| `library`, `views --scene rt64` | List the installed cards or all cameras for the selected project. `desktop --library` opens the visual chooser. |
| `terminal` | Follow the console size. `--single-frame --no-color` writes text without cursor codes. With a pipe or unsupported console, automatic mode uses a single frame. |
| `desktop` | Native resizable art window. Add `--fullscreen` and a zero-based `--monitor` or `--editor` to open a second window. |
| `wallpaper` | Live wallpaper behind Explorer icons on Windows. Use the [desktop library](DESKTOP.md) to manage its lifetime and monitor. |
| `render` | Save a timestamped view. Choose the instant with `--time` in seconds, and the format with the filename extension. |
| `export` | Encode a deterministic camera pass. See the [movie guide](WALLPAPER.md). |
| `replay` | Draw a saved grid directly. No model or renderer is required. |
| `benchmark` | Run a batch, reporting renderer timing separately from presentation. Add `--report run.json`. |
| `validate` | Build the selected scene, render a diagnostic frame and check its output. This differs from enabling the Vulkan validation layer with `--validation`. |
| `help` | Print the option reference. |

For live terminal or desktop timing, run in a real window or console with `--frames 180 --report live.json`. The first eight presentations warm up the measurement. The remaining intervals include frame pacing and actual output. In the terminal these times end when the console accepts each write. A redirected terminal runs in single-frame mode.

### Navigation and the inspector

| Action | Keys |
| --- | --- |
| Forward, left, back, right | W A S D |
| Down, up, fast travel | Q, E, Shift with movement |
| Look and zoom | Arrow keys and +/−. In the window, drag and scroll. |
| Freeze time, reset, follow path | Space, R, L |
| Choose a Meridian path | 1 inside, 2 crossing, 3 axial, 4 exterior, 5 industrial, 6 loop |
| Choose an RT-64 camera | 1 winter, 2 wallpaper, 3 aperture, 4 trellis, 5 trunnion, 6 receiver, 7 motherland, 8 portrait, 9 duga |
| Step through all views | Comma for previous, period for next |
| Cycle rendering, change ink in Meridian or lamps in RT-64, toggle ASCII help | P, C, H |
| Select the overflight | J in RT-64 with traffic and time enabled |
| Switch scenes | B in either viewer. In the terminal, use arrows or a number to preview and Enter to close the browser. |
| Capture a clean PNG in the current working directory | K, generating `astra-<clock>.png` |
| Inspect / full screen | Right-click a surface, Tab for controls, F for full screen |
| Correct physical cell aspect in a terminal | [ decreases height/width, ] increases it in steps of 0.05 |
| Exit | Esc in the viewport or terminal. Ctrl+C interrupts console work. |

**RT-64 Terminal.cmd** loads `presets/rt64-terminal.json`. It uses the current console size, a 30 fps cap, adaptive sampling and two paths per position in the wallpaper profile. A plain `terminal --scene rt64` uses the cheaper compact default. The offline print and desktop settings are separate. In single-ink outdoor mode the matcher multiplies exposure by 0.64 and contrast by 1.61, up to 3, so the character shape can carry the midtones without dimming individual strokes. This local adjustment leaves saved settings unchanged.

The inspector is a separate window. Choose its initial page with `--editor-page scene|camera|light|render|files|stats|library` and `--editor`.

1. **Scene** filters the hierarchy and edits groups and instances. The procedural fields are staged. Select **Rebuild geometry** to apply them. IDs retain compatible overrides. Rebuilding starts a new undo history. Outdoor projects expose **Weather** and **Motion** here. Use **Undo** and **Redo** for edits within the current scene.
2. **Camera** holds path playback, physical speed, cinematic drift, lens and placement. Add a bookmark to keep one view. Append at least three views and choose **Create 60 s loop** for a new spline. Use **Check path clearances** after placement or geometry changes.
3. **Light** edits a shared material or assigns one to a selected instance. Choose a light to change its energy and direction or position.
4. **Render** controls the integrator, character matching and preview budget. Choose **Apply type** to rebuild the glyph dictionary after type or ramp edits.
5. **Files** opens models or projects, saves a project, renders the current view or exports a movie. Check output size, frame rate, path, codec and overwrite state. Cancel a running movie from the progress panel.
6. **Stats** shows timing, geometry, ray work and memory. Frame timing has separate render and presentation measurements.
7. **Library** shows the installed ASCII thumbnails. Click a preview or use **Open view**. The active scene can also enter its live wallpaper mode.

**Saving during motion.** Press **K** in either viewer. Astra copies that frame's characters and font before the help display, then writes the image on a background thread. You can change the camera or scene as it saves. There is room for one active save and two more waiting. A longer burst can briefly wait for the oldest file. A normal exit lets pending writes finish. Add `--metadata` to keep the matching TXT and grid.

For a controlled capture from a running desktop session, specify a one-based frame number and a total length. This example captures frame 75 during the pass and continues to frame 181.

```powershell
.\launch.ps1 rt64 --time 33 --frames 181 --capture-frame 75 --output crossing.png --metadata
```

Omit `--capture-frame` to save the last frame of a finite desktop run. Use `render --time` if you need a prescribed simulation instant. Live frame numbers depend on presentation timing. A timing report measures playback through the last presentation. The app still waits for outstanding files before returning. A scheduled file error fails the command.

### Preset selection

`--preset` usually names a **camera**. `--quality` selects the **render workload**. For compatibility `--preset performance` and `--preset quality` request a render level with the scene's first camera. Load a settings file with `--config`, then give explicit CLI overrides. Changing the quality level replaces its dependent defaults, including sample count, before explicit numeric CLI overrides are applied.

| Level | Subcells × samples per subcell | Integrator | Max bounces | AO distance | LOD | Mapper |
| --- | ---: | --- | ---: | ---: | ---: | --- |
| compact | 4 × 1 | direct | 1 | 0 | 0.68 | shape |
| performance | 4 × 1 | direct | 1 | 0 | 0.85 | edges |
| quality | 12 × 1 | reflection | 2 | 12 m | 1 | shape |
| wallpaper | 12 × 2 | reflection | 2 | 12 m | 1 | shape |
| fine | 12 × 3 | reflection | 2 | 20 m | 1.35 | shape |
| ultra | 12 × 12 | path | 5 | 0 | 1.7 | shape |

Without a preset file, terminal mode starts with compact, desktop with quality, still rendering with fine and movies with wallpaper. The [RT-64 desktop launcher](../presets/rt64-live.json) selects fine, four paths per subcell and adaptive work. It inherits the 30 fps desktop cap so that choosing Wallpaper in the library can lower it to 18. A user-supplied `--fps` or frame-cap edit takes precedence. For faster exploration, `desktop --scene rt64 --quality quality --fps 60` uses one path per position. The [4K still file](../presets/ultra.json) overrides ultra to 32 samples per subcell and six bounces. The three Meridian wallpaper files use fine with four samples per subcell. The four RT-64 loop presets use wallpaper with three paths per subcell and circular history. The live watch uses two paths and a continuous clock. The [performance](../presets/performance.json), [quality](../presets/quality.json) and [quiet](../presets/desktop-quiet.json) files also set the presentation rate, cell pitch and preview budget.

### Practical recipes

```text
ascii-render desktop --scene rt64 --preset approach
ascii-render terminal --scene rt64 --time 34 --color truecolor
ascii-render terminal --scene orbital-megastructure --preset inside-ring --fps 30
ascii-render terminal --columns 140 --rows 50 --mono --aspect 2
ascii-render terminal --single-frame --no-color > scene.txt
ascii-render desktop --scene orbital-megastructure --preset inside-ring --fullscreen
ascii-render desktop --scene orbital-megastructure --editor
ascii-render desktop --scene scenes/resonance.json --palette physical --editor
ascii-render render --preset exterior --width 3840 --height 2160 --output orbital.png --metadata
ascii-render render --scene mirror --quality ultra --spp 48 --bounces 6 --output mirror.png
ascii-render render --preset industrial --time 38 --output plant.ans --color truecolor
ascii-render render --scene studio --output sample.json
ascii-render replay --input sample.json --output sample.png
ascii-render export --preset wallpaper --width 2560 --height 1440 --fps 30 --duration 30 --output orbital.mp4
ascii-render benchmark --scene orbital-megastructure --preset performance --frames 240 --report run.json
```

Older Windows PowerShell can transcode redirected stdout. Using `--output scene.txt` with `--single-frame` bypasses that behavior. For a true black background, set the terminal background to black if it overrides ANSI black or if you use mono. Use a monospace font with ligatures disabled. Window and PNG masks use the bundled font independently of the console font.

## Field reference

- **Scene and time.** `--scene` accepts `crystal-cavern` (alias `cavern`), `rt64`, `orbital-megastructure` (aliases `orbital` and `meridian`), `resonance`, `studio`, `mirror`, a JSON project or an imported model. `--preset` selects a path or bookmark ID. `--eye`, `--target`, `--up` and `--sun` take comma-separated triples, for example `--eye 0,0,12`. `--fov` is vertical in degrees (5–155). `--ortho` takes a positive view height in metres. Use `--no-tour` for a fixed view, `--paused` to freeze interactive time, `--loop` or `--no-loop` and `--duration` in seconds. `--frames` sets a finite frame count. `--fps` accepts 1–144. `--speed` scales machinery. Project parameters are covered in [Scenes](SCENES.md).
- **Compute.** `--backend auto|vulkan|cpu`. Explicit Vulkan requests report errors if unavailable. Use `--adapter N` after `devices`, `--threads 1..24` to cap CPU workers, `--gl` for the alternate desktop presentation path, `--diagnostics` for detailed feature readback, `--cold` to bypass Astra's pipeline cache and `--validation` with the developer layer installed. Diagnostics change performance.
- **Resolution.** `--width` and `--height` are pixels (64–8192), `--columns` and `--rows` are characters. Ensure any forced grid fits its image. `--glyph-width` accepts 5–64 and `--glyph-height` accepts 9–112 pixels. Meridian's automatic image pitch at 1080p, 1440p and UHD is 7×12, 8×14 and 10×17 respectively. With `dense` in the RT-64 defaults it is 5×9 below 1,730 px in height and 6×10 at and above that threshold. Explicit pitches take precedence. Black margins accommodate incomplete cells. `--aspect` is the physical cell height divided by width (0.5–4). It changes camera projection.
- **Transport.** `--integrator direct|reflection|path`, `--samples 1|2|4|6|12`, `--spp 1..256`, `--bounces 1..12`, `--local-lights 0..8`, `--ao 0..5000` in metres, `--no-shadows`. `--error` enables statistical early termination with a positive tolerance up to 1. Leave at 0 for fixed work. `--sun-scale` and `--sky-scale` range from 0 to 30. `--seed` sets sampling and generation seeds together.
- **Detail and stability.** `--lod 0.1..16` biases projected detail. `--full-lod` forces detailed meshes. `--temporal 0..0.96` controls radiance history, `--stability 0..1` controls glyph inertia. `--no-reprojection`, `--fixed-noise` and `--vary-noise` support comparisons. Interactive adaptation uses `--adaptive`, `--min-samples` and `--target-ms`. Use `--fixed` for controlled comparisons.
- **Characters.** `--font regular|medium|bold|heavy`, `--mapper density|edges|shape` and `--ramp " .:-=+*#%@"`. Include a leading space. `--palette silver|steel|amber|physical` controls foreground only. Outdoor scenes reserve chromatic ink for emissive red lenses. Terminal `--color auto|mono|16|256|truecolor` determines encoding. `--mono` and `--no-color` request plain ink. Use `--exposure 0.001..100`, `--contrast 0.25..3`, `--edges 0..2` and `--bloom 0..1` before matching.
- **Saving.** `.png` is lossless. `--metadata` adds `.grid.json` and `.txt` beside a PNG. `.ans` stores colored text. `.json` alone stores the replayable grid. Use `--save-scene my-view.json` with `render` to persist an editable scene. Grid replay contains appearance only. A project describes scene construction.

### Outdoor viewing and loop controls

The [RT-64 field guide](RT64.md) gives exact switches, units and ranges. Use `--wallpaper-mode` for quiet playback in the scene's wallpaper view. Combine it with `--fullscreen` to fill a monitor. `--fps` overrides the usual quiet limit. `--loop-history 0..64` sets the number of circular pre-roll samples for a periodic export, subject to a frame-count and memory limit. The outdoor default is 24. Ordinary navigation and non-looping video follow the live weather clock. See [Wallpaper](WALLPAPER.md).

### Water and crystal controls

The [cavern guide](CAVERN.md) covers the hydrology parameters and camera routes. `--tight` fits the font's visible ink into a tall cell. `--no-tight` restores the original fit. The matching JSON property is `tight`. A grid archive records the fit so replay uses the same mask. The `time` field records the initial instant in seconds.

## Settings JSON

Settings use `"format": "astra.settings"`, `"version": 1` and optional `scene`, `preset`, `render`. Unknown fields and invalid values are diagnosed. Rendering fields use camel case, for example `glyphWidth`, `localLights`, `fullLod`, `sunScale`, `minSamples`, `targetMs`, `fixedNoise`, `whiteInk`, `dense`, `loopHistory` and `wallpaperMode`. Use `font` values `Regular`, `Medium`, `Bold` or `ExtraBold` in JSON. A zero aspect, FOV or target time requests automatic handling. See `apps/config.cpp` for exact schema validation and the shipped JSON files for working examples.

```json
{
  "format": "astra.settings",
  "version": 1,
  "scene": "orbital-megastructure",
  "preset": "crossing",
  "render": {
    "quality": "quality",
    "font": "ExtraBold",
    "palette": "silver",
    "glyphWidth": 8,
    "glyphHeight": 14,
    "adaptive": true,
    "fps": 30,
    "targetMs": 26,
    "minSamples": 4
  }
}
```
