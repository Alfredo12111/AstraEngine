# Editing scenes in Astra

Open `ascii-render desktop --editor --scene scenes/meridian.json`. Change **Sectors**, **Rings** or **Lattice** in the scene page, choose **Rebuild geometry**, then check a path in the camera page. Use **Save as...** and **Save project** in Files to keep a new version. For a much smaller project open [Resonance](../scenes/resonance.json). It builds a moving armillary from a glTF crystal and repeated analytic profiles tessellated into triangles.

## Outdoor projects

Open `ascii-render desktop --editor --scene rt64`. **Scene** exposes the atmosphere and motion, **Camera** selects a view and **Files** saves a new JSON project, still or movie. [The starter](../scenes/rt64.json) selects the `rt64` base. Its seed is 19694. Forest density, detail, size, light level and speed belong to the generator. The site generator ignores the orbital ring, sector and lattice counts.

Add an `environment.weather` object to opt into outdoor integration. It accepts `fog`, `snow`, `wind`, `visibility`, `daylight`, `cloudBase`, `steps`, `interval` and the booleans `tracking`, `traffic`, `vegetation` and `beacons`. The [field guide](RT64.md) gives ranges and live defaults. Driver switches affect the corresponding authored groups. Adding weather to an empty project does not create any terrain or vehicles. Render and timing choices are stored separately in `render`.

Outdoor materials can use a procedural `finish`. The values in order from 0 through 13 are plain, enamel, aluminium, iron, cement, powder, rime, bark, needles, tarmac, lens, limestone, glass and snowfield. This changes the base response using geometric position, normals and instance identity. The glass finish is reflective and opaque. An optional camera `follow` field preserves the group ID of a transit study. Keep its reference consistent on every key of a camera. Use a field camera to see ambient traffic.

## Cavern and transmissive materials

Open `ascii-render desktop --editor --scene crystal-cavern` to adjust the generator, water, mist, optics and camera. The [starter](../scenes/crystal-cavern.json) uses seed 761923. The procedural layout supplies catchment levels, skylights and emitters. [Selenite](CAVERN.md) lists the controls and their limits. `environment.hydrology` and `environment.weather` select different volume integrators and cannot be active together.

Materials can set `transmission` from 0 to 1 and `ior` from 1 to 10. Positive transmission selects the refractive tracer even without a cavern. Use a closed mesh with outward-facing triangles for a solid. In a cavern, the additional finish values 14–22 select strata, flowstone, crystal, cleavage, pool, cascade, froth, microbe and runoff, in that order. A custom project can override materials on existing geometry or introduce materials and assets. The procedural generator owns the spring positions and water boundaries.

## Add a scene to the library

For your own projects use [a scene package](PACKAGES.md). The app checks the model, installs an independent copy and renders its previews. Drag the bundled Resonance archive into Astra to try it.

### Bundling a built-in project from source

Both native frontends, the Windows library and `ascii-render library` share the [built-in index](../assets/library/index.json). The native chooser needs a grid. The desktop app also needs a scene descriptor and a plate per camera. Work in a separate source checkout. These steps use the bundled Resonance project.

First, render a preview with the same camera the project opens on. The file type selects the grid writer. This command makes a 512×160 character frame.

```powershell
.\launch.ps1 render --scene resonance --preset resonance --time 6 --quality fine --width 2560 --height 1440 --glyph-width 5 --glyph-height 9 --output assets/library/resonance.grid.json
```

Append this object to the `scenes` array in `assets/library/index.json`.

```json
{
  "id": "resonance",
  "title": "Resonance",
  "subtitle": "Calibration armillary",
  "description": "A rotating armillary surrounds a small crystal.",
  "entry": "resonance",
  "wallpaper": "resonance",
  "seconds": 36,
  "thumbnail": "resonance.grid.json"
}
```

The ID resolves to `scenes/resonance.json`. Use a unique lower-case ID with letters, numbers, hyphens or underscores. Point `entry` to the initial view and give the project the same `preset`, or put that path first. The library's Wallpaper button uses `wallpaper`. Keep `seconds` in step with its period. The thumbnail is a local grid filename in the index directory. Use the bundled font and keep its rendered extent at or below 4096×2304.

From the source checkout, run `python tools/preview_library.py --scene resonance --backend auto` with a matching native release build. It generates all the camera previews and the opening motion sample. The optional `highlights` list on a card controls which camera IDs appear under the picture. For new JSON projects, build the native target once to copy the project and models before running the preview tool. Rebuild it afterwards to copy the completed previews. Restart the app. Check `.\launch.ps1 library` and `.\launch.ps1 views --scene resonance`, then preview the new card with **B**. The package verifier exercises this process in a temporary folder with a fresh scene ID. It also checks both installed cameras on every card.

## Project layout

Read [the Meridian starter](../scenes/meridian.json) for the complete default generator recipe. A project is a UTF-8 JSON object with `format` set to `astra.scene` and `version` set to 1. The optional `base` selects `empty`, `studio`, `mirror`, `rt64`, `crystal-cavern` or `orbital-megastructure`. Use `name` for display, `preset` for the initial camera ID and `render` for [rendering overrides](SETTINGS.md). Use relative asset paths. The loader validates keys, types, ranges and references and reports a JSON location for field errors. Projects may reference local assets. Keep a project and its referenced models together when moving it.

| Generator field | Range | Meaning |
| --- | --- | --- |
| `sectors` | 24–96 | Circumferential divisions |
| `rings` | 2–5 | Main rotating deck groups, independent of the oblique collector |
| `lattice` | 2–8 | Lattice subdivision control |
| `forest` | 0.05–2 | Stand density for RT-64 |
| `detail` | 0–2 | Built component detail, independent of camera LOD |
| `seed` | 0–2147483647 | Placement and surface variation |
| `scale` | 0.125–8 | Uniform size multiplier |
| `speed` | 0–20 | Machinery time scale for ordinary motion |
| `lights` | 0–8 | Local lighting multiplier |

Meridian's default procedural seed is 49152. The independent sampling seed defaults to 42. `--seed` overrides both. CLI options bearing the other generator names override those fields. An `environment` object can set `sky` as linear RGB, `stars` and `speed`.

### Create a small project

Try [the included example](../scenes/dial.json) with `ascii-render desktop --scene scenes/dial.json --editor` or `ascii-render render --scene scenes/dial.json --output dial.png`.

```json
{
  "format": "astra.scene",
  "version": 1,
  "base": "empty",
  "name": "Dial",
  "materials": [
    {"id": "alloy", "albedo": [0.8, 0.82, 0.85], "metallic": 0.44, "roughness": 0.32}
  ],
  "assets": [
    {"id": "sector", "type": "arc", "radius": 3, "width": 0.6, "depth": 0.45,
     "start": 20, "end": 330, "segments": 80, "material": "alloy"},
    {"id": "hub", "type": "sphere", "radius": 1.1, "segments": 32, "material": "alloy"}
  ],
  "groups": [
    {"id": "rotor", "transform": {"rotation": [15, -30, -7]},
     "animation": {"axis": [0, 0, 1], "degreesPerSecond": 10, "loopTurns": 1}}
  ],
  "instances": [
    {"id": "rim", "asset": "sector", "parent": "rotor"},
    {"id": "pivot", "asset": "hub"}
  ],
  "lights": [
    {"id": "key", "type": "sun", "direction": [0.4, -0.65, -1], "power": [5, 5, 5]}
  ],
  "bookmarks": [
    {"id": "face", "eye": [0, 0, 11], "target": [0, 0, 0], "fov": 42}
  ]
}
```

### Resources and animation

- Give every entry a stable `id` within its collection. Models reference `materials`. Declare parent `groups` before their children, then place meshes with `instances`. The default parent is `world`. A group is an assembly pivot. A repeated instance reuses the source mesh.
- Use metres, seconds and degrees. The frame is right-handed. Local `transform` accepts three-component `translation`, `rotation` and `scale` vectors. A point scales, rotates about X, then Y, then Z, and translates. The serializer can use `basis` with three column vectors instead of rotation and scale. Avoid singular transforms.
- Define `materials` with linear RGB `albedo` and `emission`, scalar `roughness`, `metallic` and `variation`. Instance overrides include `material`, `tint`, `mask` and `minFootprint`. Set `pulse`, `pulseOffset` and `pulseCycles` for restrained modulation.
- Each `assets` entry names a local `file` or a procedural `type`. A `box` takes `size`. A `sphere` uses `radius`. A `torus` and `arc` take `radius`, `width`, `start`, `end` and `segments`. An arc or `hex` also uses `depth`. A `beam` spans `a` to `b` with `width` and `depth`. A `tube`, `cylinder` or `cone` spans the endpoints with `radius` and an optional cone `tip`. A `pipe` sweeps a radius along a `path` of points. Choose segment counts appropriate for the final glyph size.
- Group `animation` supports `axis`, `degreesPerSecond`, `swingDegrees`, `travel`, `offset` and `cyclesPerMinute`. Use integer `loopTurns` and `loopSwingDegrees` for a periodic version. Alternately use `seconds` with `keyframes` containing strictly increasing `phase` values in [0,1), translation, rotation and scale. The final key wraps to the first.
- Each `lights` entry has a `type` of `sun`, `point`, `spot` or `disk`, plus RGB `power` and the appropriate `position`, `direction`, `radius` and optional `parent`. JSON direction points **along** emitted light. The CLI `--sun` instead specifies a vector toward the source. Spot cone `inner` and `outer` are cosines, with inner greater than outer. Disks need positive radius. `emitter` identifies a corresponding mesh instance for explicit light sampling.
- A `bookmarks` entry stores a single camera. A `paths` entry adds `id`, `title`, `seconds`, `closed` and an array of `keys`. Each camera uses `eye`, `target`, optional `up`, vertical `fov` and optional `ortho` view height. Keep the viewing and up directions independent. Keep paths clear of moving geometry. The inspector checks a finite set of moving poses and intervening path segments. Free flight deliberately permits inspection inside assemblies.
- The editor writes ID-keyed `edits` maps for materials, lights, groups and objects. A saved scene keeps procedural parameters and external model references. Use separate names for edits to avoid losing earlier project versions. If an edit no longer resolves after a topology change, repair that ID or remove the stale entry. Save scene JSON on the same drive as its external models so their paths stay relative. To move across drives, copy the project folder with its assets. Rendered images and movies can be exported to any writable drive.

The parser bounds collection sizes, including 1,024 assets, 16,384 groups, 65,000 instances, 4,096 lights, 128 paths and 256 bookmarks. Further geometry and memory limits apply during compilation. See `engine/scene/project.cpp` and `engine/scene/json_tools.hpp` for the exact reader and writer.

## Model interchange

Open a model directly, use the Files page’s file picker or reference it from an asset. For example `ascii-render render --scene assets/models/crystal.gltf --output crystal.png`.

| Format | Supported subset and preparation |
| --- | --- |
| glTF 2.0, GLB | Static triangles, node world transforms, indexed or sequential vertices, normals, tangents, first UVs and metallic/roughness, base color and emission factors. Bake skinning and morphs before export. Expand sparse data and decompress Draco or meshopt data. Textures, alpha blending, glTF animation and imported cameras are outside this material and motion model. |
| OBJ | Positions, normals, UVs and polygon fan triangulation, including relative indices. Pretriangulate concave faces. Assign Astra materials. MTL shading is outside this importer. |
| STL | Binary or ASCII triangle geometry. Supply its scale and material in the project. |

Inputs are bounded to 128 MiB per model file, with separate glTF buffer, index and vertex limits. Use static, self-contained assets for distribution. Expand compressed assets in the original authoring application. For a new native generator, follow the [architecture notes](ARCHITECTURE.md).
