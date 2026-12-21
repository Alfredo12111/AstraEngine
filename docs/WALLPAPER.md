# Windows wallpaper and film

## Selenite

Use **Still Waters** for a stationary view with continuously moving water. **A Slow Crossing** traces a closed 190-second orbit. See [Cavern wallpaper and export](CAVERN.md#wallpaper-and-export) for live, terminal, still and video settings.

## Live desktop in Astra

Open **Astra.exe**, select a scene and choose **Wallpaper**. Select a monitor, preview the camera and press **Set wallpaper**. The app attaches directly behind Explorer's icons. Minimize the library to keep it playing. Stop it from the notification area or the library. [Read about display selection, resource controls and recovery](DESKTOP.md#wallpaper).

The recipes below also work independently of a running library. The [optional gallery](GALLERY.md) contains the static files. Movies are generated on demand. References to video sizes and timings describe the measured native encodes. Commands using scripts assume a built source tree with the artwork directories in place.

## RT-64 · Winter watch

Use the matching native pixel size. The stills catch the formation at second 36 in live time. The films start with a quiet sky and let the aircraft enter during the second minute. Each file has its own camera projection. The ultrawide image reveals more on the sides. The pictures have no captions, HUD or other layers.

| Display | PNG and video basename inside `wallpaper/rt64/` | Columns × rows | Cell |
| --- | --- | --- | --- |
| 1920×1080 | `rt64-1080p.png` | 384×120 | 5×9 |
| 2560×1440 | `rt64-1440p.png` | 512×160 | 5×9 |
| 3440×1440 | `rt64-ultrawide.png` | 688×160 | 5×9 |
| 3840×2160 | `rt64-2160p.png` | 640×216 | 6×10 |

The gallery contains the PNG, plain text, truecolor ANSI stream and complete grid for each size. Keep locally exported MP4s together with the stills if you want the commands below to work as written. They run for 120 seconds at 24 fps. The [RT-64 results](../benchmarks/rt64/README.md) include the sizes and check reports.

**Quiet fullscreen mode.** Open `RT-64 Wallpaper.cmd` or use `.\launch.ps1 watch`. This is a borderless window. Press **F** for a window or **Esc** to quit. The watch preset requests 18 fps, enables adaptive work limits and lets the simulation clock run. `--fps 15` lowers the live cap. `--target-ms` adjusts the work target for the adaptive controller. A frame budget sets a target rather than a hardware power limit.

In an unbounded quiet Windows session, covering more than 54% of the scene with an opaque foreground window lowers the cap to 5 fps. Above 99.5% or with the screen covered by a fullscreen foreground window, rendering suspends. Minimizing the art window also suspends the scene. Detection uses the foreground rectangle. Layered and transparent windows are ignored. It does not combine several different occluders. The display code rechecks monitor placement to bring an unreachable window back into view. Hidden measurements bypass foreground detection.

## Meridian · Desktop Loop

Choose the file matching the display's native resolution. The static set is **Inside the Ring**. The silent animated set is **Desktop Loop**, with slow camera movement and periodic machinery. Keep the video in a permanent local folder. The optional gallery contains all three Meridian stills.

| Screen | Static file in `wallpaper/` | Animated file in `wallpaper/` | Size of video | Grid |
| --- | --- | --- | ---: | --- |
| 1920×1080 | `meridian-1080p.png` | `meridian-1080p.mp4` | 199.7 MB | 274×90 |
| 2560×1440 | `meridian-1440p.png` | `meridian-1440p.mp4` | 302.8 MB | 320×102 |
| 3840×2160 | `meridian-2160p.png` | `meridian-2160p.mp4` | 636.9 MB | 384×127 |

## Set a background behind the icons

**Static.** In Windows Settings, open Personalization → Background. Choose Picture and browse to the PNG. Select a fit that preserves its aspect. See [Microsoft's desktop background guide](https://support.microsoft.com/en-us/windows/experience/personalization/change-the-desktop-background-in-windows).

**Animated.** Use the local-video import in [Lively Wallpaper](https://github.com/lively-community/lively). In Lively, add the matching MP4 by dragging it into the library or using the file picker. Select the target display and apply the imported video. Use Lively to configure playback, pause policies, scaling and monitor behavior. See the [Lively video guide](https://github.com/lively-community/lively/wiki/Video-Guide). To stop, close the wallpaper through Lively. The engine can stay closed during playback.

**Optional host command.** The source tree includes a shared helper for an existing [Lively command utility](https://github.com/lively-community/lively/wiki/Command-Line-Controls). Preview the exact arguments first. Omit `-Preview` to request the change. `-Monitor 2` targets Lively's second display. Omit the monitor for the primary display, or pass `-Utility` with the path to `livelycu.exe` if needed. The helper accepts PNG, MP4 and WebM.

```powershell
.\Apply-Wallpaper.ps1 -Media .\wallpaper\rt64\rt64-ultrawide.mp4 -Preview
.\Apply-Wallpaper.ps1 -Media .\wallpaper\meridian-1080p.png -Monitor 2 -WhatIf
```

The helper's validation, preview and dry run were checked. Lively was unavailable on the test system, so actual host playback, icon placement and host pause policies remain unverified. Nothing installs a host, changes the background on launch, or registers a startup job.

**Meridian live art window.** Use `.\launch.ps1 quiet` or `ascii-render desktop --config presets/desktop-quiet.json --fullscreen` for a clean native preview. It runs at a nominal 16 fps with lower sampling and a 60-second loop. It is a normal window. Esc exits. The program produces no sound.

## Export a new wallpaper

The Windows app can write standard H.264 MP4 using [Media Foundation](https://learn.microsoft.com/en-us/windows/win32/medfound/tutorial--using-the-sink-writer-to-encode-video) when FFmpeg is absent. Linux, advanced formats and the video recipes below require FFmpeg. Supply a local [FFmpeg](https://ffmpeg.org/ffmpeg.html) on PATH that includes the desired encoder. Inspect `ffmpeg -encoders` first. Use `ffprobe` as well for the verification scripts.

```powershell
.\launch.ps1 render --config presets/rt64-2160p.json --preset winter --time 36 --no-loop --quality ultra --full-lod --output basin.png --metadata
.\launch.ps1 export --config presets/rt64-ultrawide.json --output winter.mp4
.\launch.ps1 export --config presets/rt64-1080p.json --codec lossless --duration 4 --output archive.mp4
.\launch.ps1 render --config presets/ultra.json --preset inside-ring --spp 48 --output my-4k.png --metadata
.\launch.ps1 export --config presets/wallpaper-1080p.json --output my-1080p.mp4
.\launch.ps1 export --config presets/wallpaper-1440p.json --output my-1440p.mp4
.\launch.ps1 export --config presets/wallpaper-2160p.json --output my-2160p.mp4
.\launch.ps1 export --preset crossing --no-loop --time 28 --duration 10 --fps 30 --output crossing.mp4
```

Each command uses a new output path. To replace an existing output, pass `--overwrite`. Progress goes to stderr. Ctrl+C or the inspector's **Cancel export** stops the job. A running GPU dispatch or frame may finish before cancellation takes effect. The engine writes a temporary file and publishes it after encoder success and loop checks. Keep enough free space for the new file as well as any old one.

| `--codec` | Container | FFmpeg encoding | Use |
| --- | --- | --- | --- |
| `h264` | MP4 | libx264, YUV 4:2:0 | Default for the monochrome wallpapers. Use even dimensions. |
| `h264-444` | MP4 | libx264, YUV 4:4:4 | Retains more foreground color detail. |
| `rgb` | MP4 | libx264rgb | RGB master at configurable quality. |
| `lossless` | MP4 | libx264rgb, CRF 0 | Exact decoded RGB for archival comparisons. |
| `vp9` | WebM | libvpx-vp9, YUV 4:4:4 | Alternative player workflow. |

`--crf` accepts 0 through 51, with lower values favoring quality. The normal default is 13. Meridian's presets use 12 and RT-64's use 14. Check player support for the nondefault formats. Ordinary H.264 compression and desktop scaling can soften ink edges. Use a PNG, a replayed grid, or the lossless RGB mode when exact pixel identity matters.

### Why the loops close

The timeline comes from frame index divided by fps. Duration times fps is rounded to a whole number of frames, unless `--frames` overrides it. In loop mode the camera and moving groups follow a shared periodic phase. Open camera paths ease forward and back. Meridian fades history near the seam. All three environments fix their sample noise for periodic exports. Astra separately traces the endpoint and compares every packed glyph and RGB value with frame zero. It writes frames 0 through N−1 and excludes the duplicate endpoint.

RT-64 starts with a circular pre-roll of up to 24 end-of-cycle samples. The exporter keeps the resulting character grids within 24 MiB. The live history then renders the entire cycle. During the last second a spatially stable selection transfers whole character and foreground pairs to the stored history at the same times. The last frame therefore seeds the opening history. The exporter independently traces that pre-roll again and checks it cell for cell before comparing the endpoint. A mismatch aborts publication. `--loop-history 0` selects the original seam handling.

Temporal compression can still introduce a small visible change over the wrap. [Measured results](../benchmarks/README.md) compare the encoded seam with ordinary frame changes. The separate `gallery/meridian-flight.mp4` is a one-minute, six-shot viewing reel with hard cuts. Use the dedicated 30-second files for wallpaper.

### Rebuild the media in a source checkout

```powershell
python tools/art.py --scene rt64 --backend vulkan --gallery --stills --overwrite
python tools/art.py --scene rt64 --backend vulkan --video --overwrite
python tools/check_movies.py --scene rt64
python tools/flight.py --scene rt64 --backend vulkan --overwrite
python tools/check_reel.py --overwrite
python tools/art.py --gallery --stills --overwrite
python tools/art.py --video --overwrite
python tools/check_movies.py
python tools/flight.py --overwrite
```

`--size 1440` restricts the wallpaper tools to one resolution. The gallery script replays each saved grid and compares its PNG bytes. The video checker uses the reference render and timing log in `out/art`, decodes all frames, validates dimensions, codec, duration and silence, and reports first-frame RGB SSIM and PSNR plus luma differences across the loop. Run it after the corresponding `--video` job. The reel uses stream copy for each cut. The RT-64 cut has 18 shots, Meridian has six. All pictures come from the native renderer.
