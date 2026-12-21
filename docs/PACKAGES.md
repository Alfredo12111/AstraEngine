# Create an Astra scene package

A package is a version 1 [Astra scene](SCENES.md) and a small library manifest. The Windows library accepts a ZIP renamed to `.astra` or a `manifest.json` from a dedicated folder. Put the manifest and scene at the top level of the archive.

```text
Resonance.astra
  manifest.json
  scene.json
  assets/
    crystal.gltf
```

## A working example

Import `examples/Resonance.astra` from the release or run `python tools/example_package.py` in the repository to rebuild it. This example uses the existing armillary scene, its camera paths and the original crystal mesh. The script also shows how to rewrite a model path for a portable project. To experiment with a copy, extract the package, change its ID, title and scene, and import the new manifest.

```json
{
  "format": "astra.package",
  "version": 1,
  "engine": 2,
  "id": "resonance",
  "title": "Resonance",
  "subtitle": "Calibration armillary",
  "author": "Astra",
  "revision": "1.0",
  "entry": "resonance",
  "seconds": 36,
  "description": "Follow the interlocking rings of a mechanical armillary around a suspended crystal."
}
```

- The first three fields identify the format and engine compatibility. Unknown fields and duplicate JSON properties fail validation.
- Use an unused lowercase ID of 1 to 48 letters, digits, underscores or hyphens, beginning with a letter or digit. Built-in scene IDs and generator aliases are reserved.
- A title, subtitle, author and description are required. Use at most 64, 96, 96 and 480 characters respectively. Add a short `license` string if applicable. The optional `revision` defaults to `1.0`.
- `entry` and `wallpaper` select the initial viewing and desktop cameras. They default to the project's starting camera. Set `seconds` to an integer from 1 to 3600 for the suggested export duration.
- The scene declares geometry, lights, materials, animation and cameras. Refer to files relative to the package root, such as `assets/crystal.gltf`. The Windows app reads the engine's descriptor for the list of cameras and supported environmental controls. A new data project needs no code changes. A new native procedural generator still requires an engine build.

## Import boundaries

Use only the two required JSON files and model assets with extensions `.obj`, `.stl`, `.gltf`, `.glb` or `.bin` under `assets/`. Store external glTF buffers beside the model or below it. Use simple ASCII paths with forward slashes. Names may contain letters, digits, hyphens, underscores and internal dots. No scripts, executables, shortcuts, links, absolute paths, parent traversal, alternative streams, device names, prebuilt caches or shaders are accepted.

The manifest may be up to 32 KiB and the scene 1 MiB. Imports are limited to 192 files, 64 MiB of unpacked payload, a 65 MiB archive, eight path components and 180 characters per path. The native geometry reader applies additional limits. Model validation runs in a separate native process limited to one process and 2 GiB of committed memory. It uses the CPU for preview generation. Each validation or preview invocation has a 60-second deadline.

Astra validates a staging copy and builds stills for the entry, wallpaper and first four camera presets, removing duplicates. The picker shows only rendered views. Other presets remain available from the camera menu and viewer. Imported preview clips are unsupported in this format. Astra records file digests, promotes a complete staged package by renaming its folder, and checks its contents before launching. A receipt detects accidental changes. It cannot authenticate the author. Install artwork from sources you trust.

## Updating or removing a package

Open scene information and choose **Remove scene**. After confirmation Astra moves that installed copy to `Removed` under the profile directory. Your original archive and exported work remain intact. A new version can reuse the same ID after removal. Confirm that its previous camera names are still valid. Invalid settings are backed up and replaced with scene defaults.

Use **F5** to refresh. If Astra skips a damaged scene, see `Astra.log` through Preferences. Move that scene's folder out of `Scenes` before reinstalling. A new package must go through **Import scene** to receive verified previews and a receipt. Dropping an archive into the storage directory alone will not install it.
