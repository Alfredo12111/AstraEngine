cmake_minimum_required(VERSION 3.24)
project(AstraEngine VERSION 2.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(ASTRA_GPU "Vulkan 1.3 ray query and GPU ASCII" OFF)
option(ASTRA_DESKTOP "Native GLFW presentation and inspector" OFF)
option(ASTRA_SANITIZERS "Run with memory error instrumentation" OFF)
option(ASTRA_SCALAR_BVH "Force scalar traversal for comparison" OFF)
include(CTest)
find_package(Threads REQUIRED)
set(D "${CMAKE_CURRENT_SOURCE_DIR}/.deps")
if(NOT EXISTS "${D}/json.hpp")
  message(FATAL_ERROR "Run python tools/bootstrap.py first")
endif()
add_library(astra_formats STATIC engine/assets/libraries.cpp)
target_include_directories(astra_formats SYSTEM PUBLIC "${D}/stb-f0569113c93ad095470c54bf34a17b36646bbbb5" "${D}/cgltf-1.15")
target_compile_definitions(astra_formats PRIVATE _CRT_SECURE_NO_WARNINGS)
if(ASTRA_SANITIZERS)
  if(MSVC)
    target_compile_options(astra_formats PRIVATE /fsanitize=address /Z7)
  else()
    target_compile_options(astra_formats PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  endif()
endif()
add_library(astra STATIC
  scenes/orbital-megastructure/factory.cpp scenes/orbital-megastructure/cage.cpp
  scenes/orbital-megastructure/spindle.cpp scenes/orbital-megastructure/railway.cpp
  scenes/orbital-megastructure/decks.cpp scenes/orbital-megastructure/trusses.cpp
  scenes/orbital-megastructure/tours.cpp
  engine/environment/climate.cpp engine/environment/botany.cpp engine/geometry/exterior.cpp scenes/rt64/site.cpp scenes/rt64/reflector.cpp scenes/rt64/bearings.cpp
  scenes/rt64/van.cpp
  scenes/rt64/utilities.cpp
  scenes/rt64/abandoned.cpp
  scenes/rt64/works.cpp
  scenes/rt64/aircraft.cpp
  scenes/rt64/duga.cpp
  scenes/rt64/monument.cpp
  scenes/rt64/forest.cpp
  scenes/rt64/land.cpp
  engine/environment/hydrology.cpp
  engine/geometry/geology.cpp
  engine/geometry/mineral.cpp
  scenes/crystal-cavern/basin.cpp
  scenes/crystal-cavern/minerals.cpp
  scenes/crystal-cavern/passages.cpp
  scenes/crystal-cavern/reef.cpp
  scenes/crystal-cavern/water.cpp
  scenes/crystal-cavern/cameras.cpp
  engine/core/performance.cpp engine/animation/clearance.cpp engine/scene/world.cpp engine/scene/project.cpp engine/geometry/builder.cpp scenes/studio.cpp
  engine/ascii/grid.cpp engine/ascii/mapper.cpp engine/render/cpu/bvh.cpp engine/assets/import.cpp
  engine/render/cpu/cpu.cpp engine/render/lighting.cpp engine/platform/output.cpp engine/platform/pacer.cpp engine/platform/ffmpeg.cpp apps/export.cpp apps/archive.cpp apps/preview.cpp apps/studio_link.cpp apps/library.cpp apps/config.cpp apps/app.cpp apps/terminal/terminal.cpp
)
target_include_directories(astra PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(astra SYSTEM PUBLIC "${D}" "${D}/stb-f0569113c93ad095470c54bf34a17b36646bbbb5" "${D}/cgltf-1.15")
target_link_libraries(astra PUBLIC Threads::Threads astra_formats)
if(WIN32)
  target_sources(astra PRIVATE engine/platform/win_video.cpp)
  target_link_libraries(astra PRIVATE mfuuid ole32)
endif()
target_compile_definitions(astra PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
function(astra_checks name)
  if(MSVC)
    target_compile_options(${name} PRIVATE /W4 /permissive- /utf-8 /EHsc /wd4324)
    if(ASTRA_SANITIZERS)
      target_compile_options(${name} PRIVATE /fsanitize=address /Z7)
    endif()
  else()
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    if(ASTRA_SANITIZERS)
      target_compile_options(${name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
      target_link_options(${name} PUBLIC -fsanitize=address,undefined)
    endif()
  endif()
endfunction()
astra_checks(astra)
if(ASTRA_SCALAR_BVH)
  target_compile_definitions(astra PUBLIC ASTRA_SCALAR_BVH)
endif()
if(ASTRA_GPU)
  include(cmake/vulkan.cmake)
endif()
if(ASTRA_DESKTOP)
  include(cmake/desktop.cmake)
endif()
add_executable(ascii-render apps/cli/main.cpp apps/cli/benchmark.cpp)
if(WIN32 AND MSVC AND ASTRA_DESKTOP)
  target_sources(ascii-render PRIVATE apps/desktop/compat.manifest)
endif()
target_link_libraries(ascii-render PRIVATE astra)
astra_checks(ascii-render)
# Data is an explicit build dependency so an incremental JSON edit reaches the executable.
file(GLOB_RECURSE data_files CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
  "assets/fonts/*" "assets/models/*" "assets/library/*" "examples/*.astra" "presets/*.json" "scenes/*.json")
set(runtime_data)
foreach(file IN LISTS data_files)
  set(dst "${CMAKE_CURRENT_BINARY_DIR}/${file}")
  get_filename_component(dir "${dst}" DIRECTORY)
  add_custom_command(OUTPUT "${dst}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${dir}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/${file}" "${dst}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${file}" VERBATIM)
  list(APPEND runtime_data "${dst}")
endforeach()
add_custom_target(astra_data ALL DEPENDS ${runtime_data})
add_dependencies(ascii-render astra_data)
if(BUILD_TESTING)
  if(ASTRA_GPU)
    add_executable(astra-gpu-tests tests/gpu.cpp)
    target_link_libraries(astra-gpu-tests PRIVATE astra)
    astra_checks(astra-gpu-tests)
    add_test(NAME gpu COMMAND astra-gpu-tests "${CMAKE_CURRENT_BINARY_DIR}/shaders")
    set_tests_properties(gpu PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" SKIP_RETURN_CODE 77)
  endif()
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_test(NAME output COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/exports.py" "$<TARGET_FILE:ascii-render>" cpu)
    add_test(NAME cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.py" "$<TARGET_FILE:ascii-render>")
    set_tests_properties(output cli PROPERTIES TIMEOUT 420)
    if(ASTRA_SANITIZERS)
      # Every preset compiles the full scene and builds its BVH from scratch.
      # Instrumented builds can spend over a minute in just one such process.
      set_tests_properties(cli PROPERTIES TIMEOUT 1200 ENVIRONMENT "ASTRA_TEST_SANITIZED=1")
    endif()
    if(UNIX)
      add_test(NAME posix COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/posix.py" "$<TARGET_FILE:ascii-render>")
      set_tests_properties(posix PROPERTIES TIMEOUT 60)
    endif()
  endif()
  add_executable(astra-import-tests tests/import.cpp)
  target_link_libraries(astra-import-tests PRIVATE astra)
  astra_checks(astra-import-tests)
  add_test(NAME import COMMAND astra-import-tests)
  add_executable(astra-scene-tests tests/meridian.cpp)
  target_link_libraries(astra-scene-tests PRIVATE astra)
  astra_checks(astra-scene-tests)
  add_test(NAME meridian COMMAND astra-scene-tests)
  add_executable(astra-cavern-tests tests/cavern.cpp)
  target_link_libraries(astra-cavern-tests PRIVATE astra)
  astra_checks(astra-cavern-tests)
  add_test(NAME cavern COMMAND astra-cavern-tests)
  set_tests_properties(cavern PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" TIMEOUT 360)
  add_executable(astra-rt64-tests tests/observatory.cpp)
  target_link_libraries(astra-rt64-tests PRIVATE astra)
  astra_checks(astra-rt64-tests)
  add_test(NAME rt64 COMMAND astra-rt64-tests)
  set_tests_properties(rt64 PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" TIMEOUT 360)
  add_executable(astra-quality-tests tests/quality.cpp)
  target_link_libraries(astra-quality-tests PRIVATE astra)
  astra_checks(astra-quality-tests)
  add_test(NAME quality COMMAND astra-quality-tests)
  set_tests_properties(quality PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
  add_executable(astra-tests tests/core.cpp)
  target_link_libraries(astra-tests PRIVATE astra)
  astra_checks(astra-tests)
  add_test(NAME core COMMAND astra-tests)
  set_tests_properties(core PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
