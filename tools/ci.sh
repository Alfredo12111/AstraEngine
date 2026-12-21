#!/usr/bin/env bash
# Linux CI, from the project or its parent workspace. Ubuntu 24.04.
set -euo pipefail
cd "$(dirname "$0")/.."
jobs="${JOBS:-3}"
python3 tools/bootstrap.py "$@"
cmake --preset cpu
cmake --build --preset cpu --parallel "$jobs"
ctest --preset cpu --output-on-failure
cmake -S .deps/glslang-15.1.0 -B .build/shader-tools -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DENABLE_OPT=OFF -DENABLE_HLSL=OFF \
    -DENABLE_SPVREMAPPER=OFF -DGLSLANG_TESTS=OFF -DBUILD_EXTERNAL=OFF \
    -DENABLE_GLSLANG_BINARIES=ON
cmake --build .build/shader-tools --target glslang-standalone --parallel "$jobs"
cmake --preset rt
cmake --build --preset rt --parallel "$jobs"
ctest --preset rt --output-on-failure
.build/rt/ascii-render validate --backend cpu --columns 140 --rows 50
.build/rt/ascii-render terminal --backend cpu --single-frame --no-color --columns 100 --rows 38 > .build/frame.txt
.build/rt/ascii-render library
.build/rt/ascii-render validate --backend cpu --scene rt64 --columns 100 --rows 38
.build/rt/ascii-render terminal --backend cpu --scene rt64 --time 36 --single-frame --no-color --columns 100 --rows 38 > .build/rt64-frame.txt
.build/rt/ascii-render validate --backend cpu --scene crystal-cavern --columns 100 --rows 38
.build/rt/ascii-render terminal --backend cpu --scene crystal-cavern --preset spring --single-frame --no-color --columns 100 --rows 38 > .build/cavern-frame.txt
