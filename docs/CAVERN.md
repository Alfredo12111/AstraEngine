# Selenite · Subterranean Crystal Cavern

At **The Confluence**, the water carries the reflection of an arch, a forest of tilted crystals and the distant falls. Look for a pale glint crossing one side of the emerald crown. Then switch to **First Drops**. At this scale you can follow water from the tip of a stalactite to the expanding ring beneath it.

## Open the live environment

In the 2.1 Windows library, select **Selenite**. The play triangle animates an eight-second sample. Choose **Open viewer** or press **F11** for the full real-time scene. Press **C** in the library to see the camera sheet. **Scene settings** saves a separate profile for this environment. **Render preview** shows the result of your changes before your next launch.

**Go straight to the cavern.** Open `Runtime\Selenite.cmd` in the portable Windows package or `Selenite.cmd` in the source directory after building. This opens **From Shore to Falls** in the fullscreen native viewer. It runs independently of the desktop library. To switch the library itself to version 2.1, quit any earlier instance in the notification area before opening the new `Astra.exe`.

Drag to look around. Move with **W A S D**, use **Q / E** for down and up, and hold **Shift** to travel faster. The comma and period keys step through the views. **Space** pauses time, **R** resets the camera, **L** resumes the camera path and **K** saves a clean frame. In the native viewer, **Tab** opens the inspector. Keep **Follow camera path** enabled for automatic travel.

From a Windows source build, try the following commands. The portable equivalents use `.\Runtime\ascii-render.exe` in place of `.\launch.ps1`, with `desktop --scene crystal-cavern --quality fine` in place of the `cavern` shortcut.

```powershell
.\launch.ps1 cavern --fullscreen --preset tide
.\launch.ps1 desktop --scene crystal-cavern --editor --preset forest
.\launch.ps1 views --scene crystal-cavern
.\launch.ps1 terminal --scene crystal-cavern --preset submerged --color truecolor
```

The Linux CPU build supports `./ascii-render terminal --scene cavern` and the headless commands below. In a terminal, reduce the font size to fit more cells. Adjust the physical character aspect with **[** and **]**. Use `--palette silver` for graded monochrome and `--mono` for a single white foreground. All three modes use black backgrounds.

## Camera guide

| Moving camera | Duration | Route |
| --- | ---: | --- |
| `passage` · From Shore to Falls | 240 s | Leave the high bank, pass between the islands and rise toward the cascades. |
| `drift` · Below the Waterline | 149 s | Descend beneath the moving surface into the flooded galleries. |
| `race` · Above the Rapids | 95 s | Travel upstream above a split channel to a spring behind the arch. |
| `tide` · A Slow Crossing | 190 s | Circle the near end of the lake in a closed loop. |

The other twenty cameras hold the viewpoint steady while the environment moves.

| Area | Presets |
| --- | --- |
| Lake | `confluence` for the main vista, `narrows` at the waterline, `overlook` from the high bank and `wallpaper` for Still Waters |
| Mineral growth | `forest` between giant blades, `cleavage` for a close study through a crystal and `spar` at the chlorite crown |
| Falling water | `headwaters` above the brink, `veil` facing Cathedral Falls, `plunge` looking up from below and `tributary` by the eastern weir |
| Rock and depth | `cathedral` under the high vault, `vault` at the hanging gardens, `rift` at the chasm and `outfall` at the lower lake |
| Underwater | `submerged` looking toward the surface and `soundings` inside a flooded arch |
| Close to the bank | `spring` for drops, `grotto` for overlapping wave fronts and `foxfire` for tiny colonies on wet stone |

## Light, water and performance

The [scene file](../scenes/crystal-cavern.json) specifies the starting values. The [desktop library](DESKTOP.md) exposes these controls under **Scene settings**. The native inspector can change them during playback. The field names belong to `environment.hydrology`.

| Option | JSON field | Default | Range and effect |
| --- | --- | ---: | --- |
| `--sparkle` | `sparkle` | 1 | 0–3, facet highlights and cleavage glints |
| `--transparency` | `transparency` | 1 | 0–3, multiplier on mineral transmission, capped at 1 per interface |
| `--interfaces` | `interfaces` | 5 | 1–12, ray budget for successive boundaries |
| `--reflections` / `--no-reflections` | `reflect` | true | Enable the reflected branch. Total internal reflection still applies. |
| `--flow` | `flow` | 1 | 0–3, rate of water motion and falling droplets |
| `--ripples` | `ripples` | 1 | 0–3, surface displacement and slope |
| `--falls` | `falls` | 1 | 0–3, curtains, runoff, splash, impact foam and drips |
| `--caustics` | `caustics` | 1 | 0–3, concentration of light by the moving surface |
| `--mist` | `mist` | 0.89 | 0–3, volume density in air |
| `--water-visibility` | `visibility` | 2300 | 20–20000 m, atmospheric extinction distance in the cavern |
| `--mist-steps` | `steps` | 12 | 3–48, maximum primary density samples |
| `--particles` | `particles` | 1 | 0–3, motes in air and underwater |
| `--biology` | `biology` | 1 | 0–3, light produced by the colonies |

For live viewing, start with `fine` on a ray-query GPU. Try `quality` to reduce the number of paths per cell. On a CPU, begin with `--detail 0 --quality performance` and a smaller grid. `--detail` selects a geometry tier from 0 through 2. `--lod` changes the projected footprint thresholds. `--full-lod` keeps the highest generated level resident. Smaller glyphs increase the number of rays. The native frame-time target can adapt the sampling budget. In optical scenes the engine reduces paths per sample first, keeping the subcell positions that describe fine crystal edges. It checks that the next higher tier is likely to fit the time budget before restoring it. `ultra` is intended for offline images and movies.

### Measurements on the target GPU

A Windows release build on a GeForce RTX 5060 Ti and an i5-11400F rendered each view for 240 frames after eight warm-up frames. The simulation started at 26 seconds and advanced at 30 steps per second. These are uncapped, pipelined Vulkan completion rates. The timed region excludes generation, shader startup, display and movie encoding. Windows reported 15.9 GiB of system memory available to the OS on this machine.

| Preset | Output | Grid | Quality | FPS | Median interval | 95th percentile |
| --- | ---: | ---: | --- | ---: | ---: | ---: |
| `confluence` | 1920 × 1080 | 384 × 120 | fine | 64.2 | 15.57 ms | 15.74 ms |
| `forest` | 1920 × 1080 | 384 × 120 | fine | 55.7 | 17.95 ms | 18.09 ms |
| `race` | 1920 × 1080 | 384 × 120 | fine | 97.0 | 10.24 ms | 10.63 ms |
| `drift` | 1920 × 1080 | 384 × 120 | quality | 242.0 | 3.85 ms | 5.60 ms |
| `tide` | 2560 × 1440 | 512 × 160 | quality | 106.7 | 9.26 ms | 9.87 ms |
| `passage` | 3440 × 1440 | 688 × 160 | quality | 79.5 | 12.54 ms | 13.05 ms |
| `wallpaper` | 3840 × 2160 | 640 × 216 | wallpaper | 34.5 | 28.91 ms | 29.37 ms |

At detail 2, the generator produced 769 meshes with 4,251,300 unique triangles and 34,761 placements. The final frames represented between 7.8 and 12.5 million triangles after distance selection. Tracked Vulkan allocations ranged from 364 to 509 MiB. These figures exclude driver caches and the compositor. The full scene takes several seconds to generate and upload on this system. First launch can also involve shader compilation. A live viewer may adapt the sample count to its frame limit. Dense glass, large grids and multiple interfaces cost more than an open underwater view.

```powershell
.\launch.ps1 benchmark --backend vulkan --scene crystal-cavern --preset confluence --width 1920 --height 1080 --quality fine --time 26 --frames 240 --report lake.json
```

## Wallpaper and export

In the library, select **Wallpaper**, a display and a frame limit, then **Set wallpaper**. **Still Waters** holds the camera at the lake. **A Slow Crossing** provides gradual parallax. The live environment keeps advancing on its own clock. Minimize Astra to keep it running and stop it from the tray to reveal the previous desktop. The [wallpaper guide](WALLPAPER.md) describes Explorer compatibility and activity policies.

```powershell
.\launch.ps1 wallpaper --config presets/cavern-wallpaper.json --activity balanced
.\launch.ps1 render --scene cavern --preset confluence --time 26 --quality fine --spp 7 --width 2560 --height 1440 --output lake.png --metadata
.\launch.ps1 replay --input lake.grid.json --output reconstructed.png
.\launch.ps1 render --scene cavern --preset spring --time 26 --quality fine --width 3440 --height 1440 --output pool.png
.\launch.ps1 render --scene cavern --preset forest --quality ultra --width 3840 --height 2160 --output blades.png
.\launch.ps1 render --scene cavern --preset drift --time 60 --output submerged.txt
.\launch.ps1 export --scene cavern --preset tide --quality wallpaper --loop --duration 190 --fps 24 --width 1920 --height 1080 --output crossing.mp4
```

Use a new destination for each command. The movie encoder needs FFmpeg or the supported Windows Media Foundation H.264 path. The video exporter fits the water oscillators to whole cycles, warms up the temporal history and verifies the final packed cells against the start. Open routes ease forward and back during a loop. A longer loop preserves the slow motion better. The PNG, plain text and grid contain only the scene. The grid also stores foreground colors, the font signature and the tight ink fit for exact replay.

### Make the 18-shot film

From a source build with FFmpeg and ffprobe on the path, these commands render and inspect `gallery/crystal-cavern/selenite.mp4`. The 113-second, silent H.264 tour has 2,712 frames at 1920 × 1080. Each shot uses six samples per probe on a 384 × 120 grid. The edit joins the native streams without another encode. Inspect the cuts, camera times and motion measurements in `benchmarks/crystal-cavern`. The second command replaces the checked-in motion measurements for this film. Add `--overwrite` to the first command only when replacing an existing movie.

```powershell
python tools/flight.py --scene crystal-cavern --backend vulkan
python tools/check_reel.py --scene crystal-cavern --overwrite
```

## How the environment works

- **Rock.** The generator blends connected chamber fields, carves shafts, extracts a warped indexed shell, then adds bedded piers, undercut terraces, arches, talus and dripstone. The upper lake drains toward a lower level 668 scene metres below it. Projected support queries place smaller deposits and locate clear drip paths.
- **Crystals.** Plane intersections produce unequal terminations, bevels, breakage and partial internal fracture fans. Instanced growths use four habits and six mineral appearances. Directional striations, inclusions and moving highlights modify the radiance at a ray hit. A narrow reflection follows a ceiling opening reflected across the moving lake.
- **Optics.** The CPU and Vulkan paths share the surface and medium calculations. They trace refraction, Fresnel reflection, internal reflection and absorption along the actual ray length. A central refracted ray carries a three-channel reflectance correction. The tracer keeps one deferred reflection and bounds the remaining path. Scattering in cloudy crystals, dispersion and secondary illumination are approximations.
- **Water.** The same gravity-driven trajectory supplies elapsed flight time along a fall and its impact position. Flow advects through modeled sheets and breaking strands. Airborne drops share an impact clock with expanding capillary rings. Wave derivatives drive the optical normal and refine the intersection on the lake mesh. Surface curvature estimates focusing on the receiving rock and in the water column. This is a procedural flow model with authored channels and fixed lake levels.
- **Atmosphere.** Visibility samples toward the openings modulate shaft lighting. The volume integral terminates at geometry. A second medium handles submerged attenuation, suspended particles and moving light bands. Optical volumes and the outdoor snow system are separate project modes.
- **Characters.** The engine traces subcell probes, measures light distribution and geometry, then selects a printable ASCII glyph and one foreground color per cell. The `tight` atlas setting uses more of the cell height. The native window, terminal, exports and library player use these cells. The artwork has no bitmap backdrop, particle overlay or separate image layer.

## Provenance

Selenite is an original, fictional landscape. The geometry, material fields, paths and animation are generated in this repository. Geological references include [Nucleation and growth of the Naica giant gypsum crystals](https://pubmed.ncbi.nlm.nih.gov/24264125/) and [The discovery and exploration of Hang Son Doong](https://info.igme.es/media/boletin/2016/127_1/BG_127-1_Art-11.pdf). No photographs, scans or third-party 3D assets are embedded. The library plates contain Astra character data and JetBrains Mono masks. The font is distributed under the [SIL Open Font License 1.1](../assets/fonts/OFL.txt). See the [third-party notices](THIRD-PARTY.md) for the renderer and desktop components.
