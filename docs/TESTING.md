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
- Profiles persist independently. Malformed files are isolated and reset. The archive and folder import tests cover a third scene, duplicate imports, changed and missing assets, incompatible manifests, unsafe paths, executable extensions, cancellation, protected built-ins and removal.
- Offscreen windows exercise the camera sheet, artwork inspection, scene options, wallpaper, export and preferences at multiple sizes. The workflow test renders a still preview and compares it with the saved image, drives the live transport and opens and removes the sample scene.
- Live runs cover camera changes, pause/resume, fullscreen, capture, close, restart, switching, child failure, the console, export cancellation and the Explorer host.
- The native desktop suite compares the presented image with the font atlas and tests both presentation paths. A complete validation pass uses `python tools/check_desktop.py --extended --validation --overwrite` after building the [validation tools](BUILD.md).

## Measurements on the development machine

These runs used the 2.0 scene controller and a GeForce RTX 5060 Ti. The long runs used hidden, paced Vulkan **viewers** at 1600 × 900 with an 18 fps cap. Other builds and tests ran on this machine during the measurements. These figures describe stability under load. They do not measure the maximum frame rate or power consumption of the wallpaper.

| View | Frames in 15 minutes | Mean display rate | Median render | Tracked renderer allocation |
| --- | ---: | ---: | ---: | ---: |
| [Meridian](../benchmarks/studio/soak-orbital-megastructure.json) | 16,198 | 18.00 fps | 2.85 ms | 45,246,896 bytes |
| [RT-64](../benchmarks/studio/soak-rt64.json) | 16,189 | 17.99 fps | 8.76 ms | 216,143,024 bytes |

Both allocations remained constant after warm-up across the 31-point recordings. The tracked bytes cover the renderer's own allocations. They exclude the Windows compositor, driver caches and other applications.

- In [60 alternating starts](../benchmarks/studio/cycles.json), every renderer exited before the next one started. The middle first-frame time was 1.16 seconds. Every tenth close, the test forced managed finalization and measured 340, 342, 342, 342, 347 and 347 retained handles in the test harness. The separate owner-exit test also closed the renderer.
- The minimized, self-contained Windows app with no live scene showed 103–118 MiB of private memory and no measurable process CPU time across two 15-second idle intervals. These are process observations on one system.
- [Seven native presentation scenarios](../benchmarks/studio/desktop-checks.json) made 182 comparisons against the glyph atlas. For both built-in scenes, the 1920 × 1080 Vulkan quality frame at 18 seconds, its text and its RGB grid matched the pre-library references byte for byte.
- At 3440 × 1440, Explorer accepted each live wallpaper as a layered child under the icon view. Tests changed scenes, restarted the renderer, closed and reopened the app, checked opt-in camera restoration and checked that a stopped wallpaper stayed off.
- Replaying the gallery reproduced all 42 PNGs exactly and verified seven ANSI streams. Windows H.264 produced decodable 12-frame clips at 432 × 252, 480 × 270, 1920 × 1080, 3440 × 1440 and 3840 × 2160. The first-frame mean absolute channel differences were 1.56–3.25 on a 0–255 scale for the sampled pixels. These are short codec checks, independent of the longer [native movie trials](../benchmarks/rt64/README.md).

## Scope

Windows x64 with an RTX 5060 Ti and an i5-11400F was the physical test setup. The app is unsigned. Windows may prompt on a new download. The native CPU fallback is slower, particularly on the outdoor scene. Explorer's window hierarchy can vary by build. One selected monitor can play a live wallpaper at a time. The policy tests model sleep, coverage, idle and battery states. Physical hot-plug, suspend/resume, multiple monitors, driver loss and every Windows shell version have not been exercised. A failed host can be replaced by a PNG or movie export. No long-duration hardware test proves unlimited uptime.
