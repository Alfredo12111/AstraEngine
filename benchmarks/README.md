# Meridian measurements · Astra 1.0

For Selenite, see the [2.1 test results](../docs/TESTING.md#cavern-checks), [renderer measurements](crystal-cavern/performance.json) and [reproduction guide](../docs/CAVERN.md#measurements-on-the-target-gpu).

For the second environment and the 1.1 regression results, see [RT-64 performance and validation](rt64/README.md). The figures below are retained from the original release.

All measurements here are from this workstation. Windows x64, Core i5-11400F (six physical cores), 16 GB RAM, GeForce RTX 5060 Ti 16 GB, Vulkan 1.4.351, NVIDIA driver 617.42. Release MSVC 19.34.31937, C++20, `/O2 /Ob2 /DNDEBUG /MT`, SSE2 CPU traversal, six workers by default, glslang 15.1.0 with Vulkan 1.3 target. The JSON files linked in each row are the underlying reports. Hardware, competing desktop load, terminal host, power state and caches all affect the result.

## Native window presentation

Hidden, finite native windows used a real swapchain. The interval is between successful application presentations. It includes scheduling delays and the frame cap. The first eight frames warm up the test and are excluded. First-presentation timing begins when the session is ready. A visible compositor, actual monitor refresh or remote desktop can change perceived pacing.

| Case | Pixels | Cells | Frames | Cap | Presented fps | Render mean ms | Interval median ms | Interval p95 ms | Last tier |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [desktop-quality](desktop-quality.json) | 2560×1440 | 320×102 | 121 | 30 | 30.00 | 2.11 | 33.28 | 34.19 | 0 |
| [desktop-performance](desktop-performance.json) | 2560×1440 | 256×80 | 241 | 60 | 59.81 | 1.40 | 16.62 | 18.06 | 0 |
| [desktop-quiet](desktop-quiet.json) | 3840×2160 | 384×120 | 65 | 16 | 16.00 | 1.35 | 62.54 | 63.47 | 0 |
| [desktop-cpu-preview](desktop-cpu-preview.json) | 1280×720 | 142×45 | 91 | 30 | 29.88 | 10.86 | 33.28 | 41.48 | 2 |
| [desktop-auto-recovery](desktop-auto-recovery.json) | 968×540 | 138×45 | 20 | 30 | 30.02 | 3.77 | 33.28 | 39.34 | 3 |

The first three use Vulkan. Performance uses `presets/performance.json`. Quiet uses `presets/desktop-quiet.json`. CPU preview uses OpenGL with performance settings, 9×16 glyphs and adaptive quality. Auto recovery deliberately requests nonexistent adapter 32 in the small Studio scene. It tests recovery and resize, so it is unsuitable as a Meridian performance comparison.

## Actual terminal output

Finite Windows pseudoconsoles, 99 frames, 8 warm-up frames, compact quality, adaptive on, height/width 1.9, Inside the Ring, 30 fps cap. Measured until a console write is accepted. The consumer drains the stream. This does not measure the time a particular terminal emulator takes to paint text on glass.

| Case | Cells | Foreground | Accepted fps | Render mean ms | Write mean ms | Interval p95 ms | Last tier |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| [conpty-vulkan-140](conpty-vulkan-140.json) | 140×50 | truecolor | 29.99 | 0.78 | 2.91 | 34.91 | 0 |
| [conpty-cpu-140](conpty-cpu-140.json) | 140×50 | mono | 29.97 | 16.62 | 0.21 | 39.77 | 0 |
| [conpty-vulkan-160](conpty-vulkan-160.json) | 160×60 | truecolor | 29.98 | 0.87 | 3.88 | 34.98 | 0 |
| [conpty-cpu-160](conpty-cpu-160.json) | 160×60 | truecolor | 30.01 | 19.16 | 3.49 | 36.19 | 0 |

## Uncapped renderer throughput

The benchmark runs without a visible window, terminal writes, font raster of the final image or video encoder. GPU timing includes producing and reading the compact cells. Up to three submissions can overlap. Completion rate and the latency of an individual request describe different quantities. The camera advances at the configured simulation rate, independent of wall-clock speed. Each case uses a new process and excludes eight warm-up frames.

| Report | Cells | Frames | Render fps | Mean ms | Median ms | p95 ms | Rays/frame | Primary hits |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [gpu-terminal](gpu-terminal.json) | 140×50 | 600 | 1994.92 | 0.501 | 0.420 | 0.714 | 61,205 | 92.8% |
| [gpu-performance](gpu-performance.json) | 256×80 | 600 | 1855.65 | 0.539 | 0.445 | 0.781 | 172,599 | 89.8% |
| [gpu-quality](gpu-quality.json) | 320×102 | 480 | 956.96 | 1.045 | 0.861 | 1.559 | 1,535,428 | 90.0% |
| [gpu-fine](gpu-fine.json) | 320×102 | 300 | 450.23 | 2.221 | 1.860 | 5.072 | 4,571,802 | 89.7% |
| [gpu-wallpaper](gpu-wallpaper.json) | 384×127 | 360 | 378.69 | 2.641 | 2.244 | 5.956 | 4,584,228 | 89.9% |
| [gpu-ultra](gpu-ultra.json) | 384×127 | 35 | 13.44 | 74.410 | 74.613 | 76.224 | 99,045,194 | 89.9% |
| [gpu-industrial](gpu-industrial.json) | 320×102 | 240 | 1160.45 | 0.862 | 0.811 | 1.178 | 1,310,563 | 98.4% |
| [gpu-max](gpu-max.json) | 320×102 | 120 | 885.60 | 1.129 | 1.065 | 1.509 | 1,519,048 | 89.4% |
| [gpu-studio](gpu-studio.json) | 274×90 | 180 | 3994.77 | 0.250 | 0.232 | 0.377 | 877,532 | 100.0% |
| [gpu-resonance](gpu-resonance.json) | 274×90 | 180 | 4844.43 | 0.206 | 0.193 | 0.298 | 443,507 | 14.6% |
| [cpu-terminal](cpu-terminal.json) | 140×50 | 120 | 71.30 | 14.025 | 13.678 | 17.423 | 60,610 | 92.3% |
| [cpu-large-terminal](cpu-large-terminal.json) | 160×60 | 90 | 47.93 | 20.862 | 20.394 | 27.053 | 83,430 | 92.4% |
| [cpu-preview](cpu-preview.json) | 142×45 | 100 | 76.28 | 13.109 | 12.990 | 14.575 | 53,860 | 89.9% |
| [cpu-quality](cpu-quality.json) | 274×90 | 20 | 4.08 | 245.379 | 239.773 | 282.957 | 1,155,959 | 89.9% |

For example, the UHD ultra configuration runs 12 subcell probes, 32 samples per probe, six bounces maximum, two local light draws and path tracing. That is 18,726,912 camera paths and an average of 99,045,194 ray queries per frame. The gallery uses a separate still preset with 48 samples per probe for Meridian. The interactive quality case averages 391,680 primary, 223,097 secondary and 920,652 visibility rays per frame.

### Startup and individual passes

| Report | Generation ms | Backend init ms | Cache bytes loaded | Pipelines ms | First frame ms | Median latency ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [gpu-cold](gpu-cold.json) | 60.78 | 1158.48 | 0 | 784.21 | 4.94 | 2.47 |
| [gpu-quality](gpu-quality.json) | 55.03 | 338.55 | 136,633 | 2.07 | 4.46 | 2.43 |
| [gpu-ultra](gpu-ultra.json) | 68.94 | 627.15 | 136,633 | 2.77 | 92.12 | 222.40 |
| [cpu-terminal](cpu-terminal.json) | 50.19 | 21.13 | 0 | 0.00 | 15.52 | 13.44 |

`--cold` skips Astra's own pipeline cache. The driver and OS caches were left alone. Pipeline creation is a component of backend initialization. Individual host and device stages overlap. The following means should not be summed to infer display rate.

| Report | Pose | Stage/submit | Acceleration | Trace | History | Mapping | Readback |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [gpu-quality](gpu-quality.json) | 0.238 | 0.278 | 0.070 | 0.667 | 0.218 | 0.053 | 0.024 |
| [gpu-fine](gpu-fine.json) | 0.274 | 0.383 | 0.066 | 1.835 | 0.233 | 0.047 | 0.025 |
| [gpu-ultra](gpu-ultra.json) | 0.299 | 73.784 | 0.048 | 73.832 | 0.374 | 0.048 | 0.026 |
| [cpu-terminal](cpu-terminal.json) | 0.255 | 0.000 | 0.206 | 12.999 | 0.109 | 0.425 | 0.000 |

Times are ms. The GPU uses timestamps for its compute and transfer passes. CPU stage timing comes from the host clock.

### Geometry and memory

| Report | Meshes | Instances | Active | Unique tris | Represented tris | Geometry MiB | AS MiB | Allocator MiB | Peak host MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [gpu-quality](gpu-quality.json) | 170 | 2,726 | 2,385 | 111,172 | 1,035,192 | 10.49 | 3.96 | 67.64 | 197.64 |
| [gpu-ultra](gpu-ultra.json) | 170 | 2,726 | 2,488 | 111,172 | 1,576,484 | 10.49 | 3.96 | 93.05 | 248.38 |
| [gpu-max](gpu-max.json) | 193 | 8,876 | 7,004 | 128,936 | 1,826,676 | 12.20 | 6.89 | 75.67 | 206.74 |
| [cpu-terminal](cpu-terminal.json) | 170 | 2,726 | 2,366 | 111,172 | 724,312 | 10.49 | 8.78 | 0.00 | 48.73 |

Counts come from the final measured pose. Allocator bytes include other engine resources. Peak working set is process memory. Final instance LOD counts for [quality](gpu-quality.json) were 108 / 665 / 1,612 / 341 at full, medium, coarse and inactive levels. Static BLAS storage fell from 7.04 to 2.85 MiB after compaction. The device allowance for that run was 9759.60 MiB. The stress case sets 96 sectors, five rings, lattice 8, detail 2 and scale 8.

### Motion and temporal reuse

The diagnostic runs read full features and can be slower. The first freezes time and noise. The second freezes the camera and machinery while varying the sample sequence. The third moves the camera. The last holds the camera on Crossing with machinery in motion. History percentage uses all cells. Glyph and ink differences are measured on active adjacent cell pairs.

| Report | Frames | Reused history | Changed glyph | Mean absolute ink change | Change above 18% |
| --- | ---: | ---: | ---: | ---: | ---: |
| [gpu-still](gpu-still.json) | 150 | 91.40% | 0.00% | 0.00000 | 0.000% |
| [gpu-accumulate](gpu-accumulate.json) | 150 | 91.28% | 3.33% | 0.00748 | 0.139% |
| [gpu-moving](gpu-moving.json) | 180 | 87.04% | 7.23% | 0.00973 | 0.278% |
| [gpu-ring-motion](gpu-ring-motion.json) | 180 | 74.22% | 4.31% | 0.00550 | 0.264% |

### End-to-end movies

FFmpeg 8.1.2, libx264, silent H.264 YUV 4:2:0, CRF 12, 30 seconds at 30 fps, 900 frames decoded per file. The engine compares a separately traced wrap frame with the initial packed grid. Encoding time includes rendering, output and finalization. Renderer time is the accumulated rendering/readback component. First-frame RGB similarity compares the decoded frame with a reference PNG. The last columns use mean absolute luma differences between successive frames downsampled to 160×90 on an 8-bit scale.

| Movie report | Exact endpoint cells | Export s | Renderer s | SSIM | PSNR dB | Median step | Wrap step |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [meridian-1080p-movie](meridian-1080p-movie.json) | 24,660 | 15.3 | 1.7 | 0.99627 | 43.56 | 0.974 | 1.413 |
| [meridian-1440p-movie](meridian-1440p-movie.json) | 32,640 | 23.1 | 1.5 | 0.99451 | 43.16 | 1.129 | 1.547 |
| [meridian-2160p-movie](meridian-2160p-movie.json) | 48,768 | 55.6 | 1.8 | 0.99500 | 42.97 | 1.044 | 1.346 |

## Repeat locally

```powershell
python tools/measure.py --overwrite
python tools/terminal_profiles.py --overwrite
.\tools\window-profiles.ps1 -Overwrite
python tools/art.py --video --overwrite
python tools/check_movies.py
```

Use a copy of the distribution for measurements if preserving the original reports. The benchmark JSON records the command, renderer settings, generator, workload, measured timings and budget snapshot. The presentation scripts specify the exact native test invocations. See [test coverage](../docs/VALIDATION.md) for accuracy and platform limits.
