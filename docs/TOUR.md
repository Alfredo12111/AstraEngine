# Native camera and command guide

For the Windows application, start with [the desktop guide](DESKTOP.md). These shortcuts are for the source tree after [building](BUILD.md) or a full development package. In the portable Windows download, run `.\Runtime\ascii-render.exe` directly for native subcommands.

## Windows shortcuts

| Open | Result |
| --- | --- |
| `Library.cmd` | Open the desktop library. A native viewer is available on builds without the app. Press **B** to return to the library. |
| `Selenite.cmd` | Fly from the high bank to the cascades. The portable build includes this shortcut inside `Runtime`. |
| `RT-64.cmd` | Fullscreen over the access road at 30 fps with four samples per position. Press **J** for the approaching aircraft and **C** to switch the red lights. |
| `RT-64 Wallpaper.cmd` | Quiet, live fullscreen watch at 18 fps. See [behind-icon playback](WALLPAPER.md) for Windows. |
| `RT-64 Terminal.cmd` | Run the winter watch in a resizable console. Press **B** and a number to preview another scene, then **Enter** to open it. |
| `Explore.cmd` | Enter Meridian's rotating service drum in full screen. |
| `Inspector.cmd` | Windowed editor. Use **B** to change worlds or **Tab** to show and hide the controls. |
| `Terminal.cmd` | Meridian in the console. |

On Linux, run `./ascii-render terminal --scene rt64` or `./ascii-render terminal` in the Linux build output. The [build guide](BUILD.md) covers toolchains and offline builds.

**F** toggles fullscreen in the desktop viewer. **Esc** exits. **,** and **.** step through the cameras in either viewer. The [RT-64 field guide](RT64.md) lists the 30 cameras, weather and motion controls. Open [the RT-64 section of the gallery](GALLERY.md) for close studies and [the measurements](../benchmarks/rt64/README.md) for performance and validation.

The [launch profile](../presets/rt64-live.json) favors smoother shading on the reflector. To use the lighter 60 fps profile, run `.\launch.ps1 desktop --scene rt64 --quality quality --fps 60 --fullscreen`. The native scene picker keeps your current rendering budget when you change scenes.

## Selenite · Subterranean Crystal Cavern

Use `.\launch.ps1 cavern` from source for the live lake view. Add `--fullscreen --preset passage` for the four-minute journey from the shore to the falls. In the portable build, run `.\Runtime\ascii-render.exe desktop --scene crystal-cavern --quality fine --preset passage --fullscreen`. See the [cavern guide](CAVERN.md) for the 24 viewpoints, interactive controls and loop recipes.

## Meridian · Orbital Megastructure

Stay still for the opening dolly. Switch compositions with the number keys. Move the camera to take control, then press **L** to rejoin the path.

| Key | Path | Look for |
| --- | --- | --- |
| 1 | Inside the Ring | The honeycomb wall at arm's reach and the dark bore beyond the spindle |
| 2 | The Crossing | Parallax across the bridges and independent decks |
| 3 | Axial Abyss | A line of sight through the nested service collars |
| 4 | Exterior Monument | The oblique collector surrounding the habitat system |
| 5 | Industrial Flythrough | An inspection passage between ribs, pipes and openings |
| 6 | Desktop Loop | A closed orbit with periodic machinery |

**WASD** travels, **Q/E** moves down/up, **Shift** accelerates and the **arrow keys** look around. Use **+/−** to zoom, **Space** to pause and **R** to reset. **P** cycles quality, **C** changes ink in Meridian, **H** shows help and **K** saves a clean frame. In the window, drag to look, scroll to zoom, right-click a component to inspect it, press **Tab** for the editor and **F** for full screen. In a terminal **[** and **]** correct the font aspect.

## Run a specific view

Run these examples from the source root. For commands that use the `gallery` directory, extract the [optional artwork](GALLERY.md) here first.

```powershell
.\launch.ps1 devices
.\launch.ps1 library
.\launch.ps1 rt64 --preset trellis
.\launch.ps1 watch
.\launch.ps1 terminal --scene rt64 --time 34 --color truecolor
.\launch.ps1 replay --input gallery/rt64/01-winter-watch.grid.json --output winter.png
.\launch.ps1 export --config presets/rt64-ultrawide.json --output winter.mp4
.\launch.ps1 desktop --config presets/quality.json --fullscreen
.\launch.ps1 editor --scene resonance
.\launch.ps1 terminal --columns 140 --rows 50 --fps 30
.\launch.ps1 terminal --single-frame --no-color
.\launch.ps1 render --preset exterior --config presets/ultra.json --output monument.png --metadata
.\launch.ps1 replay --input gallery/01-inside-the-ring.grid.json --output proof.png
.\launch.ps1 export --config presets/wallpaper-1440p.json --output orbit.mp4
.\launch.ps1 benchmark --preset performance --frames 240 --report run.json
.\launch.ps1 validate
```

You can replace `.\launch.ps1` with `.\ascii-render.exe` for native subcommands. Use `render --output frame.txt` to write exact ASCII bytes regardless of the shell's redirection encoding. Use a new filename or explicitly request `--overwrite`.

The renderer selects a compatible Vulkan ray-query device or falls back to its multithreaded CPU tracer. The latter works headlessly. For a lighter native preview try `.\launch.ps1 desktop --config presets/performance.json` or `.\launch.ps1 quiet`. Windows desktop viewing requires working graphics drivers. Windows can encode standard H.264 through Media Foundation. The other codecs need FFmpeg. The application works offline.

## Exporting video from the app

Open **Export**, choose a movie format and select **Render preview** to inspect the first frame. Set the duration and frame rate before saving the movie. [Encoding and loop options](DESKTOP.md#export-and-capture)

![RT-64 video settings with a freshly rendered preview](images/video.png)

## More to explore

Open the editable [Resonance project](../scenes/resonance.json) to inspect a glTF model, hierarchical motion and a camera path. The Studio and Mirror fixtures isolate lighting and reflection. The [scene guide](SCENES.md) covers the native format and [scene packages](PACKAGES.md) explains how to install one in the library.

![The imported Resonance scene in the library](images/imported.png)
