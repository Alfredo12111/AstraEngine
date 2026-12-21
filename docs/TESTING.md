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
$install = "dist/Astra-2.1.0-Windows-x64"
python tools/verify_install.py $install --gallery dist/Astra-2.1.0-Gallery --vulkan
.\tools\test_application.ps1 -Installation $install -WithWallpaper -IdleSeconds 15
```

Omit the gallery argument if only the app is installed. The [build guide](BUILD.md#reproduce-diagnostics) covers validation layers, headless Linux tests and desktop GPU comparisons.

## What the tests cover

- All 60 camera plates decode to 384 × 120 printable cells. The three eight-second animations open on the exact poster and change over time.
- Profiles persist independently. Malformed files are isolated and reset. The archive and folder import tests cover an additional scene, duplicate imports, changed and missing assets, incompatible manifests, unsafe paths, executable extensions, cancellation, protected built-ins and removal.
- Offscreen windows exercise the camera sheet, artwork inspection, scene options, wallpaper, export and preferences at multiple sizes. The workflow test renders a still preview and compares it with the saved image, drives the live transport and opens and removes the sample scene.
- Live runs cover camera changes, pause/resume, fullscreen, capture, close, restart, switching, child failure, the console, export cancellation and the Explorer host.
- The native desktop suite compares the presented image with the font atlas and tests both presentation paths. A complete validation pass uses `python tools/check_desktop.py --extended --validation --overwrite` after building the [validation tools](BUILD.md).

## Cavern checks

The `cavern` CTest target checks optical reciprocity, total internal reflection, dispersion, optical depth, wave normals, caustic motion, droplet travel and animation closure. It checks the full route at all three geometry settings. `gpu` compares diagnostic buffers and character grids on both backends, including after replacing and restoring a glass material. The CLI suite saves and reopens a scene at a nonzero instant and requires identical PNG and grid replay output. The [Selenite guide](CAVERN.md#measurements-on-the-target-gpu) describes the runs in the [performance report](../benchmarks/crystal-cavern/performance.json).

On Windows, CPU and GPU rays hit the same primary surfaces in all 61,440 cells across twelve 128 × 40 cavern test frames. At least 99.27% of the CPU and GPU characters agreed in each frame. The Vulkan run used synchronization validation. The 1920 × 1080 quality references for Meridian and RT-64 at 18 seconds, including PNG, text and RGB grids, matched the 2.0 build byte for byte.

- The 4K lake, 3440 × 1440 spring, 2560 × 1440 flooded gallery, 1920 × 1080 crystal forest and 1373 × 793 chasm PNGs all replayed byte for byte. The raw terminal check emitted exactly 65 rows of 194 printable ASCII characters.
- All 24 new camera plates are distinct. The opening motion preview contains 120 different printable grids. The [18-shot film](../benchmarks/crystal-cavern/film.json) decoded to 2,712 distinct frames. The [motion log](../benchmarks/crystal-cavern/film-motion.json) separates camera cuts from changes inside each shot.
- The 190-second **A Slow Crossing** export at 1080p and 24 fps contained 4,560 distinct decoded frames. Before encoding, the periodic endpoint matched the opening glyphs and RGB values in all 46,080 cells. H.264 is lossy. Its decoded frames can differ slightly from the original ASCII raster.
- Eight [native viewer scenarios](../benchmarks/crystal-cavern/desktop-checks.json) checked 208 frames against the glyph atlas. The Vulkan swapchain and the OpenGL backbuffer both matched exactly. Tests included resizing, fullscreen changes, live capture, switching between built-in scenes and editing the environment.

The Windows Media Foundation test encoded and independently decoded twelve-frame cavern clips at 480 × 270, 1920 × 1080, 3440 × 1440 and 3840 × 2160. It checked dimensions, frame count, duration, loop closure and the first frame against the renderer. The average sampled absolute RGB channel error in the HD, ultrawide and 4K clips ranged from 4.81 to 5.10 on a 0–255 scale.

### Camera path and frame pacing

The [full flight](../benchmarks/crystal-cavern/journey.json) covered the four-minute **From Shore to Falls** route in 7,200 measured frames. It used a 1920 × 1080 output and the Fine preset at 30 simulation steps per second. Uncapped headless throughput averaged 71.2 fps. The 60 consecutive blocks of 120 frames ranged from 57.1 to 88.6 fps. Tracked Vulkan memory stayed at 381,496,320 bytes at all 60 checkpoints.

```powershell
.\launch.ps1 benchmark --scene crystal-cavern --preset passage --time 0 --fps 30 --width 1920 --height 1080 --quality fine --backend vulkan --frames 7200 --report journey.json
```

The [presentation runs](../benchmarks/crystal-cavern/presentation.json) measured a hidden Vulkan window with adaptive sampling. Each row includes about twelve seconds of frames after eight warm-up frames. The interval includes scheduling and pacing. The 4K run used the wallpaper settings in this same window. Explorer attachment and removal are tested separately. On a visible desktop, compositor load and power limits can affect the results.

| View | Output | Quality | Cap | Presented fps | 95th percentile interval | Tier changes |
| --- | ---: | --- | ---: | ---: | ---: | ---: |
| `passage` | 1920 × 1080 | fine | 30 | 30.00 | 37.05 ms | 1 |
| `forest` | 1920 × 1080 | fine | 60 | 60.00 | 17.65 ms | 1 |
| `passage` | 3440 × 1440 | fine | 30 | 30.02 | 37.17 ms | 2 |
| `wallpaper` | 3840 × 2160 | wallpaper | 24 | 24.00 | 43.17 ms | 1 |

The [sampling study](../benchmarks/crystal-cavern/adaptive.json) used separate runs with diagnostic readback. In the forest at 1080p and a 14 ms target, the initial controller switched between 36 and six primary rays per character. The revised controller retained all twelve locations within a character, reducing the paths per location from three to two. It changed tiers once in 728 frames. The share of active cell pairs changing character fell from 1.40% to 0.34%. The share of cells using temporal history rose from 98.21% to 99.86%. These metrics include animated highlights and water. The improvement was largest in the stationary forest. The moving 1080p passage showed slightly more glyph changes in the second run.

### Viewer lifetime and scene switching

Inside one native viewer, [100 consecutive transitions](../benchmarks/crystal-cavern/library-stress.json) across all three environments produced 202 exact atlas comparisons. The renderer allocated the same number of bytes on every return to a scene after the initial resize. The process working set varied as scenes loaded and reached a high of 1.05 GiB. Repeat this run with `python tools/check_desktop.py --stress-library --validation --report-dir out/studio/stress`.

A Windows 2.1 development build completed [60 launches](../benchmarks/crystal-cavern/cycles.json) in a single test host, alternating between the three environments. Median times to the first frame were 639 ms for Meridian, 1,139 ms for RT-64 and 2,485 ms for Selenite. The host retained 342 handles at every tenth closure after garbage collection. In three separate tests, Windows closed the child renderer when its owning process exited unexpectedly.

Five-minute hidden viewer runs used 1600 × 900 windows capped at 18 fps. The tracked renderer allocations held steady across eleven checkpoints per environment. Other tests were running at the same time. These runs check resource lifetime under load. The visible desktop and the wallpaper activity policy can change the presentation rate.

| Environment | Frames | Presented fps | Tracked device bytes |
| --- | ---: | ---: | ---: |
| [Meridian](../benchmarks/crystal-cavern/soak-orbital-megastructure.json) | 5,401 | 18.00 | 45,248,480 |
| [RT-64](../benchmarks/crystal-cavern/soak-rt64.json) | 5,401 | 18.00 | 216,144,608 |
| [Selenite](../benchmarks/crystal-cavern/soak-crystal-cavern.json) | 5,398 | 17.99 | 358,236,160 |

### Moving camera review

The geometry suite checks 385 positions on each moving route at each of the three detail levels. A second pass rendered 678 ultrawide frames at one-second intervals, including both endpoints, using 344 × 80 characters. All frames in each route were distinct. A visual review of 48 frames covered the largest brightness changes, the brightest and darkest frames and the journey endpoints. To reproduce the river pass, use the command below. For the other routes use `passage` with 241 frames, `drift` with 150 or `tide` with 191.

```powershell
.\launch.ps1 preview --backend vulkan --scene crystal-cavern --preset race --width 1720 --height 720 --glyph-width 5 --glyph-height 9 --quality fine --fps 1 --frames 96 --output rapids.acells
```

### Check each control

```powershell
python tools/check_cavern.py --report out/controls.json
python tools/check_cavern.py --backend cpu --report out/controls-cpu.json
```

Each camera renders twice at the same instant. Both grids must match before changing a parameter. The test then varies one control at a time and compares visible cells against that baseline. A change must affect the glyph or move at least one foreground channel by eight or more levels. Ink changes on two blank cells do not count. The [GPU results](../benchmarks/crystal-cavern/controls.json) and [CPU results](../benchmarks/crystal-cavern/controls-cpu.json) cover the 13 water, crystal and atmosphere controls on six cameras. These are response checks. They do not grade the artwork.

## Archived 2.0 measurements on the development machine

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
