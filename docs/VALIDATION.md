# Native verification and boundaries

This records the original native renderer runs through 1.1. For the 2.0 release, read [desktop tests and current limits](TESTING.md).

Tests ran on Windows x64 with a GeForce RTX 5060 Ti and i5-11400F, and under Linux in WSL for the CPU path. See [RT-64 measurements](../benchmarks/rt64/README.md), the [original Meridian baseline](../benchmarks/README.md) and the [reproduction commands](BUILD.md).

## Engine checks

| Suite | Verified behavior |
| --- | --- |
| `tests/core.cpp` | 17,134 checks in this build, including transforms, projection, worker errors, rolling timing windows, mesh and BVH behavior, rendering, character masks, ordered captures and shutdown with a write in flight |
| `tests/quality.cpp` | Inverse-square light, color ratios, spot cones, shadow visibility, offscreen mirror target, roughness, finite BSDF, convergence, rejection of invalid history, edge orientation, LOD hysteresis, persistence and governor recovery |
| `tests/meridian.cpp` | Deterministic generation, geometry checks, animation, ring layout, loop and camera path clearance |
| `tests/observatory.cpp` | Construction and scale, pose, 30 paths, atmospheric limits, animation, retained acceleration pages compared with full evaluation, project round trips and framing |
| `tests/import.cpp` | Valid and malformed glTF/GLB, OBJ and ASCII/binary STL fixtures |
| `tests/cli.py` | Settings, overrides, invalid input, UTF-8 paths, forced fallback, recovery, bundled presets and save/reload of a winter scene |
| `tests/gpu.cpp` | CPU versus Vulkan, moving acceleration structures, edited materials, sampling, Meridian cameras, 14 RT-64 studies, circular history at four resolutions and sliced offline dispatches |
| `tests/exports.py` | Plain redirected text, JSON and PNG reconstruction, invalid glyph rejection, safe overwrite, encoded streams, dimensions, duration, periodicity and byte-exact lossless RGB |
| `tests/console.py` | Windows ConPTY, CPU mono and GPU truecolor, scene changes in both directions, paths, resize, pause, overflight, Esc, Ctrl+C, cursor restoration and safe cancellation during encoding, live capture and exact replay |
| `tests/posix.py` | Linux pseudo-terminal, resizing and camera change while paused, scene selection, signals, ANSI color, timing report and termios restoration, live capture and exact replay |
| `tools/live_study.py` | Six matched camera cuts, nine live sampling budgets and a 24-path reference, with luma measured over every font cell |
| `tools/check_clock.py` | Live weather at long simulated offsets, control for a frozen clock, character and ink changes before and after the two time boundaries |
| `tools/check_watch.py` | Timing and memory continuity for a half-hour native window, a ten-minute 4K session with capture, and an accelerated render |
| `tools/check_desktop.py` | Inspector pages, weather edits and undo, saved state, scene reload, in-app export, library round trips, fullscreen, resize and forced fallback, capture during resize before help text and an atlas change |

The Windows release passed all eight CTest suites. Both the CPU-only and AddressSanitizer builds passed all seven applicable suites. The release validation build checked seven SPIR-V modules with `spirv-val --target-env vulkan1.3`, then exercised ray queries with Khronos synchronization validation. The [desktop tests](../benchmarks/rt64/desktop-checks.json) compare presented character surfaces to an independent composition from the same atlas. These checks use hidden native windows.

The exporter tests decoded five-frame samples of H.264 4:2:0, H.264 4:4:4, RGB H.264 and VP9. Eight Meridian frames and 24 RT-64 frames were decoded from RGB lossless H.264. The first decoded frame of each agreed with the source PNG. Each last frame differed from its first. RT-64 used seven warm-up frames from the end of the cycle in this test. Both CPU and Vulkan export passed on Windows.

The Linux CPU build used GNU Make, GCC 14.2, `-Wall -Wextra -Wpedantic -O2 -DNDEBUG` and Python 3.13.5. Core, quality, import, Meridian, RT-64, CLI, non-video exports and PTY tests passed. The last WSL run used `make -j1` on the mounted project directory. FFmpeg was unavailable in that environment. Linux desktop, Linux Vulkan, Linux CMake CI and hosted workflow execution remain unverified.

## Numerical accuracy

The CPU reference test uses a separately seeded 256-spp path-traced reference. Root mean square error of `log1p` luminance was 0.2619113 at 2 samples, 0.1192934 at 16 and 0.06259889 at 64. The adaptive GPU comparison reduced the measured primary workload from 5,898,240 to 2,045,926 in its test fixture. Neither result is a visual quality guarantee for arbitrary assets.

The following per-view comparisons use the same preset, seed and sample settings for both backends. Each covers 6,120 cells. Grazing triangles, hit ordering and floating-point differences can alter a surface choice or tip the closest glyph decision. The test compares with tolerances. It does not require CPU and GPU grids to be identical.

| Meridian view | Differing surface IDs | Relative HDR L1 | Same character |
| --- | ---: | ---: | ---: |
| Inside the Ring | 2 | 0.00196049 | 99.07% |
| The Crossing | 1 | 0.00551817 | 98.71% |
| Axial Abyss | 0 | 0.00010191 | 99.90% |
| Exterior Monument | 0 | 0.00752753 | 99.25% |
| Industrial Flythrough | 0 | 0.00000429 | 100.00% |
| Desktop Loop | 1 | 0.00321607 | 98.68% |

The default path checker returned a minimum sampled clearance of 2.68457 m in Industrial Flythrough. The other five paths reached the 13.6 m search limit without a closer obstruction. This limit is a lower bound. Repeat the clearance check after changing geometry, scale, speed or camera keys.

The [winter results](../benchmarks/rt64/checks.json) record every sampled route, 14 CPU/Vulkan comparisons at 7,644 cells per view, and a temporal test. The tightest sampled camera clearance was 0.69 m. A finite sample cannot rule out every collision. In the radar close lattice, very thin features can fall on opposite sides of adjacent samples. This was the largest difference between backends, with 54 primary surface mismatches. [The original nine images](../benchmarks/rt64/regression.json) were traced again using the release renderer and their original recipes. All nine PNGs were byte-identical to the stored Meridian, Studio, Mirror and Resonance pictures.

## Proving that the scene consists of text

Extract the [gallery](GALLERY.md) and run these examples from its root. Use the full path to `Runtime\ascii-render.exe` from the Windows app download.

### RT-64

1. Open the `gallery/rt64/01-winter-watch.txt` with line wrap off. Every display byte is in the printable ASCII range 32–126. The `gallery/rt64/01-winter-watch.grid.json` also stores the color of each glyph and identifies its font atlas.
2. Run `ascii-render replay --input gallery/rt64/01-winter-watch.grid.json --output reconstructed.png`. No scene geometry is needed for this command.
3. Compare the result with the `gallery/rt64/01-winter-watch.png`. [The replay report](../benchmarks/rt64/checks.json) covers all 24 prints and all four desktop sizes. The verification checks row sizes, character codes, canvas, ink, plain text and PNG bytes. Every stroke uses gray ink apart from the small red obstruction lamps. An H.264 player may introduce additional colors around fine strokes.

Each wallpaper uses 2,880 distinct times sampled at 24 fps, with a separate check at the first excluded instant. All 11,520 wallpaper frames and 2,472 film frames decoded. [Film measurements](../benchmarks/rt64/film-motion.json) separate scene motion from the 17 deliberate cuts. The MP4s are separate deliveries. In the seven wallpaper ANSI files, each color change and every character was compared with an independent reconstruction from the grid. The extra library check generated a 256×80 preview for an isolated third scene and read it back through the same catalogue loader. The archives contain the lossless stills and replay grids.

The two [real-time captures](../benchmarks/rt64/frames/index.json) preserve the exact grids submitted for display. They are included in the package verification alongside the 33 gallery and seven wallpaper images, for 42 replays in all. At 3440×1440 and 3840×2160 the verifier checks image digest, palette, dimensions, alphabet, text and lossless reconstruction.

### Meridian

1. Inspect `gallery/01-inside-the-ring.txt` with wrapping disabled. All scene bytes excluding line endings are in the interval 32–126.
2. The matching `gallery/01-inside-the-ring.grid.json` has row strings, hex foreground colors, dimensions, font weight, atlas signature and pitch. It contains no source image.
3. From the package root, run `ascii-render replay --input gallery/01-inside-the-ring.grid.json --output reconstructed.png`. The atlas signature prevents accidental substitution of a different font raster.
4. Compare that file with `gallery/01-inside-the-ring.png`. The artwork tool checks the PNG bytes. Each of nine gallery frames and all three still wallpapers has a corresponding plain text and grid. The three wallpaper stills also have ANSI exports. The editable [Meridian project](../scenes/meridian.json) reproduced gallery frame 01 with the same 48-spp six-bounce recipe on the tested GPU.

The images were inspected at composition scale, at native resolution and in enlarged glyph crops. The inspection covered the foreground lattice, illuminated bore, industrial passage, oblique exterior, shadowed gaps, material reflections and the uncluttered camera loop. The tour uses six engine exports joined by hard cuts. There are no composited scene graphics. All 1,800 tour frames and all 2,700 wallpaper frames were decoded. Wallpaper endpoint comparisons operate on every packed character and foreground before encoding. The 30-second H.264 files are lossy. [The loop report](../benchmarks/README.md) measures the resulting change.

## Known limits and recovery

- The tested desktop is Windows x64 on one GPU and driver. Hidden-window checks exercise real swapchains and present calls. They cannot validate every physical monitor arrangement, compositor, DPI transition or refresh behavior. GPU device loss stops the job. Retry with `--backend cpu` or relaunch after driver recovery.
- The live path targets readable cells at a deliberate pitch. A terminal's font, ligatures, black level, palette or line spacing may change the look. Resize the terminal, adjust aspect, reduce the grid or use mono for slow consoles. The native window always uses the bundled font.
- The terminal can overlap tracing and output by one frame. A very expensive CPU frame, driver call or encoder shutdown may delay cancellation. High-spp and multi-bounce settings are intended for offline work. Dispatch slicing reduces peak work but cannot guarantee completion under every driver timeout or memory condition.
- Scene instances stream between detail levels with a resident mesh library. There is no disk-paged geometry, general floating origin or full rigid-body simulation. Free navigation can pass through components. ID-based edited projects depend on compatible generator topology. Keep project files and referenced model files together.
- Materials are opaque. The outdoor model integrates a procedural medium and surface weathering. It omits multiple scattering, refraction through glass, physical snow accumulation and fluid simulation. See [Scenes](SCENES.md) for the supported static import subset. The orbital scene’s artificial gravity is a rotation-rate design target.
- Camera, seed, fixed quality and time give deterministic work on a fixed build and device. A different compiler, device, font raster or driver can produce small numerical differences. Use validated grid archives for exact published appearance. Adaptive live rendering follows machine load.
- Native quiet mode is a fullscreen art window. The [Windows app](DESKTOP.md#wallpaper) includes a separate Explorer host for live wallpapers. The optional Lively command was checked in preview and dry-run modes only.
