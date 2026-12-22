# Astra Engine

**Astra is a custom real-time 3D rendering engine built in C++20.** It traces light through moving worlds and draws every frame using a palette of 95 printable ASCII characters.

[Download for Windows · 2.0](https://github.com/Alfredo12111/AstraEngine/releases/download/v2.0.0/Astra-2.0.0-Windows-x64.zip) · [Build 2.1 with Selenite](#build-from-source) · [Architecture](docs/ARCHITECTURE.md) · [Benchmarks](benchmarks/README.md) · [Controls](docs/TOUR.md)

![Inside Meridian, looking through a honeycomb hull toward a succession of illuminated rings around the spindle](docs/frames/meridian.png)

**84,339,084 rays. 41,472 characters.** Read *Inside the Ring* as [96 lines of plain text](docs/frames/meridian.txt), [inspect the full-size render](docs/frames/meridian.png) or [replay it from the saved grid](docs/ARCHITECTURE.md#inside-the-ring).

## From light to letters

A `/` and a `\` can be equally bright. Only one follows the slope of a steel brace. As the habitat turns, Astra has to keep that brace intact while its angle, shadow and reflection all change.

1. **Build the world.** Astra generates meshes, animates assemblies and moves the camera through a 3D scene. The engine measures detail in character rows, so a truss can span the screen up close and shrink to a single stroke from orbit.
2. **Trace the light.** The Vulkan renderer uses hardware ray queries. A separate multithreaded CPU tracer traverses its own bounding volume hierarchy. Both support direct lighting, reflections and multi-bounce path tracing.
3. **Track motion.** Astra projects each visible surface back into the previous frame. It checks object identity, depth and surface orientation before reusing light samples, keeping fine details steady as the camera moves.
4. **Choose the glyph.** The engine measures the ink coverage, shape and stroke direction of the actual font. It matches those shapes to light samples inside each cell, then writes one printable character and one foreground color on black.

The same grid drives the native viewer, terminal, live wallpaper and video encoder. Save it once and you can reconstruct the frame without loading the 3D world again.

[Follow a frame through the source](docs/ARCHITECTURE.md#inside-the-ring) · [Explore the engine modules](docs/ARCHITECTURE.md#code-map) · [Build a scene](docs/SCENES.md)

## Three worlds, 60 camera views

**Meridian · Orbital Megastructure**

Look down the spindle at eight rotors turning in alternating directions. Fly past maintenance bridges and through the open honeycomb hull, then press **4** to see the entire habitat inside a tilted collector **12.22 km across**. [Six flight paths](docs/TOUR.md#meridian--orbital-megastructure) · [Geometry and rotation](docs/ARCHITECTURE.md#meridian)

| RT-64 · Soviet Brutalist Observatory | Selenite · Subterranean Crystal Cavern |
| --- | --- |
| ![A radio telescope above a snowy access road as aircraft cross the clouds](docs/frames/rt64.png) | ![Underground falls between blue crystal blades reflected in a lake](docs/frames/selenite.png) |
| Follow the access road to a 64-metre dish built from **1,824 reflector panels**. Climb behind the dish to see the steelwork or press **J** to bring three aircraft through the low cloud. | Fly through a cavern built from **4.25 million unique triangles**. Follow a glint through a crystal, dive beneath a moving reflection or watch a single drop send a ring across a pool. |
| [30 views](docs/RT64.md) · [Plain text](docs/frames/rt64.txt) · [Replay grid](docs/frames/rt64.grid.json) | [24 views](docs/CAVERN.md) · [Plain text](docs/frames/selenite.txt) · [Replay grid](docs/frames/selenite.grid.json) |

In the [RT-64 flyover benchmark](benchmarks/rt64/README.md#rt-64-launcher), Astra held its **30 fps cap at 3840 × 2160** on a GeForce RTX 5060 Ti. The test used a hidden Vulkan window with a 640 × 216 character grid and averaged [23.17 ms of rendering time per frame](benchmarks/rt64/desktop-live-2160p.json).

## Take the controls

The [Windows 2.0 ZIP](https://github.com/Alfredo12111/AstraEngine/releases/download/v2.0.0/Astra-2.0.0-Windows-x64.zip) includes Meridian and RT-64. [Build 2.1](#build-from-source) for all three environments. After building on Windows, open `Selenite.cmd` for a four-minute flight from the shore to the falls.

1. For the portable version, extract the entire ZIP and keep the Runtime folder beside `Astra.exe`. Quit any earlier Astra instance in the notification area, then launch **Astra.exe**.
2. Choose a scene. **Space** plays a preview and **C** opens the camera sheet.
3. Choose **Open viewer** or press **F11** to enter the live 3D scene. Drag to look around, use **W A S D** to fly and **Q / E** to descend or climb. Press **L** to rejoin the camera path or **B** to return to the library.

The portable app is unsigned and includes the desktop runtime. A GPU with Vulkan ray queries gives the best performance. The CPU tracer also runs on machines without compatible graphics hardware. Speed depends on the scene, grid size and rendering settings.

[Release notes and checksums](https://github.com/Alfredo12111/AstraEngine/releases/tag/v2.0.0) · [Desktop guide](docs/DESKTOP.md) · [Selenite print collection](docs/GALLERY.md#selenite-prints)

## Make a scene your own

- **Scene settings** remember the camera, density, quality, animation and lighting independently. Adjust the cavern’s water and light, or RT-64’s weather and dish tracking, then render a fresh preview.
- **Wallpaper** attaches one live scene behind Explorer’s icons. Choose a monitor, frame cap and power policy. Minimize to the tray and stop it there to reveal your previous background. Windows shell compatibility varies. [Wallpaper options](docs/DESKTOP.md#wallpaper)
- **Export** saves PNG, text, ANSI, replayable grids or video. H.264 can use FFmpeg or Windows Media Foundation. Other movie encodings require a compatible FFmpeg installation. [Export guide](docs/DESKTOP.md#export-and-capture)
- **Import scene** installs a data package and renders its previews. Drag `examples/Resonance.astra` into the window to try the included armillary. [Build a package](docs/PACKAGES.md)
- **Terminal** opens the live engine with **Ctrl+T**. The standalone native CLI also works outside the app. Linux CPU builds support headless rendering and interactive terminals.

## Native commands

Run the engine directly from PowerShell in the extracted Windows folder.

```powershell
.\Runtime\ascii-render.exe library
.\Runtime\ascii-render.exe views --scene rt64
.\Runtime\ascii-render.exe terminal --scene rt64 --preset winter
.\Runtime\ascii-render.exe render --scene orbital-megastructure --preset exterior --width 1920 --height 1080 --output orbit.png --metadata
.\Runtime\ascii-render.exe replay --input orbit.grid.json --output replay.png
```

For Selenite, run these commands from the repository root after [building 2.1](#build-from-source).

```powershell
.\.build\release\ascii-render.exe views --scene crystal-cavern
.\.build\release\ascii-render.exe desktop --scene crystal-cavern --preset tide --quality fine --fullscreen
```

In the extracted Windows folder, use `.\Astra.exe --list | Out-String` to include imported scenes. [Control the open app](docs/DESKTOP.md#control-a-running-library) or see the [native camera and command guide](docs/TOUR.md).

## Build from source

Windows builds use the Visual Studio C++ desktop workload and Windows SDK, Python 3.10+, CMake, Ninja and the .NET 10 SDK. The build can stage CMake, Ninja and its pinned native dependencies inside the project. The first source build needs network access.

```powershell
.\build.ps1 -Preset release
.\.build\release\Astra.exe
```

For a portable ZIP, build with `-Publish` and run `python tools/package.py --desktop-only`. The [build guide](docs/BUILD.md) covers offline builds, Linux, tests and packaging. The separate [gallery archive](https://github.com/Alfredo12111/AstraEngine/releases/download/v2.0.0/Astra-2.0.0-Gallery.zip) contains 42 native renders with text and replay data, including seven wallpaper sizes. It is optional for running and building the Windows app.

| Using Astra | Engine and verification |
| --- | --- |
| [Desktop guide](docs/DESKTOP.md) | [Architecture](docs/ARCHITECTURE.md) |
| [Controls and command-line settings](docs/SETTINGS.md) | [Scene format](docs/SCENES.md) |
| [Wallpaper and film recipes](docs/WALLPAPER.md) | [Desktop tests and limitations](docs/TESTING.md) |
| [Gallery index](docs/GALLERY.md) | [Benchmarks](benchmarks/README.md) · [Third-party notices](docs/THIRD-PARTY.md) |
