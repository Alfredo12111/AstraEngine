# Astra Engine architecture

Astra's C++20 core builds the scene, evaluates motion, traces light and selects characters. Its two rendering backends share a scene model and a frame format. The Vulkan backend executes compute shaders with hardware ray queries. The CPU backend builds and traverses its own acceleration structures. Either can produce a complete frame without a display.

```text
project + seed + models       camera path + simulation time
        |                                  |
        v                                  v
  Scene resources     -------->    current / previous Pose
                                            |
                       active instances, lights, view, settings
                              /                         \
                   CPU BVH traversal            Vulkan ray queries
                              \                         /
                             linear HDR probes + features
                                          |
                             temporal reconstruction
                                          |
                measured glyph dictionary + cell matching
                                          |
                               printable RGB grid
                   /              |                \
             VT terminal     glyph atlas        grid / TXT / ANSI
                              /        \
                        desktop       PNG / video
```

## Inside the Ring

The [opening frame](frames/meridian.png) on the project page looks down the spindle of Meridian. The [honeycomb wall](../scenes/orbital-megastructure/cage.cpp) has open cells with modelled rims. Behind it, [eight rotors](../scenes/orbital-megastructure/spindle.cpp) turn in alternating directions at 504-metre intervals. Fly sideways and the near wall slides across the distant machinery.

| Stage | What happened in this frame |
| --- | --- |
| [Generate the habitat](../scenes/orbital-megastructure/factory.cpp) | The generator placed 2,726 instances. [Pose evaluation](../engine/scene/world.cpp) selected geometry representing 1,374,448 triangles at this viewpoint. |
| [Trace paths](../shaders/trace.comp) | The camera sampled a 3 × 4 pattern inside each of 432 × 96 cells. At 32 paths per sample, that launched 15,925,248 primary rays. |
| [Evaluate lighting](../engine/render/lighting.cpp) | The Vulkan run counted another 25,187,455 secondary rays and 43,226,381 visibility rays, bringing the total to **84,339,084**. |
| [Choose characters](../shaders/map.comp) | The mapper compared the light pattern in each cell with [measured font masks](../engine/ascii/grid.cpp). This particular shot used 26 distinct characters, including spaces. |
| [Pack the grid](../engine/ascii/grid.hpp) | Each cell occupies four bytes in memory. One holds the ASCII code and three hold the foreground RGB value. The entire cell array takes **162 KiB**. |

These counts describe one offline path-traced still on a GeForce RTX 5060 Ti. The live viewer can spend fewer rays per cell and [reuse samples across frames](../shaders/history.comp). The [benchmarks](../benchmarks/README.md) measure live presentation and uncapped throughput separately.

### Replay the frame

The [text file](frames/meridian.txt) preserves the characters and spacing. The [replay file](frames/meridian.grid.json) adds the ink colors, dimensions and font settings. From the repository root after a [Windows release build](BUILD.md), reconstruct the PNG using just the saved grid and the bundled font.

```powershell
.\.build\release\ascii-render.exe replay --input docs/frames/meridian.grid.json --output replay.png
```

Substitute [rt64.grid.json](frames/rt64.grid.json) or [selenite.grid.json](frames/selenite.grid.json) to replay the other two images. To generate the Meridian shot from geometry with Vulkan, run the following command. The metadata option saves the text and grid beside the PNG. Driver and hardware differences can affect a fresh trace.

```powershell
.\.build\release\ascii-render.exe render --config presets/ultra.json --backend vulkan `
    --width 2160 --height 864 --glyph-width 5 --glyph-height 9 `
    --exposure 1.73 --contrast 1.34 --metadata --output meridian.png
```

## Code map

| Area | Ownership |
| --- | --- |
| `engine/math`, `engine/core` | Vectors, affine transforms, views, paths, jobs, timing, adaptive quality, memory checks |
| `engine/geometry`, `engine/assets` | Indexed mesh builders and static model decoding |
| `engine/scene`, `engine/animation` | Projects, IDs, hierarchy, pose, LOD, path and clearance calculations |
| `engine/environment` | Air, mist, waves, hydrology, snow and botanical meshes shared by the scenes |
| `scenes/rt64` | Observatory, sculpture, terrain, works, vegetation, radar, aircraft, surface ruins and cameras |
| `scenes/orbital-megastructure` | Meridian's modular factory, drum, spindle, decks, trusses, service railway and cameras |
| `scenes/crystal-cavern` | Selenite's basin, mineral growth, flooded passages, waterfalls and camera routes |
| `engine/render` | Renderer submission contract, materials, reflection, refraction and hierarchical light selection |
| `engine/render/cpu`, `engine/render/vulkan` | CPU reference, hardware ray query backend, memory, acceleration and presentation |
| `engine/ascii`, `shaders` | Font masks, calibration, sample integration, history and glyph selection on host or GPU |
| `engine/platform` | Frame limiter, output publication, encoder process and pipes |
| `apps` | Typed command/settings loading, sessions, archive replay, tours and export |
| `apps/terminal`, `apps/desktop`, `apps/cli` | Input, output and scheduling for each frontend |

## Scene model and geometry

Immutable indexed meshes contain positions, normals, first UVs, tangents and material-indexed triangles. Bytewise equality confirms potential mesh duplicates. Most small details are merged into reusable meshes at the component level. Instance records contain stable object identity, full/medium/coarse geometry, material overrides, tint, mask, group parent and optional pulsing. The scene keeps flat arrays. Parent-first evaluation and inverse transforms make local motion usable for both acceleration and reprojection.

Author in a right-handed coordinate system with metres and seconds. Meridian's long axis is Z and +Y is the default up direction. Mesh vertices stay in component-local coordinates. A double-precision clock drives bounded phases. Geometry and GPU world transforms use 32-bit floats anchored around the facility. There is no dynamic floating origin. Very small details far from the origin will lose precision. Model the most important fine geometry locally and recenter imported scenes before scaling up.

### Meridian

The opening places the camera inside a section of an open hull. Its honeycomb apertures, strut junctions and layered rims are geometric openings through which downstream assemblies can be seen. The drum faces an open bore and a chain of illuminated collars. Trusses, maintenance rails, a ribbed access route, hinged shutters, service lights, radiator banks, repeating arch segments and a carrier give the path different scales of motion. The stepped decks leave space for the large collector to turn on a second axis.

| Group | Nominal radius | Axial position | Target radial acceleration | Sign |
| --- | ---: | ---: | ---: | ---: |
| Nacre | 1,100 m | −270 m | 0.34 g | + |
| Argent | 2,240 m | −1,070 m | 0.80 g | − |
| Lagrange | 3,490 m | 90 m | 1.00 g | + |
| Keel | 4,600 m | −1,540 m | 0.92 g | − |
| Foundry, optional fifth | 2,840 m | −2,770 m | 0.32 g | + |
| Heliostat, tilted | 6,110 m | 0 m | 0.05 g | − |

The collector's centreline diameter is 12.22 km. Ordinary rotations use `sign × sqrt(9.80665 × gFraction / (radius × scale))` radians per second, multiplied by the scene speed. This is a visual design based on centripetal acceleration. It does not simulate loads, structural stiffness or orbital dynamics. Cinematic drift scales motion to 0.18. A loop substitutes bounded oscillation or integral turns and periodic translation for arbitrary rotation rates. This guarantees matching phase. A zero speed stops machinery.

Sector, lattice, light, ring and detail parameters are validated before construction. A two-entry in-process cache keys generated templates by `meridian-7`, seed and every generator field. It returns editable copies. Increase the generator revision when changing the procedural grammar. The desktop loads geometry and initializes acceleration on a cancellable worker while the main thread polls events. Editor rebuilds preserve a working scene when the new input fails.

Cameras interpolate eye, target, up and lens along splines. A 256-interval arc-length table approximates constant eye speed. The view reconstructs an orthonormal basis. Closed paths wrap. A looping open path uses a cosine return. The clearance checker tests the camera against geometry at moving poses and recursively bounds adjacent portions of the spline. This is a sampled engineering check. It does not certify every position in a continuously changing scene.

### RT-64 and outdoor scenes

`observatory()` assembles the site using the existing builder and scene graph. Sharp profiles and rounds use triangulated cross-sections. Surfaces such as cast fabric, wings and ground use custom sheet and loft functions. Repeated vegetation, doors, lamps, braces, wire baskets and drive elements share meshes. All are ordinary instances with material and parent transforms. There is no separate terrain rasterizer. The [field guide](RT64.md) links the design references.

Weather is opt-in. A 160-byte `Air` block carries the time, metre scale, extinction, visibility, cloud base, wind displacement, lighting, terrain envelope, stack position and up to three moving condensation sources. The pose evaluator derives it from the same clock as tracking, transit, rotors, gusts and lens pulses. A closed loop uses bounded phase and a closed displacement path. Live playback uses independent periods. The two aircraft study cameras suppress the transit transform on their formation, leaving internal motion intact.

The CPU and GLSL backends compile the same medium equations from `engine/environment/atmosphere.inl`. They integrate to the first surface or the view limit. Low-lying density follows the basin and wind. The distant cloud layer uses a distance-dependent stride when looking nearly along the slab. Terrain and solid occlusion affect incoming light through sparse visibility tests. A cell traversal through the near volume finds moving snow. Dusting, corrosion and streaks depend on surface orientation, local position and object identity. These are analytic approximations. The simulation does not solve fluid dynamics, multiple scattering or long-term snow deposition.

The RGB palette is enforced within the outdoor lighting and character stages. Neutral surfaces and cloud return luminance. A visible emissive lens can preserve its red component. The character mapper combines subcell structure with a local tone correction. In low-contrast regions, a fixed per-cell hash varies the density of the selected mark and compensates with foreground brightness. The sky reprojects by direction under camera motion. History decays when a cloud edge, snowflake or crossing changes the signal. The only persistent image passed to a display is a character grid.

### Visibility and level of detail

Projected size is computed in character rows. For a bound of radius r in perspective, the footprint is approximately `bias × r × rows / (halfY × max(distance − r, 0.05))`. Orthographic projection removes the distance factor. Optional proxies transition near 40 and 12 rows. Hysteresis uses multipliers of 0.86 or 1.14 depending on the prior level. Offscreen importance falls to 42% outside a padded camera region so distant geometry can remain available to shadow and reflection rays. Very small detail clusters can leave the active top level via `minFootprint`. `--full-lod` overrides this selection.

Streaming here means updating the active instance set. Reusable mesh buffers and bottom-level acceleration stay resident. A changed top-level set does not require rebuilding every individual mesh. This design trades additional static memory for predictable movement. It is appropriate for the measured kilometre-scale facility. It is not an out-of-core geometry pager.

Contiguous runs of at least 32 eligible objects under one transform form pose pages. Lights, pulsing components and obstruction lenses are excluded. A settled page can reuse its active ID list, triangle count and level totals when its transform, visibility and camera decision remain unchanged. A page's revision identifies the contents, while its start index identifies its slot in the packed top level. Upload skipping requires agreement between the frame slot and the current queue layout. This preserves custom indices for picking and history across cuts and visibility changes. A cut evaluates fresh LOD thresholds and requests a fresh top-level build.

## Scheduling and synchronization

The library reads `assets/library/index.json`. The thumbnails are grid archives replayed through the type atlas. Selecting a project stores the previous camera, options and edited state, releases the live renderer and builds the next session on a cancellable worker. A failed load can restore the prior session. Session checkpoints are local to the application process. Save an edited project through Files for reuse after restart. The same workflow serves imported geometry.

`Session::submit` evaluates the pose once and supplies the same camera pair, settings, atlas and cut flag to either implementation of `Renderer`. `take` returns the oldest completed output. The bounded queue supports overlap where the frontend can tolerate a frame of latency. A capture or abrupt view change drains pending work as needed.

| Order | Inputs and outputs | Ordering requirements |
| --- | --- | --- |
| 1. Pose | Clock, hierarchy and view → transformed draws, previous matrices, visible IDs and lights | A scene swap or cut resets temporal state. |
| 2. Stage and accelerate | Packed transforms and active IDs → TLAS | Reuse each frame's staging region after its fence. Make transfer writes visible to structure build and compute. Order acceleration writes before ray queries. |
| 3. Trace | Acceleration, triangles, materials, emitter tree and camera → sample records | `trace.comp` uses `rayQueryEXT`. Split high sample counts into ordered batches. Preserve accumulation and path counts. |
| 4. Reconstruct | Current samples and preceding features → features for this view | `history.comp` reads the previous generation. Compute dependencies protect both halves of the ping-pong buffers. |
| 5. Map | Reconstructed features, old cells, font dictionary → packed cells | `map.comp` sees completed history writes. Transfer dependencies protect compact grid and counter copies. |
| 6. Consume | Grid and counters → terminal, desktop, still or encoder | Invalidate host reads after the corresponding fence. Diagnostic feature dumps are opt-in. |
| 7. Present | Grid, atlas, pitch and output extent → black background with ink | `glyph.comp` writes packed channels for the swapchain. Copy after compute, transition to present and signal the image's semaphore. |

The Windows Vulkan path dynamically loads the driver and checks Vulkan 1.3, acceleration structures, deferred host operations, ray query, buffer device address, synchronization2, maintenance4, queue support, workgroup size and descriptor limits. Native presentation additionally requires a supported surface and swapchain. Headless work needs no surface. Auto selection reports an initialization failure and can choose CPU with OpenGL presentation. An explicit device request fails clearly. Runtime device loss propagates an error. There is no transparent migration of an in-flight frame.

The renderer uses a shared queue, explicit synchronization2 dependencies, frame fences and a maximum of three pending submissions. Image acquisition and presentation ownership are tracked separately from compute frame slots. Swapchain resources are recreated on size changes and out-of-date results. Resource replacement and teardown can require waiting for prior work. Ordinary frames do not call device-wide idle. The normal readback is a cell grid plus statistics, never a full HDR image. The Vulkan display uploads that compact grid to its presentation buffers. Diagnostic pixel comparison explicitly reads back the presented glyph raster.

VMA manages device buffers. Each immutable mesh has one packed bottom-level acceleration structure. The top level contains the active draws and reuses the previous structure for up to 150 compatible updates before rebuilding. Capacity, alignment and range checks guard descriptor and scratch sizes. The initial scene allowance is limited to the smaller of 60% of local heap capacity and two thirds of available memory. A budget-capable driver is queried again every 60 submissions or on growth. Current allocations count toward the limit. The startup floor is 128 MiB. The application also checks available system memory and bounds model sizes, pixel counts, frame count and dispatch work.

The GPU tracer slices high-spp workloads into bounded batches, with a conservative budget of `96 × 2^20` potential ray operations between batch boundaries. The compute workgroups contain 64 threads. The pipeline cache is keyed by device and driver in the temporary folder and screened for compatibility. `--cold` bypasses loading that file. The driver may maintain independent caches.

The CPU builds binned surface-area heuristic BVHs with 12 bins and four-way traversal. SSE2 accelerates bounds tests where enabled. The scalar version is a build option for comparisons. The top level is refitted until the active set changes or 96 updates accrue. The bounded pool includes the calling thread and defaults to at most six workers total. The CPU path follows the same visibility, material, temporal and glyph model without a graphics API.

Live image saves copy the clean grid, atlas and output options into `LiveCaptures`. The copy owns its bytes even when the next frame changes projects, dimensions or font weight. A single worker drains up to two waiting shots in order, using the same temporary destinations and encoders as offline output. Sustained bursts apply backpressure. A scheduled capture counts only a successful presentation. Its failure reaches the command's exit status even if the window closes immediately.

### Stable arithmetic under long workloads

A repeated-frame test on the target Windows machine exposed a change in floating point results after roughly 30 seconds, even when the camera, air, transforms, resident object IDs and sample seeds agreed. The exact driver mechanism is unknown. `tools/precise.py` emits `NoContraction` annotations on scalar and vector floating point expression results in the three outdoor variants and the dedicated optical tracer. These use the same GLSL as the regular modules. The device selects the stable set for a scene with weather at startup. A scene with hydrology or a transmissive material selects the stable optical tracer. Changing material transmission can switch the trace pipeline while the viewer is running. The glyph presenter is shared unchanged. SPIR-V validation runs on both sets when available. This controls one source of variance without promising bitwise equivalence across hardware. The [Vulkan invariance rules](https://docs.vulkan.org/spec/latest/appendices/invariance.html) explain the scope of portable guarantees.

## Light transport

Primary samples carry radiance, coverage, depth, object and material IDs, albedo, roughness, metallic value, normal, emission and previous screen position. Origins move off the geometric surface using a coordinate-sensitive offset. Shadow segments terminate before a finite emitter. A direction-based sparse stellar field is visible through real openings. A separate sky estimate lights surfaces and reflection misses.

- The metallic/roughness BRDF uses GGX with `alpha = max(0.002, roughness²)`, Smith masking, Schlick Fresnel and `F0 = mix(0.04, albedo, metallic)`. The diffuse term surrenders energy to reflection and metalness. Lighting stays linear until the character stage.
- Sun, point, spot and finite disks can be explicitly sampled. Point and spot intensity falls as inverse square. Disk samples convert area density to solid angle. A spatial hierarchy bounds collection flux and distance and samples branches by conditional probability. The estimator divides by the selection probability. Suns are separate.
- **Direct** and **reflection** are bounded preview modes. They use a shaped ambient term and optional local AO. The reflection shortcut favors smooth metal and terminates rough or weakly metallic paths. Reflections are traced into the scene, including objects outside the camera view.
- **Path** uses a diffuse/specular mixture and next-event estimates. Power-heuristic multiple importance sampling combines explicit disk samples with BSDF paths that reach the corresponding emissive mesh. Other emissive geometry contributes on ordinary hits. This mode omits preview AO and the ambient shortcut. Russian roulette begins after the third interaction with a continuation probability clamped to 0.08–0.94. Bounce caps, artistic sky, finite sampling and a nonzero error tolerance are approximations.
- The optional error threshold uses luminance variance after at least eight samples at a subcell. It saves work in stable regions and allows noisy paths to continue to the requested cap. Fixed sample positions provide stable supersampling in motion. Use a varying sequence for progressive stationary comparisons.

### Transmissive scenes and hydrology

The optional optical kernel shares the resident scene, acceleration structures, light table, history and character mapper. A scene with hydrology or positive material transmission selects the variant at load. Changes across that boundary drain outstanding frames before replacing the trace program. Existing opaque scenes continue using the original trace program.

The reference tracer and ray-query shader include the same C++/GLSL surface, medium and wave functions. The host evaluates time in double precision, then uploads bounded phases, water levels, openings, impact zones and drip timings. The medium works in metres. Each ray leg carries its throughput, absorption, index and wet state. Exact unpolarized Fresnel weights and Snell directions govern the central ray. A second index pair approximates the spectral variation of reflectance. A single deferred reflection keeps storage bounded. The main path can cross up to twelve boundaries, with up to sixteen query iterations including the final receiver and reflection. Direct mode caps the main budget at two boundaries. In the path tier a first opaque hit can add a cosine-weighted diffuse continuation.

For the cavern, channel 1 casts opaque shadows, 2 identifies mineral envelopes, 4 marks the lake, 8 marks fine spray and 16 marks dense water sheets. Ray masks suppress repeat hits on the same interface. Lake slopes and displacement share wave functions, and the determinant of the deflected ray map estimates light concentration on underwater and wet receivers. See [Selenite](CAVERN.md) for the generation sequence and limitations.

## Character calibration and stability

The camera accounts for cell height divided by width. A quality cell takes 12 subcell locations in a 3×4 pattern, with repeated paths per location when requested. The mapper retains local pattern, coverage, depth and normal edges. The bundled TrueType outlines are rasterized into 95 fixed-size masks. Each glyph has measured ink coverage, centroid, subcell shape and second moments. A density lookup is derived from that font at the active pitch and weight. Ramp input limits the candidate set.

Density uses the calibrated lookup. Edge matching scores directional strokes. Shape matching also evaluates subcell similarity, compensates ink intensity and penalizes unnecessary symbol changes. Exposure, filmic response, structure enhancement and local light spread are applied before choosing characters. A space produces black, including in empty parts of a bright neighborhood. Foreground color is carried only by the chosen mask.

Previous transforms and the previous view reproject the current surface. Reuse requires matching IDs, a normal dot product of at least 0.91, a depth disagreement within `0.018 × previous depth + 0.002` and a coverage difference no greater than 0.28. Luminance disagreement reduces weight. Cuts, large lens changes, grid changes, material edits and scene replacement clear or invalidate history. Movies with zero circular history fade reuse near the seam. RT-64 pre-rolls and verifies a bounded set of character grids at the same sample times on both sides of a cycle. See [loop construction](WALLPAPER.md#why-the-loops-close).

A 32-bit cell uses its low byte for codes 32 through 126 and the remaining bytes for foreground R, G and B. Terminal output batches changed rows and minimizes color changes. The fallback OpenGL display uses a nearest-sampled alpha atlas and one batched draw of glyph quads. PNG and movie frames start with the same atlas and grid, with no conventional scene layer. The inspector draws its own UI in a different window.

## Desktop library

The WPF app in `apps/studio` owns navigation, saved preferences and the current render session. The native engine owns the 3D scene and every glyph in the rendered view.

| Layer | Responsibility |
| --- | --- |
| `Data` | Discover built-in and installed manifests, verify packages, load camera metadata and save profiles independently. |
| `UI` | Present the library, camera contact sheet, preview player, inspection zoom, contextual settings, export and transport controls. |
| `Runtime` | Turn settings into native arguments, start and supervise a single renderer, pass commands and report state. |
| Native frontends | Use the same scene, tracer and text output for the viewer, console, live desktop, stills and movies. |

The application previews a scene without a GPU launch. `tools/preview_library.py` asks the native renderer for the glyph masks and packed character streams. The loader checks dimensions, character codes and frame lengths. Only the selected clip advances. An on-demand preview starts the real still renderer with the relevant profile and removes its temporary PNG once loaded. A request revision prevents old work from replacing the image after navigation.

A single Windows library instance accepts commands on a per-user pipe. The renderer runs as a supervised child with a separate connection for live controls and status. Closing or switching waits for that process to exit. A Windows job with kill-on-close bounds the lifetime of child processes if the parent exits unexpectedly. The standalone native tools can also run independently of the shell.

The Explorer host in `apps/desktop/wallpaper.cpp` selects a monitor and attaches behind the icon view. A power and foreground policy controls pacing. It leaves the original Windows background configured. [Desktop behavior](DESKTOP.md#wallpaper) and [test boundaries](TESTING.md) describe the limitations. Standard Windows MP4 exports have a second encoder path through Media Foundation in `engine/platform/win_video.cpp`. Both encoders receive rasterized glyphs.

## Performance controls and extension points

A smoothed render-time governor lowers quality after five sustained over-budget samples and restores it after 66 comfortably below target. Its 24-frame hold and asymmetric thresholds reduce oscillation. It scales spp, bounces, AO, local samples, LOD and subcell count, respecting the chosen sampling floor. In optical scenes it reduces the number of paths through each subcell before reducing spatial samples. It estimates the ray count at the next higher tier and requires enough spare time for those extra rays before promoting. The desktop and benchmark reports record time spent at each tier in frames and count tier changes. At the last tier it lengthens the refresh interval. `--fixed` preserves the requested workload. Native timing uses a local frame timer. Inspectors and reports keep render, presentation and complete interval statistics separate.

Add a new composition as a JSON project when possible. For a new generator, emit validated `Scene` resources with stable IDs, reuse the geometry builders and supply at least one camera. Register its base and parameters in the scene reader and saver. Add path, import and serialization tests. For a new material model, update host and shader layouts together, add a lit CPU fixture, compare radiance and IDs through `astra-gpu-tests` and finish with a grid replay. Non-Euclidean ray propagation would require a separate integrator. The existing triangle intersection contract assumes straight rays.
