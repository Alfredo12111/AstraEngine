# Astra

**A desktop library for live, three-dimensional ASCII art.** Fly through a crystal cavern, explore a rotating orbital habitat or cross the snow toward a Soviet radio observatory. Choose a camera, move through the scene or let it play behind your Windows desktop icons.

**Selenite is included in the 2.1 source build.** [Build the Windows application](#build-from-source) to explore the new cavern. The earlier [Windows 2.0 ZIP](https://github.com/Alfredo12111/AstraEngine/releases/download/v2.0.0/Astra-2.0.0-Windows-x64.zip) includes Meridian and RT-64. [Release notes and checksums](https://github.com/Alfredo12111/AstraEngine/releases/tag/v2.0.0) · [Download the still gallery](https://github.com/Alfredo12111/AstraEngine/releases/download/v2.0.0/Astra-2.0.0-Gallery.zip) · [Camera and export guide](docs/TOUR.md)

![Selenite in the Astra library, looking across a lake at the underground falls](docs/images/cavern.png)

## Open the library

1. Extract the entire Windows ZIP. Quit any earlier Astra instance in the notification area, then **open `Astra.exe`**. Keep the Runtime folder beside it. The desktop runtime, fonts, shaders and scenes are included.
2. Select a scene. Press **Space** to animate its opening view or **C** to see the available cameras. Click the image and zoom in to read the characters.
3. Choose **Open viewer** or press **F11** for fullscreen. Drag to look around, travel with **W A S D**, and press **B** to return. **F1** in the library lists the shortcuts.

The portable app is unsigned and runs locally without an account or a separate .NET installation. For best performance, use a current graphics driver with Vulkan ray queries. A CPU tracer is available for machines without compatible hardware. Real-time speed depends on resolution, density, lighting and scene complexity.

## Three environments, 60 views

### Selenite · Subterranean Crystal Cavern

Start at **The Confluence**. For a direct flight from shore to falls, open `Selenite.cmd` after building on Windows. Look up at **Cathedral Falls**, follow the river back to its source in **Above the Rapids**, or drift through a submerged arch in **Below the Waterline**. **A Slow Crossing** follows a continuous circuit around the lake. The 24 views include four moving cameras and two close-ups of the same spring at very different scales. [Explore Selenite](docs/CAVERN.md) or [render its print collection](docs/GALLERY.md#selenite-prints).

![The three environments in the Astra library](docs/images/library.png)

| Meridian · Orbital Megastructure | RT-64 · Soviet Brutalist Observatory |
| --- | --- |
| Six paths through the habitat, from the service decks to an exterior orbit. Follow the spindle past maintenance bridges, nested collars and independently rotating machinery. | Thirty cameras across the observatory, radar array, silos, forest and monument. Follow the aircraft through low cloud or look up into the reflector from its service platforms. |
| Start **Inside the Ring**. Press **4** in the viewer to see the full structure. | Start **The long winter**. Press **J** for the approaching flyover. [Explore the field guide](docs/RT64.md). |

![RT-64 scene controls and four alternate camera compositions in Astra](docs/images/observatory.png)

Each cell holds one printable ASCII character and a foreground color on black. The engine traces moving geometry and picks glyphs using coverage, light distribution and edge direction. Windows, terminal and file outputs use the same character data. Even the library animations are stored as character grids and font masks.

## Make a scene your own

- **Scene settings** remember the camera, density, quality, animation and lighting independently. Adjust the cavern’s water and light, or RT-64’s weather and dish tracking, then render a fresh preview.
- **Wallpaper** attaches one live scene behind Explorer’s icons. Choose a monitor, frame cap and power policy. Minimize to the tray and stop it there to reveal your previous background. Windows shell compatibility varies. [Wallpaper options](docs/DESKTOP.md#wallpaper)
- **Export** saves PNG, text, ANSI, replayable grids or video. H.264 can use FFmpeg or Windows Media Foundation. Other movie encodings require a compatible FFmpeg installation. [Export guide](docs/DESKTOP.md#export-and-capture)
- **Import scene** installs a data package and renders its previews. Drag `examples/Resonance.astra` into the window to try the included armillary. [Build a package](docs/PACKAGES.md)
- **Terminal** opens the live engine with **Ctrl+T**. The standalone native CLI also works outside the app. Linux CPU builds support headless rendering and interactive terminals.

## Native commands

From the extracted Windows folder, open PowerShell and try the following.

```powershell
.\Runtime\ascii-render.exe library
.\Runtime\ascii-render.exe views --scene crystal-cavern
.\Runtime\ascii-render.exe desktop --scene crystal-cavern --preset tide --quality fine --fullscreen
.\Runtime\ascii-render.exe views --scene rt64
.\Runtime\ascii-render.exe terminal --scene rt64 --preset winter
.\Runtime\ascii-render.exe render --scene orbital-megastructure --preset exterior --width 1920 --height 1080 --output orbit.png --metadata
.\Runtime\ascii-render.exe replay --input orbit.grid.json --output replay.png
```

Use `.\Astra.exe --list | Out-String` to include imported scenes. [Control the open app](docs/DESKTOP.md#control-a-running-library) or see the [native camera and command guide](docs/TOUR.md).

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
