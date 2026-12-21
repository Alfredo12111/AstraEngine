# RT-64 · Measurement record

Astra 1.1, Windows x64, GeForce RTX 5060 Ti with 16 GB VRAM, driver 617.42, Vulkan 1.4.351, Core i5-11400F, 16 GB host memory. All desktop, console and trace measurements below were made on this workstation. Each linked report records the actual run. The original pacing trials and half-hour test preceded the change to background capture. The two capture trials, 4K ten-minute test and seven desktop integration tests used the updated build. See the [field guide](../../docs/RT64.md), [build and test procedure](../../docs/BUILD.md) and [known limits](../../docs/VALIDATION.md).

## How to read the results

**Presented fps** measures the spacing of completed native window presentations or console writes after eight warm-up frames. Render time is the mean renderer cost reported inside this loop. p95 is the 95th percentile between presentations, including pacing. The hidden desktop tests created real windows and swapchains. They do not determine visible scan-out latency. No other performance run was scheduled alongside these short tests.

**Tier 0** keeps the selected sample budget. Higher tiers lower work under load. A reported final tier describes the end of a window test. Renderer throughput further below is measured without presentation or a frame cap. Device memory is the renderer's allocation counter. It excludes driver caches and unrelated applications. A process working set also includes non-renderer pages and varies with OS memory pressure.

## RT-64 launcher

The [launch file](../../presets/rt64-live.json) requests 12 sample positions per character and four paths per position with the reflection integrator. That choice gives low error on the opening dish, with a 4K p95 device time below 27 ms. At 3440×1440 it sends 5,283,840 primary rays per full-quality frame. The profile targets 30 fps to leave room for presentation and for more expensive camera angles.

The [image study](live-study.json) used six fixed views, nine live settings and one reference per view at 384×120 cells. Each reference used 24 paths per position, six maximum bounces, 24 atmosphere steps and full geometry. We measured absolute differences in the mean luma across each 5×9 font cell in 0–255 units. These comparisons are single-frame cuts without history. Relative to the standard one-path quality setting, the launcher reduced the average error by 35%, from 5.682 to 3.691. It especially reduced the stippling on the bright reflector. Higher path counts helped the steelwork and laboratory. The [five offline timing trials](live-timings.json) measured each candidate at both output sizes using the live crossing, eight warm-up frames and 144 measured frames per resolution.

| Method and paths | Six-view error | Opening view error | 3440-wide fps | 4K fps | 4K p95 device ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Reflection · 4 | 3.691 | 2.856 | 50.77 | 43.06 | 25.40 |
| Reflection · 6 | 3.550 | 2.613 | 37.07 | 29.03 | 36.65 |
| Path · 3 | 3.478 | 3.029 | 46.55 | 38.13 | 28.38 |
| Path · 4 | 3.086 | 2.680 | 37.11 | 29.29 | 37.53 |
| Path · 5 | 2.824 | 2.435 | 30.08 | 24.66 | 44.79 |

The first four windows below ran the profile during the aircraft crossing. The last two checked the orbit and the laboratory. Each presented 181 frames.

| Profile | Grid | Cap | Presented fps | Render ms | p95 interval ms | Final tier |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [1920×1080](desktop-live-1080p.json) | 384×120 | 30 | 30.00 | 8.04 | 35.42 | 0 |
| [2560×1440](desktop-live-1440p.json) | 512×160 | 30 | 29.99 | 13.16 | 35.63 | 0 |
| [3440×1440](desktop-live-ultrawide.json) | 688×160 | 30 | 30.01 | 19.48 | 35.55 | 0 |
| [3840×2160](desktop-live-2160p.json) | 640×216 | 30 | 30.01 | 23.17 | 35.64 | 0 |
| [3440×1440 moving orbit](desktop-live-orbit.json) | 688×160 | 30 | 29.55 | 15.89 | 39.36 | 0 |
| [3440×1440 laboratory](desktop-live-lab.json) | 688×160 | 30 | 29.88 | 15.76 | 38.61 | 0 |

### Live capture during the flyover

These two uncompressed images came from the live presentation loop. The [capture index](frames/index.json) records their dimensions, source profiles and hashes. Both contain 89 distinct printable characters including space. The first has four red cells and the second has ten.

| Session | Frame | Clean PNG | Grid | Characters |
| --- | ---: | --- | --- | --- |
| Four paths per position | 75 | [3440×1440](frames/live-capture.png) | [688×160](frames/live-capture.grid.json) | [Text](frames/live-capture.txt) |
| Quiet wallpaper | 6,049 | [3840×2160](frames/watch-frame.png) | [640×216](frames/watch-frame.grid.json) | [Text](frames/watch-frame.txt) |

The [control run](desktop-capture-control.json) and [live capture](desktop-capture-live.json) both opened the 3440×1440 camera at second 33 for 181 frames. The second run copied frame 75 and wrote its 5,313,605-byte PNG, grid and text while the flight continued. The replayed PNG was byte-identical. Playback averaged 29.97 fps without capture and 30.01 fps with it. The corresponding p95 frame intervals were 34.38 and 34.87 ms. The longest measured interval with capture was 35.41 ms. The small difference in average rates is within ordinary pacing variation.

The earlier synchronous path showed an 823 ms interval during a 30-frame diagnostic run that wrote the image on its final frame. A separate 301-frame run of that build without saving averaged 28.06 fps and ended at adaptive tier 1. Background load and adaptive choices can change these measurements. The launch profile targets 30 fps. The capture worker changes output timing and leaves the renderer's sampling and character selection intact.

## Other window profiles

The first four runs explicitly request `--quality quality --fps 60` during the crossing. One additional 4K run disables automatic quality changes. The 4K quiet run uses the watch preset and the CPU preview uses the performance profile with a larger character pitch. A [deliberately invalid adapter](desktop-auto-recovery.json) selected CPU tracing and the OpenGL presenter.

| Profile | Grid | Cap | Presented fps | Render ms | p95 interval ms | Final tier |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [1920×1080](desktop-1080p.json) | 384×120 | 60 | 60.03 | 3.87 | 19.08 | 0 |
| [2560×1440](desktop-1440p.json) | 512×160 | 60 | 59.21 | 5.61 | 18.57 | 0 |
| [3440×1440](desktop-ultrawide.json) | 688×160 | 60 | 59.95 | 6.96 | 18.46 | 0 |
| [3840×2160](desktop-2160p.json) | 640×216 | 60 | 59.99 | 7.87 | 18.18 | 0 |
| [3840×2160 fixed](desktop-2160p-fixed.json) | 640×216 | 60 | 60.00 | 8.25 | 18.70 | 0 |
| [4K quiet watch](desktop-quiet.json) | 640×216 | 18 | 18.00 | 12.62 | 58.54 | 0 |
| [1280×720 CPU / GL](desktop-cpu-preview.json) | 142×45 | 30 | 29.72 | 21.03 | 38.55 | 3 |

## Windows terminal

Each run writes 99 frames through a Windows pseudoconsole at the actual dimensions shown. The measurements include ANSI generation and output. A terminal emulator's visible redraw can impose a separate limit. In the 210×72 run the median interval was 33.28 ms. One interval reached 130.24 ms. The high-detail launcher uses two paths per position and a 30 fps cap. For a slow CPU or PTY use `--quality compact --mono` and a smaller window.

| Profile | Grid | Cap | Presented fps | Render ms | p95 interval ms | Final tier |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [Compact GPU · truecolor](conpty-vulkan-140.json) | 140×50 | 30 | 30.00 | 1.41 | 35.32 | 0 |
| [Compact GPU · truecolor](conpty-vulkan-160.json) | 160×60 | 30 | 29.98 | 1.23 | 35.10 | 0 |
| [RT-64 Terminal · GPU](conpty-vulkan-210.json) | 210×72 | 30 | 28.78 | 2.52 | 36.70 | 0 |
| [Compact CPU · mono](conpty-cpu-140.json) | 140×50 | 30 | 28.22 | 30.43 | 43.45 | 3 |
| [Compact CPU · truecolor](conpty-cpu-160.json) | 160×60 | 30 | 21.17 | 43.01 | 65.00 | 3 |

The interactive tests also resized a paused view, crossed from Meridian into RT-64 and back, changed cameras, toggled lamps and selected the flyover. They checked cursor visibility, alternate-screen restoration, cancellation of a running encoder and preservation of the existing output file. Linux PTY tests ran separately under WSL.

## Long runs

The [half-hour native window](desktop-quiet-30min.json) presented 32,401 frames in 1,801.39 seconds at 3440×1440. It used the live watch configuration and an 18 fps cap. Across 32,393 measured intervals it averaged **17.99 fps**, with a median interval of 55.68 ms, a p95 of 59.30 ms and a maximum of 192.15 ms. The renderer averaged 10.68 ms, with a p95 of 13.43 ms. The first and last swapchain readbacks matched the font atlas in every channel.

The [checkpoint report](watch-checks.json) keeps the two windows and the accelerated run separate. All 61 ultrawide checkpoints reported tier 0 and 345,131,184 renderer bytes (329.1 MiB). Block rates ranged from 17.88 to 18.03 fps. The whole process peaked at 471.9 MiB of resident memory. Samples after the first two minutes ranged from 83.0 to 357.3 MiB, with a median of 85.1 MiB. This run shared the workstation with a source build and CPU tests for part of its duration. It measures continuity under that load. It cannot establish power consumption, visible scan-out or foreground occlusion behavior.

The [ten-minute 4K window](desktop-capture-4k.json) ran with the background writer enabled. It presented 10,801 frames in 600.63 seconds at **17.99 fps**, with a p95 interval of 56.82 ms and a maximum interval of 138.93 ms. The renderer averaged 12.15 ms. All 21 checkpoints were at tier 0 and reported 391,651,504 renderer bytes (373.5 MiB). The process peak was 494.2 MiB. Both readbacks matched the atlas. The [second crossing](frames/watch-frame.png) at frame 6,049 replayed exactly from all 138,240 cells including ten red lamp cells.

The [accelerated renderer run](gpu-soak.json) covered 32,400 measured frames at 1920×1080, corresponding to 30 minutes on the watch clock. It took 139.995 seconds without a presentation surface. All 32,400 frames were tier 0. All 60 checkpoints reported exactly 239,403,184 renderer bytes (228.3 MiB). The process working set ranged from 366.5 to 447.9 MiB at those checkpoints. Each block of 540 frames completed at 198.04–247.69 fps.

### Weather over long sessions

The [CPU](clock-cpu.json) and [Vulkan](clock-vulkan.json) checks each rendered 20 independent 192×60 cuts without history. The camera, trees, lamp switches, tracking and traffic were held still. Over 450 simulated seconds the cloud, fog, steam and snow changed 4,390 glyphs on the CPU and 4,378 on the GPU. Across the boundaries at 900 and 1,800 seconds, the mean absolute change in foreground value stayed between 3.45 and 3.79 on a 0–255 scale for each 1/16-second step.

Eight of nine repeated phases matched exactly within each backend, including the one-day and one-week offsets. At 900 versus 2,700 seconds the wrapped weather clock visits opposite signed representations of half a turn. Two of 11,520 glyphs changed on each backend. The mean absolute ink difference was below 0.005. These are simulated time offsets. The half-hour run above measures actual elapsed time.

## Render throughput

These are offscreen renderer results. The loop permits up to three GPU submissions in flight. Completion spacing and single-image latency are separate values. At 1440p the mean completion interval was 4.71 ms and mean submission-to-completion latency was 13.37 ms. The mean time on the device was 4.64 ms, including 3.15 ms of lighting. The grid was copied back in 0.07 ms on average. The [uncached run](gpu-cold.json) took 1,352 ms to create pipelines. The [normal 1440p run](gpu-1440p.json) took 5.7 ms for that step. Scene generation and renderer startup are excluded from throughput.

| Workload | Grid | Frames | Rendered fps | p95 completion ms | GPU MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| [Quality 1080p](gpu-1080p.json) | 384×120 | 480 | 339.95 | 4.10 | 228.3 |
| [Quality 1440p](gpu-1440p.json) | 512×160 | 480 | 212.20 | 6.02 | 284.8 |
| [Quality 3440×1440](gpu-ultrawide.json) | 688×160 | 480 | 169.18 | 7.68 | 329.1 |
| [Quality 4K](gpu-2160p.json) | 640×216 | 480 | 135.47 | 9.52 | 373.5 |
| [Quiet watch 4K](gpu-wallpaper.json) | 640×216 | 360 | 86.12 | 13.44 | 373.5 |
| [Fine 1440p](gpu-fine.json) | 512×160 | 240 | 99.25 | 11.74 | 284.8 |
| [Print 1080p, 24 paths](gpu-ultra.json) | 384×120 | 30 | 11.71 | 88.30 | 228.3 |
| [Approach](gpu-approach.json) | 512×160 | 240 | 245.23 | 5.53 | 284.8 |
| [Orbit](gpu-assembly.json) | 512×160 | 360 | 209.58 | 6.77 | 284.8 |
| [Duga ascent](gpu-curtain.json) | 512×160 | 240 | 237.22 | 5.49 | 284.8 |
| [Diagnostic, snow](gpu-quiet-snow.json) | 384×120 | 180 | 198.12 | 6.68 | 247.3 |
| [Diagnostic, flyover](gpu-passage.json) | 384×120 | 180 | 201.36 | 6.38 | 247.3 |
| [GPU compact](gpu-terminal.json) | 140×50 | 420 | 1800.32 | 0.78 | 160.8 |
| [CPU compact](cpu-terminal.json) | 140×50 | 120 | 21.63 | 59.44 | — |
| [CPU compact](cpu-large-terminal.json) | 160×60 | 90 | 16.95 | 66.58 | — |
| [CPU adaptive](cpu-preview.json) | 142×45 | 100 | 28.45 | 50.05 | — |

The source scene contains **1,441,937 unique triangles and 24,731 instances** including twelve obstruction lenses. The last 3440-wide quality frame represented 14,143,927 triangles. The full-detail print test represented 503,448,664. These totals include repeated meshes, so they describe an expanded scene. Compacted bottom-level acceleration structures used 35.54 MiB of an 85.70 MiB pre-compaction footprint. Tracing cost depends on the rays and their paths through that structure.

## Frame integrity and scene changes

The [seven hidden desktop cases](desktop-checks.json) produced 182 surface readbacks. Vulkan reported zero unequal channels. OpenGL reported zero maximum channel difference and zero ink outside the glyph masks. The native inspector opened, changed weather, exercised undo and redo, restored the viewport from 3440×1440 fullscreen, replayed an exported 3840×2160 image, encoded a 12-frame loop and returned to the live view. Each inspector run also captured frame three at 1043×587 after a resize, excluded help text and passed the replay check after the atlas changed. The library cases made 60 transitions in all, including a synchronized 12-transition Vulkan check and a 40-transition run.

The [separate stress test](library-stress.json) alternated scenes 100 times in one process and checked all 202 presented frames. After the initial resize, each return to RT-64 accounted for 188.0 MiB of renderer allocations. Each return to Meridian accounted for 33.4 MiB. The process working set peaked at 777.1 MiB. Its median on RT-64 visits 21–30 was 760.4 MiB and on the last ten visits it was 742.3 MiB. The renderer counters are repeatable across those visits. The OS working set rises during warm-up and varies thereafter. This finite test cannot establish a bound for all session lengths.

The [new traces of nine original views](regression.json) matched their stored PNG bytes. This includes all six Meridian studies and the Studio, Mirror and Resonance fixtures. The [full test record](../../docs/VALIDATION.md) identifies the CPU, GPU, sanitizer, file integrity and compatibility checks.

## CPU and GPU comparison

The [paired runs](checks.json) compare 7,644 cells at a time, using the same view, time and sampling choices. A thin wire or a grazing tangent can select a different first surface on the two backends. Glyphs are discrete, so small lighting errors can change a nearest match. The tests use tolerances for this comparison. Within a fixed device run, undo restored all 46,080 cells exactly.

| Camera | Different first surface | Relative HDR L1 | Same character |
| --- | ---: | ---: | ---: |
| `winter` | 30 | 0.001281 | 98.40% |
| `trellis` | 6 | 0.000528 | 99.23% |
| `receiver` | 1 | 0.000017 | 99.93% |
| `motherland` | 18 | 0.001720 | 98.08% |
| `portrait` | 3 | 0.000787 | 99.32% |
| `reserve` | 40 | 0.001195 | 98.04% |
| `duga` | 54 | 0.004209 | 94.61% |
| `formation` | 0 | 0.000049 | 99.92% |
| `turboprop` | 0 | 0.000948 | 98.93% |
| `patrol` | 3 | 0.000455 | 99.31% |
| `overlook` | 7 | 0.001303 | 97.88% |
| `motorpool` | 10 | 0.000385 | 99.76% |
| `laboratory` | 5 | 0.000078 | 99.95% |
| `trunnion` | 11 | 0.000424 | 99.50% |

A quiet-frame comparison with independent sampling changed 8.08% of glyphs. Stabilization reduced that to 1.99%, with 1.81% changing in the upper sky. During passage 2.84% changed overall. These rates include actual weather and movement. The route check sampled 30 paths. The smallest reported clearance bound was 0.69 m on the road. Off-route movement is unconstrained.

## Prints and moving images

The [gallery](../../docs/GALLERY.md) contains 24 stills. They and four wallpaper prints were reconstructed from the grid and bundled font. [All 28 comparisons](checks.json) matched the PNG bytes. In the opening print, 19 of 327,680 cells used red ink, and the grid used 89 distinct printable characters including space. A cell has one ink color and a black background. The scope of that color guarantee is the uncompressed renderer output.

[Winter watch](film.json) runs 103 seconds at 24 fps. [Decoding all 2,472 frames](film-motion.json) checked timing, scene cuts and motion inside each of the 18 shots. Each wallpaper delivered 2,880 silent frames at 24 fps. Before encoding, every glyph and RGB value at time 120 s was compared to time 0 after the same circular history. The repeated endpoint is excluded. The H.264 files use lossy 4:2:0 compression.

| Resolution | Cells checked at wrap | First frame SSIM | PSNR dB | Median step | Last to first | Encode s |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [1920×1080](rt64-1080p-movie.json) | 46,080 | 0.999484 | 45.22 | 0.529 | 0.886 | 73.0 |
| [2560×1440](rt64-1440p-movie.json) | 81,920 | 0.999524 | 45.77 | 0.437 | 0.730 | 130.6 |
| [3440×1440](rt64-ultrawide-movie.json) | 110,080 | 0.999457 | 45.78 | 0.466 | 0.678 | 175.8 |
| [3840×2160](rt64-2160p-movie.json) | 138,240 | 0.999531 | 45.78 | 0.367 | 0.629 | 273.7 |

Step values are mean absolute differences on an 8-bit luma plane at 160×90 or 215×90 for the wide loop. They measure change between adjacent decoded frames. Snow, moving geometry and the encoder's keyframe can make the last-to-first step larger than the typical step. PSNR and SSIM compare the decoded first image with the source frame. The encode column is the elapsed export measurement and may include pipeline overlap.
