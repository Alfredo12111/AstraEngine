# Dependencies and notices

Astra's C++ and shader sources, Meridian geometry and the small example projects are separate from these third-party components. The exact download URLs and SHA-256 digests are in `dependencies.json`. The unmodified notices for compiled and font dependencies are in [licenses](../licenses/).

| Dependency | Role | Upstream terms in this distribution |
| --- | --- | --- |
| [Vulkan-Headers 1.3.296](https://github.com/KhronosGroup/Vulkan-Headers/tree/v1.3.296) | Vulkan definitions | [Header license](../licenses/Vulkan-Headers.md), [Apache](../licenses/Vulkan-Headers-Apache.txt), [MIT](../licenses/Vulkan-Headers-MIT.txt) |
| [volk vulkan-sdk-1.3.296.0](https://github.com/zeux/volk/tree/vulkan-sdk-1.3.296.0) | Dynamic loader | [Notice](../licenses/volk.md) |
| [Vulkan Memory Allocator 3.2.1](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator/tree/v3.2.1) | Device allocations | [Notice](../licenses/VMA.txt) |
| [glslang 15.1.0](https://github.com/KhronosGroup/glslang/tree/15.1.0) | Build-time GLSL to SPIR-V compiler | [Build notice](../licenses/glslang-build.txt) |
| [GLFW 3.4](https://www.glfw.org/docs/3.4/) | Native windows, input, monitor management | [Notice](../licenses/GLFW.md) |
| [Dear ImGui 1.91.9b](https://github.com/ocornut/imgui/tree/v1.91.9b) | Separate inspector window | [Notice](../licenses/Dear-ImGui.txt) |
| [cgltf 1.15](https://github.com/jkuhlmann/cgltf/tree/v1.15) | Static glTF parser | [Notice](../licenses/cgltf.txt) |
| [stb f0569113](https://github.com/nothings/stb/tree/f0569113c93ad095470c54bf34a17b36646bbbb5) | TrueType rasterization and PNG output | [Notice](../licenses/stb.txt) |
| [nlohmann/json 3.11.3](https://github.com/nlohmann/json/tree/v3.11.3) | Configuration, scene, grid and report I/O | [Notice](../licenses/json.txt) |
| [JetBrains Mono 2.304](https://github.com/JetBrains/JetBrainsMono/tree/v2.304) | Unmodified Regular, Medium, Bold and ExtraBold | [SIL Open Font License](../assets/fonts/OFL.txt) |

Validation uses the sources pinned in `tools/validation-lock.json`. Vulkan-ValidationLayers (vulkan-sdk-1.3.296.0), Vulkan-Utility-Libraries (v1.3.296), SPIRV-Headers (2a9b6f95), SPIRV-Tools (6dcc7e35), robin-hood-hashing (3.11.5) and mimalloc (v2.1.2) retain their upstream notices in the source archives. Validation binaries are developer tools and are excluded from portable releases. The graphics driver and loader are supplied by the platform. [FFmpeg](https://ffmpeg.org/ffmpeg.html) is an optional external process for movies. Lively Wallpaper is a separate optional application.

### Engineering references

The Vulkan path follows the [Khronos RT extension guide](https://docs.vulkan.org/guide/latest/extensions/ray_tracing.html), [acceleration structure tutorial](https://docs.vulkan.org/tutorial/latest/courses/18_Ray_tracing/02_Acceleration_structures.html) and [compute ray query tutorial](https://docs.vulkan.org/tutorial/latest/Building_a_Simple_Engine/Advanced_Topics/Ray_Query_Rendering.html). The build uses the header and compiler revisions above. The asset format is based on the [glTF 2.0 specification](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html).

Console behavior follows [Windows virtual terminal sequences](https://learn.microsoft.com/en-us/windows/console/console-virtual-terminal-sequences). The frame limiter uses local [waitable timers](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createwaitabletimerexw) and the desktop can wake on [pending window messages](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjectsex). See [Wallpaper](WALLPAPER.md) for playback references.

## Winter observatory

The site, vegetation, vehicles, monument study and industrial structures are original mesh generators. [The field guide](RT64.md) links the photographs, dimensions and visual references for the models. The distributed scenes use local geometry, analytic weather, supplied type and their own generated character grids. Reference photographs, Lively and FFmpeg are external to the packages. `Apply-Wallpaper.ps1` can invoke an existing local Lively installation at the user's request.

## Desktop runtime

The Windows x64 download includes the .NET 10.0.14 runtime and Windows Desktop components. The matching upstream license files and third-party notices are copied from the Microsoft runtime packs during publishing. See `Runtime/licenses/dotnet-license.txt`, `Runtime/licenses/desktop-license.txt` and `Runtime/licenses/dotnet-notices.txt` in the extracted app. The native Windows video path uses the installed Media Foundation components. No external codec pack or FFmpeg executable is included.
