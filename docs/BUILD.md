# Build, test and distribute

Use the source archive or the `AstraEngine` directory as your working directory. Use the [launch instructions](../README.md) if you already have a portable build. Selenite requires version 2.1 or later. Windows uses the static C++ runtime. Neither portable executable requires Python for playback.

## Windows x64

Use the x64 .NET 10 SDK for the Windows library and its tests. Self-contained publishing stages the selected .NET 10 desktop and runtime packs under `.deps/nuget`. The tested native toolchain was Visual Studio 2022 C++ Build Tools with MSVC 19.34.31937, a Windows 10 SDK, Python 3, CMake 3.31.6 and Ninja 1.11.1.4. Use the Desktop development with C++ workload and a matching x64 Windows SDK. The `asan` build also needs the Visual Studio AddressSanitizer component. For hardware rendering install a normal compatible graphics driver providing the Vulkan loader. No Vulkan SDK installation is needed for the bundled build path.

Open PowerShell at the project root. Prefer a short local extraction path for the validation dependency tree. A regular online source checkout can stage the pinned dependencies with `.\build.ps1`. An online build caches native archives under `.deps`. The first `-Publish` also needs access to the official NuGet feed. Offline publishing requires these caches, the SDK and matching Windows targeting packs. The source downloaded from GitHub contains the application and authored assets.

```powershell
.\build.ps1 -Preset release -Jobs 3
.\.build\release\Astra.exe
.\launch.ps1 devices
.\launch.ps1 validate --backend vulkan
.\launch.ps1 desktop --config presets/quality.json
```

- `.\build.ps1 -Preset release -Publish` runs the native and library tests and produces a self-contained `Astra.exe` in `.build/publish`. Use `-NativeOnly` without `-Publish` for C++ only. The standard development build in `.build/release` uses your installed desktop runtime.
- To rebuild the library after a native release build use `.\tools\build-desktop.ps1 -TestLibrary`. Add `-Publish` to restage the portable app. [More Windows tests](TESTING.md) include the live renderer, exports, terminal, Explorer integration and extended operation.
- `.\build.ps1 -Preset cpu` builds the standalone terminal, reference renderer and exports without GLFW or Vulkan.
- `.\build.ps1 -Preset rt` adds headless Vulkan and shaders. `release` adds GLFW, the graphics presentation paths and the inspector.
- `.\build.ps1 -Preset asan -Jobs 3` builds and tests the instrumented CPU renderer.
- `.\build.ps1 -Preset release -Validation -Jobs 3` builds the pinned validation tools when missing, verifies all nine SPIR-V modules, runs CTest and repeats GPU comparisons with the synchronization validation layer. This last pass requires an actual compatible adapter. It is a larger build than the standard release.
- Add `-Offline` to forbid bootstrap downloads or `-SkipTests` to build without running the test suite. Validation tools are private to `.build/validation/bin`. The script restores the caller's process environment when it finishes.

`tools/msvc.ps1` uses vswhere to find the x64 compiler. If CMake or Ninja is missing, the online script stages both locally using `python -m pip install --no-deps --only-binary=:all: --target .deps/tools cmake==3.31.6 ninja==1.11.1.4`. There is no global tool installation. `tools/bootstrap.py` verifies SHA-256 against `dependencies.json` and, when requested, `tools/validation-lock.json` before expanding archives. Each extraction records its input digest. To force re-extraction of an edited dependency use a fresh source directory with the original archive files. Font bytes are copied into `assets/fonts`. The packaged notices are reproduced by `python tools/licenses.py`.

### Direct CMake workflow

The following works after staging. Use the appropriate preset for the chosen frontends. `tools/msvc.ps1` is only needed outside an existing developer shell.

```powershell
. .\tools\msvc.ps1
python tools/bootstrap.py --offline
cmake --preset cpu
cmake --build --preset cpu --parallel 3
ctest --preset cpu --output-on-failure
cmake -S .deps/glslang-15.1.0 -B .build/shader-tools -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_OPT=OFF -DENABLE_HLSL=OFF -DENABLE_SPVREMAPPER=OFF -DGLSLANG_TESTS=OFF -DBUILD_EXTERNAL=OFF -DENABLE_GLSLANG_BINARIES=ON
cmake --build .build/shader-tools --target glslang-standalone --parallel 3
cmake --preset release
cmake --build --preset release --parallel 3
ctest --preset release --output-on-failure
```

The default backend uses GLSL compiled by glslang 15.1.0 with `-V --target-env vulkan1.3`. CMake tracks `shared.glsl` and the shared atmosphere, optics, water and mineral kernels. It uses Python to emit stable arithmetic variants and invokes `spirv-val` when available. The build directory holds `ascii-render.exe`, five primary modules, four precision variants, fonts, scenes, models and presets. The portable ZIP omits the intermediate `optics.spv` and uses `optics.stable.spv` for transmissive scenes. Keep them together. Tests use a separate executable. Use `cmake --preset cpu -DASTRA_SCALAR_BVH=ON` to compare traversal against the scalar implementation. Reset the cache option to `OFF` when finished.

### Reproduce diagnostics

```powershell
.\launch.ps1 devices
.\launch.ps1 validate --backend cpu --columns 140 --rows 50
.\launch.ps1 validate --backend vulkan --validation --columns 140 --rows 50
.\launch.ps1 desktop --backend vulkan --validation --hidden --frames 12 --resize-test --test-inspector --diagnostics
python tests/console.py .build/release/ascii-render.exe vulkan
python tests/exports.py .build/release/ascii-render.exe vulkan
.\launch.ps1 benchmark --backend vulkan --preset crossing --diagnostics --frames 180 --report crossing.json
```

Run validation commands with `-Validation` dependencies staged. The launcher inserts the local layer path for that process. For the full synchronization checks use `build.ps1 -Validation`. Windows console tests use real child pseudoconsoles. The exporter scripts exercise a real FFmpeg installation when it and ffprobe are found. Keep console stdout separate from diagnostics sent to stderr. Use `2> diagnostics.log` on the direct executable to capture errors.

To repeat the RT-64 checks on Windows, finish the validation build first. Allow temporary space in `out` for images and the videos. Use a quiet desktop for the timing runs. The reference comparison is strict and can report small differences on other GPUs or drivers.

```powershell
.\launch.ps1 validate --scene rt64 --backend vulkan
python tools/check_desktop.py --extended --validation --overwrite
python tools/check_desktop.py --stress-library --overwrite
python tools/check_reference.py --overwrite
python tools/evidence.py --capture --overwrite
python tools/live_study.py --keep --overwrite
python tools/live_study.py --timings --overwrite
python tools/measure.py --scene rt64 --soak --overwrite
.\tools\window-profiles.ps1 -Scene rt64 -Overwrite
python tools/terminal_profiles.py --scene rt64 --overwrite
.\tools\window-profiles.ps1 -Scene rt64 -LongRun -Only quiet-30min -Overwrite
.\tools\window-profiles.ps1 -Scene rt64 -LongRun -Only capture-4k -Overwrite
python tools/check_watch.py --overwrite --capture-exe .build/release/ascii-render.exe
python tools/check_clock.py .build/release/ascii-render.exe --backend cpu --overwrite
python tools/check_clock.py .build/release/ascii-render.exe --backend vulkan --overwrite
```

The `--stress-library` pass cycles between the scenes 100 times. `live_study.py` compares nine live sampling budgets at six fixed camera times with the same views rendered at print quality. Its `--timings` pass tests five of those budgets at 3440 and 3840 pixels wide. The study needs FFmpeg to decode the PNGs.

The two `-LongRun` commands take about 30 and 10 minutes. The first runs a hidden, paced 3440×1440 window for 32,401 frames. The second runs a 4K window for 10,801 frames and saves frame 6,049 during playback. The watch checker uses the supplied executable to replay that live capture. Omit `--capture-exe` when running only the two half-hour tests. The `--soak` case is a different test. It advances the simulated clock for half an hour as fast as the renderer can go. Run measurements separately. The two clock checks sample a fixed camera across the weather cycle, then repeat the same phases at offsets through one simulated week. They use independent cuts with the other motion groups held still. `tools/evidence.py --capture` sends the two validation logs to `out`, checks camera clearance, compares the renderers and replays all 28 winter images. Omit `--capture` to recheck the existing logs. For the film and wallpaper checks see [media reproduction](WALLPAPER.md).

Optional stress passes are enabled by setting `ASTRA_STRESS_LOOP=1` for a full 2,904-submission loop or `ASTRA_ANCHOR_SCAN=1` for 80 seconds of repeated cuts when invoking `.\.build\release\astra-gpu-tests.exe .build/release/shaders`. Unset them for ordinary test runs. Check [RT-64 results](../benchmarks/rt64/README.md) for the meaning and limits of each measurement.

## Linux

The tested Linux package is an x86-64 CPU build compiled with GCC 14.2 in WSL on a recent Debian-based system. Check library compatibility using `ldd ./ascii-render`. The binary uses glibc symbols through 2.38 and libstdc++ symbols through GLIBCXX_3.4.32. Building on the destination distribution is preferable for older runtimes.

```sh
python3 tools/bootstrap.py --cpu-only
make -f tools/posix.mk -j2 check
.build/posix/ascii-render terminal --fps 24
.build/posix/ascii-render validate --backend cpu
```

This path uses GNU Make, a C++20 compiler, pthreads and Python. It runs the core, import, lighting, megastructure, observatory, cavern, command, export and POSIX PTY suites. For a CMake build use the same `cpu` configure/build/test commands shown above. For the headless CPU and shader CI path use `bash tools/ci.sh --offline` with CMake, Ninja, GCC, Python, spirv-tools and optionally FFmpeg installed. Omit `--offline` in a clean repository without archives. The included workflow targets Ubuntu 24.04. GPU tests can skip when the runner lacks ray queries.

The Linux desktop configuration additionally needs X11 and OpenGL development headers, for example `xorg-dev` and `libgl1-mesa-dev`, and a working display and driver. The Linux desktop and hardware backend were not verified here. The Windows x64 package is the primary desktop build.

## Packaging

Start with a release build using `-Publish`. Make the Windows download with the following commands.

```powershell
python tools/package.py --desktop-only
Expand-Archive -LiteralPath dist/Astra-2.1.0-Windows-x64.zip -DestinationPath dist
python tools/verify_install.py dist/Astra-2.1.0-Windows-x64 --vulkan
```

Omit `--vulkan` on a CPU-only machine. The archive places the app next to `Runtime`, a quick guide, an example import and per-file hashes. The packaging script checks the built-in camera index, all three motion streams and the native shaders. The verifier checks digests and cell streams, exercises out-of-directory launches, registers a temporary imported library entry and replays a sample. Pass `--gallery dist/Astra-2.1.0-Gallery` after extracting the matching optional gallery to include all grid replays and ANSI checks. You can also verify the published 2.0 gallery by passing its directory. Use a new extraction directory when testing another build.

The other packaging modes need the gallery and wallpaper data. Copy those folders from the [matching gallery](GALLERY.md) into the source tree, or render them using `python tools/art.py --gallery --stills` and `python tools/art.py --scene rt64 --gallery --stills`. Add `python tools/art.py --scene crystal-cavern --gallery --stills` for Selenite. The gallery packager includes its 24 prints and four wallpapers when the complete set is present. The two live captures belong in `benchmarks/rt64/frames`. Their times depend on actual presentation. Keep the PNG, text, index and grid together if refreshing them.

- `python tools/package.py --gallery-only` assembles the optional stills.
- `python tools/package.py --release-only` assembles the Windows and gallery ZIPs plus their combined SHA-256 file.
- `python tools/package.py --source-only` builds a source archive with the pinned native dependencies. Stage the validation archives first with `python tools/bootstrap.py --validation`. .NET tooling and NuGet caches stay external.
- Without a mode switch, the script also includes a full Windows development package and, when available, the Linux CPU executable. These additional archives are for local distribution.

Use `--overwrite` to replace existing archives. Stable entry order, ownership and timestamps keep packaging consistent. Compiler and link metadata can still change the output. Use the checksums published with the matching release. Graphics drivers and FFmpeg remain external. See [media reproduction](WALLPAPER.md) for film and wallpaper recipes.
