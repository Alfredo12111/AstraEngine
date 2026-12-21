# Testing the desktop library

The [native test notes](VALIDATION.md) cover rendering and the original image studies. The Windows checks below add application behavior, package handling and the interaction between the desktop library and the renderer.

## Reproduce the checks

From PowerShell in a source checkout, close any other Astra library first. Use a Windows desktop session with Explorer, a supported GPU and the .NET 10 SDK. The first command stages the native dependencies and the desktop runtime, builds the app and tests, and runs the native and offscreen library suites.

```powershell
.\build.ps1 -Preset release -Publish -Jobs 3
$tests = ".build/check/Astra.Tests.dll"
$engine = ".build/release"
dotnet $tests $engine out/studio/ui --data --ui --workflow
dotnet $tests $engine out/studio/live --live --export --terminal --wallpaper
dotnet $tests $engine out/studio/cycles --cycles 60 --orphan
dotnet $tests $engine out/studio/long --soak 900
python tests/windows_video.py .build/release/ascii-render.exe --hd
```

Use a fresh output directory per run. Test profiles are separate from the personal library. The wallpaper check briefly attaches a real window behind Explorer icons, then removes it. The orphan check terminates its own helper process and verifies the associated renderer exits. The soak duration is in seconds **per environment**. The video comparison requires FFmpeg and ffprobe as test instruments. The Windows encoder is exercised with FFmpeg absent from the encoding process's search path.

After [packaging and extracting](BUILD.md#packaging), check the actual download from an unrelated working directory and run the single-instance test.

```powershell
$install = "dist/Astra-2.0.0-Windows-x64"
python tools/verify_install.py $install --vulkan --gallery dist/Astra-2.0.0-Gallery
.\tools\test_application.ps1 -Installation $install -WithWallpaper -IdleSeconds 15
```

Omit the gallery argument if only the app is installed. The [build guide](BUILD.md#reproduce-diagnostics) covers validation layers, headless Linux tests and desktop GPU comparisons.

## What the tests cover

- All 36 camera plates decode to 384 × 120 printable cells. Both eight-second animations open on the exact poster and change over time.
- Profiles persist independently. Malformed files are isolated and reset. Package cases include a third scene, duplicate imports, changed assets, unsafe paths, executable extensions, protected built-ins and removal.
- Offscreen windows exercise the camera sheet, artwork inspection, scene options, wallpaper, export and preferences at multiple sizes. The workflow test renders a still preview and compares it with the saved image, drives the live transport and opens and removes the sample scene.
- Live runs cover camera changes, pause/resume, fullscreen, capture, close, restart, switching, child failure, the console, export cancellation and the Explorer host.
- The native desktop suite compares the presented image with the font atlas and tests both presentation paths. A complete validation pass uses `python tools/check_desktop.py --extended --validation --overwrite` after building the [validation tools](BUILD.md).

## Scope

Windows x64 with an RTX 5060 Ti and an i5-11400F was the physical test setup. The app is unsigned. Windows may prompt on a new download. The native CPU fallback is slower, particularly on the outdoor scene. Explorer's window hierarchy can vary by build. One selected monitor can play a live wallpaper at a time. The policy tests model sleep, coverage, idle and battery states. Physical hot-plug, suspend/resume, multiple monitors, driver loss and every Windows shell version have not been exercised. A failed host can be replaced by a PNG or movie export. No long-duration hardware test proves unlimited uptime.
