# Astra for Windows

Extract the entire Windows x64 ZIP into a folder you can keep. Open **Astra.exe**. The application, runtime and artwork work locally. Keep the `Runtime` folder next to the executable. This portable build includes .NET Desktop, the native C++ renderer, the three built-in environments and JetBrains Mono. A separate SDK is only needed to build from source.

## Explore a scene

1. Choose **Meridian** for the orbital habitat, **RT-64** for the observatory or **Selenite** for the [crystal cavern](CAVERN.md). Double-click a scene to open it in your preferred mode.
2. On the opening camera, press **Space** for an eight-second preview. Drag the playback position to inspect a frame. Other cameras have still previews. The gallery uses the original authored settings. Opening a scene applies your personal settings.
3. Press **C** for the visual camera picker. You can also use the camera menu or the comma and period keys. The small strip under the preview appears when there is room for more views.
4. Click the image or press **Z**. Select **Actual size** to read the characters. Use the wheel to zoom and drag to pan. Double-click to toggle the fit. Press **Esc** to return.
5. Choose **Open viewer** or **F11**. Each new live scene replaces the last one. The control bar shows the running scene even when you browse another. It can bring the viewer forward, pause, restart, capture, toggle fullscreen and close. Click its thumbnail to return to the playing scene.

The library can preview without initializing a ray tracer. The three motion clips each contain 120 frames at 15 fps. They store the 384 × 120 character grid, ASCII codes, ink colors and measured masks for the font. They expand to a 1920 × 1080 picture only when displayed. Only one animation plays at a time. Previews pause when you leave the window. Automatic playback is optional in Preferences.

### Preview your settings

In **Scene settings**, **Wallpaper** or **Export**, choose **Render preview** with no other session running. A single native frame replaces the gallery image. Check your saved lighting, resolution and character density, or inspect the opening frame of a movie before encoding. The viewer uses its window size, the wallpaper uses the selected display and render scale, and exports use the requested output size. The app scales previews larger than 4096 pixels on either axis for inspection. The export keeps your requested dimensions. Motion, adaptive sampling and lossy compression may change the final picture.

## Keys in the library

| Key | Action |
| --- | --- |
| Enter / F11 | Open with preferred mode / open fullscreen |
| Space / Z | Play or pause opening preview / inspect |
| C / comma / period | Camera gallery / previous / next |
| Ctrl+T / Ctrl+E | Launch terminal / open export |
| Ctrl+F / F5 | Search installed scenes / rescan library |
| Ctrl+I | Import a scene package |
| Ctrl+, / F1 | Preferences / keyboard help |
| Esc | Dismiss the top sheet or return to the library |

Focused input controls keep their normal keyboard behavior. The window uses logical pixels and adapts to display scaling. On a narrow window, returning to Library brings the scene list back.

## Keys in the live viewer

| Key | Action |
| --- | --- |
| W A S D / Q E | Travel / move down or up |
| Drag / wheel | Look around / zoom |
| Comma / period / 1–9 | Navigate the camera list / choose a numbered camera |
| L / R | Follow the authored path / reset |
| Space / P | Pause or resume / cycle quality |
| F / H / Tab | Fullscreen / keyboard guide / live inspector |
| C / J | Change ink or obstruction lights / jump to the RT-64 flyover |
| K / F8 | Save a clean PNG / apply this camera as wallpaper |
| B / Esc | Return to the desktop library |

The viewer opens without controls over the artwork by default. The live inspector remains available for experimenting with a running scene. Use **Scene settings** in the library for persistent choices. Changing the camera also updates the matching live session. Other profile changes take effect on restart. The scene and wallpaper remember separate cameras, quality, character density and frame budgets. **Restore scene defaults** resets that scene. **Restore defaults** in Preferences resets global options when you save.

Meridian exposes mechanical speed, starfield, lighting, contrast and geometry. RT-64 adds dish tracking, the aircraft and their interval, obstruction lights, moving vegetation, forest density, snow, wind, fog, visibility, cloud base, daylight and atmosphere samples. Selenite adds sparkle, transmission, refraction depth, reflections, water movement, waterfalls, caustics, mist, visibility, suspended particles and bioluminescence. The available controls follow the loaded scene. Imported scenes use their declared native capabilities.

## Wallpaper

1. Open **Wallpaper**, choose one display and a camera, then select **Set wallpaper**. The default follows the primary display. Use the render percentage, quality, density and frame limit to balance sharpness and cost. The initial cap is 18 fps.
2. Minimize the app. The notification area menu can restore Astra, pause or stop the wallpaper, or quit. You can turn off minimizing to the tray. **Restore when Astra opens** is opt-in. It resumes the last applied wallpaper the next time you open Astra. Explicitly stopping a wallpaper clears its saved selection.
3. Choose **Stop wallpaper** or quit. Astra removes its own child window. It leaves your Windows background and theme settings in place.

The host attaches a window behind Explorer's icons. It checks the desktop window hierarchy and the z-order, supports the layered Windows 11 layout and the older WorkerW layout, and stops on an unsupported arrangement. Explorer's internal window layout varies across releases. See the [Explorer compatibility discussion](https://github.com/lively-community/lively/issues/2074) and Microsoft's [layered window documentation](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setlayeredwindowattributes). If attachment fails, use **Export** for a still background or a video for a separate wallpaper host. In the standalone CLI, `wallpaper` is the behind-icons command. The older `desktop --wallpaper` preset remains a quiet fullscreen viewer.

Adaptive mode reduces work when the foreground window covers the screen and pauses under fullscreen apps. Power saver is more aggressive. Always animate keeps the selected rate while covered. Display power, lock and suspend events take priority. The idle timer in Preferences is optional. A display change triggers a fresh check. Only one display is animated per instance. If Explorer restarts or the desktop changes incompatibly, reopen the library and reapply the wallpaper.

## Export and capture

Choose **Export**, a camera and a format. Set a preset resolution or enter a custom size. Press the export button to choose a destination. You can replace existing files after reviewing the affected names. Export takes over the render session and has a cancel button. **K** in the viewer or the capture icon in the transport saves a still without leaving the scene. The default folder is `Pictures\Astra`.

| Format | Use |
| --- | --- |
| PNG | A high-resolution still. Optionally include text and a replayable grid. |
| TXT / ANSI | Printable characters with line breaks, or a terminal file with foreground colors. Disable line wrapping. |
| JSON | Replayable character and color data for the native renderer. |
| MP4 | Standard H.264 uses FFmpeg if available, then the [Windows H.264 encoder](https://learn.microsoft.com/en-us/windows/win32/medfound/h-264-video-encoder) if FFmpeg is missing. Use even dimensions. |
| WebM, RGB, lossless or 4:4:4 | A compatible FFmpeg on PATH is required. |

The Windows encoder needs Media Foundation. Systems without media components can use FFmpeg. Native H.264 is limited to 4096 × 2304 and the formats supported by the installed encoder. High resolutions or frame rates can exceed encoder capacity. PNG, text, ANSI and grid exports have no external encoder dependency. H.264 and VP9 are lossy. For exact glyph reproduction keep a PNG with the replay grid or use lossless RGB.

The loop setting renders a full cycle and checks the closing pose at the character and foreground-color level. The verification endpoint is excluded from the movie to avoid a duplicated frame. Selecting a still camera initializes the time control to its authored moment. Adjust this control for a different instant. Scrubbing the cached animation leaves export settings unchanged.

## Install and manage scenes

Drop one `.astra` package or `manifest.json` on the window, or use **Import scene**. Try `examples\Resonance.astra` in the extracted folder. Astra validates its files, generates native previews and installs its own copy. Use the information button to inspect or remove an imported scene. Removal keeps its original download and moves the installed copy to the local Removed directory. The two included scenes are protected. See the [package guide](PACKAGES.md).

## Files, performance and recovery

- **Preferences** contains the default viewer mode, window size, frame rate, font weight, quality, desktop behavior, terminal colors and quality, artwork folder, rendering backend, CPU threads and GPU selector. Auto is the starting point. Use **Find compatible GPUs** to enumerate adapters.
- **Storage** defaults to `%LOCALAPPDATA%\Astra`. The app writes `preferences.json`, per-scene files under `Settings`, installed content under `Scenes`, retired packages under `Removed` and a rotating `Astra.log`. You can set `ASTRA_HOME` to a dedicated writable profile folder before starting. One library runs per Windows user session.
- **Recovery** keeps unreadable settings with an `.invalid-` suffix and restores defaults. A failed renderer returns control to the library. Use the diagnostics folder in Preferences for details. If a graphics driver fails, select CPU, a lower quality or larger cells. CPU rendering of RT-64 may be slow. If artwork, shaders or executables are missing, re-extract the entire release into a new folder.
- **Updating** means closing Astra and extracting the next release into its own folder. The library profile stays separate. No service, startup entry, telemetry or network connection is required by the app.

## Control a running library

Run these from the extracted directory in PowerShell. Pipe output through `Out-String` to wait for this Windows GUI executable and read the result. Opening Astra without arguments brings the current instance forward.

```powershell
.\Astra.exe --list | Out-String
.\Astra.exe --scene rt64 --camera duga --fullscreen
.\Astra.exe --status | Out-String
.\Astra.exe --pause
.\Astra.exe --resume
.\Astra.exe --restart
.\Astra.exe --stop
.\Astra.exe --scene orbital-megastructure --camera wallpaper --wallpaper --minimized
.\Astra.exe --show
.\Astra.exe --quit
```

Use `--viewer`, `--terminal`, `--fullscreen` or `--wallpaper` with an installed scene ID. The native CLI remains independent. Its executable is in `Runtime` in the portable ZIP and at the root of a full native build. Try `Runtime\ascii-render.exe help` or `Runtime\ascii-render.exe views --scene rt64`.
