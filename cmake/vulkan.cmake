set(HEADERS "${D}/Vulkan-Headers-1.3.296/include")
set(VOLK "${D}/volk-vulkan-sdk-1.3.296.0")
set(VMA "${D}/VulkanMemoryAllocator-3.2.1/include")
add_library(astra_vk_system STATIC "${VOLK}/volk.c" engine/render/vulkan/vma.cpp)
target_include_directories(astra_vk_system SYSTEM PUBLIC "${HEADERS}" "${VOLK}" "${VMA}")
target_compile_definitions(astra_vk_system PUBLIC VK_NO_PROTOTYPES VMA_STATIC_VULKAN_FUNCTIONS=0 VMA_DYNAMIC_VULKAN_FUNCTIONS=1 VMA_VULKAN_VERSION=1003000)
target_compile_definitions(astra PUBLIC ASTRA_GPU)
target_link_libraries(astra PRIVATE astra_vk_system ${CMAKE_DL_LIBS})
target_sources(astra PRIVATE engine/render/vulkan/device.cpp engine/render/vulkan/accel.cpp engine/render/vulkan/renderer.cpp engine/render/vulkan/display.cpp)
find_program(ASTRA_GLSLANG NAMES glslang glslangValidator HINTS "${CMAKE_CURRENT_SOURCE_DIR}/.build/shader-tools/StandAlone" REQUIRED)
find_program(ASTRA_SPIRV_VAL NAMES spirv-val HINTS "${CMAKE_CURRENT_SOURCE_DIR}/.build/validation/bin")
set(SPVDIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${SPVDIR}")
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(module_list)
foreach(module trace history map glyph)
  set(src "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${module}.comp")
  set(spv "${SPVDIR}/${module}.spv")
  set(verify)
  if(ASTRA_SPIRV_VAL)
    set(verify COMMAND "${ASTRA_SPIRV_VAL}" --target-env vulkan1.3 "${spv}")
  endif()
  add_custom_command(OUTPUT "${spv}"
    COMMAND "${ASTRA_GLSLANG}" -V --target-env vulkan1.3 "-I${CMAKE_CURRENT_SOURCE_DIR}/shaders" -o "${spv}" "${src}"
    ${verify}
    DEPENDS "${src}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/shared.glsl" "${CMAKE_CURRENT_SOURCE_DIR}/engine/environment/atmosphere.inl" VERBATIM)
  list(APPEND module_list "${spv}")
  if(NOT module STREQUAL "glyph")
    # One GLSL source per stage. Outdoor shaders keep intermediate ray
    # and weather arithmetic stable when the driver optimizes a pipeline.
    set(stable "${SPVDIR}/${module}.stable.spv")
    set(verify)
    if(ASTRA_SPIRV_VAL)
      set(verify COMMAND "${ASTRA_SPIRV_VAL}" --target-env vulkan1.3 "${stable}")
    endif()
    add_custom_command(OUTPUT "${stable}"
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/precise.py" "${spv}" "${stable}"
      ${verify}
      DEPENDS "${spv}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/precise.py" VERBATIM)
    list(APPEND module_list "${stable}")
  endif()
endforeach()
add_custom_target(astra_spirv ALL DEPENDS ${module_list})
add_dependencies(astra astra_spirv)
