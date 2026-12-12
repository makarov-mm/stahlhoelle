cmake_minimum_required(VERSION 3.26)
project(Verhaengnis LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")

file(GLOB_RECURSE game_sources CONFIGURE_DEPENDS src/*.cpp)
list(FILTER game_sources EXCLUDE REGEX "/src/(platform/windows|render/vulkan)/")
add_executable(Verhaengnis ${game_sources} tests/CampaignCheck.cpp third_party/stb_vorbis.c)
target_include_directories(Verhaengnis PRIVATE src "${CMAKE_CURRENT_SOURCE_DIR}")
set(resource_dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
file(GLOB shader_headers CONFIGURE_DEPENDS shaders/*.h shaders/*.glsl)

if(APPLE)
    enable_language(OBJCXX)
    set_target_properties(Verhaengnis PROPERTIES OBJCXX_STANDARD 23 OBJCXX_STANDARD_REQUIRED YES
        MACOSX_BUNDLE TRUE MACOSX_BUNDLE_GUI_IDENTIFIER "com.makarov.verhaengnis"
        MACOSX_BUNDLE_BUNDLE_NAME "Verhängnis")
    set(resource_dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Verhaengnis.app/Contents/Resources")
    set(shader_args -DMETAL_BACKEND=1)
    find_package(SDL3 CONFIG REQUIRED)
    find_package(PNG REQUIRED)
    find_program(GLSLANG NAMES glslangValidator glslang REQUIRED)
    find_program(SPIRV_CROSS spirv-cross REQUIRED)
    target_sources(Verhaengnis PRIVATE src/platform/macos/Window.mm src/render/metal/MetalRenderer.mm)
    target_compile_options(Verhaengnis PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
    target_link_libraries(Verhaengnis PRIVATE SDL3::SDL3 PNG::PNG "-framework Foundation" "-framework Metal" "-framework QuartzCore" "-framework CoreGraphics" "-framework CoreText")
    set(stages trace.comp bvh.comp water.comp display.comp)
elseif(WIN32)
    find_package(Vulkan REQUIRED COMPONENTS glslangValidator)
    set(GLSLANG Vulkan::glslangValidator)
    target_sources(Verhaengnis PRIVATE src/platform/windows/Window.cpp
        src/render/vulkan/Renderer.cpp src/render/vulkan/Swapchain.cpp
        src/render/vulkan/Vulkan.cpp src/render/vulkan/VulkanContext.cpp)
    target_link_libraries(Verhaengnis PRIVATE Vulkan::Vulkan windowscodecs winmm shell32 ole32 uuid)
    target_compile_definitions(Verhaengnis PRIVATE UNICODE _UNICODE)
    set_target_properties(Verhaengnis PROPERTIES WIN32_EXECUTABLE ON)
    if(MSVC)
        target_compile_options(Verhaengnis PRIVATE /utf-8 "$<$<COMPILE_LANGUAGE:CXX>:/std:c++latest;/W4>")
        if(CMAKE_GENERATOR MATCHES "^Visual Studio")
            # Keep the resource projects on one MSBuild node. Sandboxed workers can
            # stall connecting to its named pipe. Use the requested parallelism in cl.exe.
            set_target_properties(Verhaengnis PROPERTIES
                VS_GLOBAL_BuildInParallel false
                VS_GLOBAL_CL_MP true
                VS_GLOBAL_CL_MPCount "$(MSBuildNodeCount)")
            # --clean-first invokes the solution directly, bypassing project settings.
            if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_CURRENT_BINARY_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
                configure_file(cmake/VisualStudioClean.targets
                    "${CMAKE_CURRENT_BINARY_DIR}/after.${PROJECT_NAME}.sln.targets" COPYONLY)
            endif()
        endif()
    elseif(MINGW)
        target_compile_definitions(Verhaengnis PRIVATE _WIN32_WINNT=0x0A00 NTDDI_VERSION=0x0A000003)
        target_link_options(Verhaengnis PRIVATE -municode)
    endif()
    set(stages raygen.rgen closesthit.rchit miss.rmiss shadow.rmiss bvh.comp water.comp display.comp)
else()
    message(FATAL_ERROR "Choose macOS (Metal) or Windows (Vulkan)")
endif()

get_target_property(game_files Verhaengnis SOURCES)
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${game_files})

# Warnings for the game's own sources; the bundled decoder is third-party C.
if(NOT MSVC)
    target_compile_options(Verhaengnis PRIVATE "$<$<COMPILE_LANGUAGE:CXX,OBJCXX>:-Wall;-Wextra>")
endif()
set_source_files_properties(third_party/stb_vorbis.c PROPERTIES COMPILE_OPTIONS "$<IF:$<C_COMPILER_ID:MSVC>,/w,-w>")

set(shader_dir "${resource_dir}/shaders")
foreach(stage IN LISTS stages)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${stage}")
    if(APPLE)
        set(spv_dir "${CMAKE_BINARY_DIR}/spirv/$<CONFIG>")
    else()
        set(spv_dir "${shader_dir}")
    endif()
    set(spv "${spv_dir}/${stage}.spv")
    # Hardware ray tracing needs SPIR-V 1.4 (Vulkan 1.2); the compute tracer runs on any Vulkan 1.1 GPU.
    if(stage MATCHES "\\.(rgen|rchit|rmiss)$" OR stage STREQUAL "trace.comp")
        set(target_env vulkan1.2)
    else()
        set(target_env vulkan1.1)
    endif()
    add_custom_command(OUTPUT "${spv}" COMMAND ${CMAKE_COMMAND} -E make_directory "${spv_dir}" "${shader_dir}"
        COMMAND ${GLSLANG} --target-env ${target_env} -V ${shader_args} "${source}" -o "${spv}"
        DEPENDS "${source}" ${shader_headers} VERBATIM)
    if(APPLE)
        set(msl "${shader_dir}/${stage}.metal")
        add_custom_command(OUTPUT "${msl}" COMMAND ${SPIRV_CROSS} "${spv}" --msl --msl-version 24000
            --msl-decoration-binding --output "${msl}" DEPENDS "${spv}" VERBATIM)
        list(APPEND shaders "${msl}")
    else()
        list(APPEND shaders "${spv}")
    endif()
endforeach()
add_custom_target(game_shaders DEPENDS ${shaders})
add_custom_target(game_assets COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/assets" "${resource_dir}/assets")
add_dependencies(Verhaengnis game_shaders game_assets)
include(CTest)
if(BUILD_TESTING)
    add_test(NAME campaign COMMAND Verhaengnis --check-campaign)
    add_test(NAME deathmatch COMMAND Verhaengnis --check-deathmatch)
endif()
