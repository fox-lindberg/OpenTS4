# OpenTS4 root CMake configuration (C++20, modular static libraries).
cmake_minimum_required(VERSION 3.20)
project(OpenTS4 VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile commands for tooling and IDE navigation.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(ZLIB REQUIRED)

# Strict warning flags shared across all OpenTS4 targets.
add_library(opents4_warnings INTERFACE)
if(MSVC)
    target_compile_options(opents4_warnings INTERFACE /W4 /permissive-)
else()
    target_compile_options(opents4_warnings INTERFACE -Wall -Wextra -Wpedantic)
endif()

# Layer 0: Foundation utilities (FNV hashing, TGI keys, math/geometry, logging).
add_library(opents4_core STATIC
    src/core/hash.cpp
    src/core/math.cpp
    src/core/trace.cpp
)
target_include_directories(opents4_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(opents4_core PRIVATE opents4_warnings)

# Layer 1: Asset readers (DBPF 2.1, decompression, STBL, RCOL, mesh, DDS, GFX, ResourceManager, Resource.cfg).
add_library(opents4_assets STATIC
    src/assets/architecture.cpp
    src/assets/casp.cpp
    src/assets/clip.cpp
    src/assets/compression.cpp
    src/assets/dbpf.cpp
    src/assets/dbpf_writer.cpp
    src/assets/dds.cpp
    src/assets/geom.cpp
    src/assets/gfx.cpp
    src/assets/ldnb.cpp
    src/assets/lrle.cpp
    src/assets/matd.cpp
    src/assets/mesh_rcol.cpp
    src/assets/objd_index.cpp
    src/assets/rcol.cpp
    src/assets/resource_cfg.cpp
    src/assets/resourceman.cpp
    src/assets/rig.cpp
    src/assets/rle.cpp
    src/assets/stbl.cpp
)
target_include_directories(opents4_assets PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(opents4_assets
    PUBLIC opents4_core
    PRIVATE ZLIB::ZLIB opents4_warnings
)

# Layer 2: Protocol & messaging (_omega bus, _commands registry, protobuf wire codec).
add_library(opents4_protocol STATIC
    src/protocol/commands.cpp
    src/protocol/omega_bus.cpp
    src/protocol/proto_wire.cpp
)
target_include_directories(opents4_protocol PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(opents4_protocol
    PUBLIC opents4_core
    PRIVATE opents4_warnings
)

# Layer 2b: Clean-room Scaleform GFx v15 / SWF parser, .gfx->SWF shim, and optional Ruffle host.
option(OPENTS4_ENABLE_RUFFLE "Link crates/opents4_ruffle staticlib if built" ON)

add_library(opents4_gfx STATIC
    src/gfx/abc_bootstrap.cpp
    src/gfx/abc_parser.cpp
    src/gfx/compacted_font.cpp
    src/gfx/gfx_movie.cpp
    src/gfx/gfx_sprite_atlas.cpp
    src/gfx/gfx_swf_shim.cpp
    src/gfx/ruffle_host.cpp
    src/gfx/swf_stream.cpp
)
target_include_directories(opents4_gfx PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(opents4_gfx
    PUBLIC opents4_assets opents4_core
    PRIVATE ZLIB::ZLIB opents4_warnings
)

set(OPENTS4_RUFFLE_LIB "${CMAKE_CURRENT_SOURCE_DIR}/crates/opents4_ruffle/target/release/libopents4_ruffle.a")
if(OPENTS4_ENABLE_RUFFLE AND EXISTS "${OPENTS4_RUFFLE_LIB}" AND APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "arm64")
    message(STATUS "OpenTS4: linking embedded Ruffle staticlib (${OPENTS4_RUFFLE_LIB})")
    target_compile_definitions(opents4_gfx PUBLIC OPENTS4_WITH_RUFFLE)
    target_link_libraries(opents4_gfx PUBLIC
        "${OPENTS4_RUFFLE_LIB}"
        "-framework Metal"
        "-framework QuartzCore"
        "-framework CoreGraphics"
        "-framework CoreFoundation"
        "-framework Foundation"
        "-framework IOKit"
        "-framework Security"
    )
endif()

# Layer 3a: World & spatial subsystems (_zone, _lot, _terrain, _footprints, _pathing).
add_library(opents4_world STATIC
    src/world/lot.cpp
    src/world/spatial.cpp
    src/world/zone.cpp
)
target_include_directories(opents4_world PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(opents4_world
    PUBLIC opents4_core
    PRIVATE opents4_warnings
)

# Layer 3b: Headless runtime host and optional embedded Python 3.7 shim bridge.
option(OPENTS4_ENABLE_PYTHON37 "Link embedded Python 3.7 for .ts4script shims" OFF)

add_library(opents4_runtime STATIC
    src/runtime/engine_host.cpp
    src/runtime/py_shim_host.cpp
    src/runtime/py_shims/py_mod_core.cpp
    src/runtime/py_shims/py_mod_resourceman.cpp
    src/runtime/py_shims/py_mod_animation.cpp
    src/runtime/py_shims/py_mod_common_types.cpp
    src/runtime/py_shims/py_mod_math_geo.cpp
    src/runtime/py_shims/py_mod_runtime_util.cpp
    src/runtime/py_shims/py_mod_sim_stubs.cpp
    src/runtime/py_shims/py_mod_tuning.cpp
    src/runtime/py_shims/py_mod_world_native.cpp
)
target_include_directories(opents4_runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(opents4_runtime
    PUBLIC opents4_protocol opents4_assets opents4_core
    PRIVATE opents4_warnings
)
if(OPENTS4_ENABLE_PYTHON37)
    set(OPENTS4_PYTHON37_INCLUDE_DIR "" CACHE PATH "Python 3.7 include directory")
    set(OPENTS4_PYTHON37_LIBRARY "" CACHE FILEPATH "Python 3.7 library or framework binary")
    if(OPENTS4_PYTHON37_INCLUDE_DIR AND OPENTS4_PYTHON37_LIBRARY)
        set(OPENTS4_PY_INC "${OPENTS4_PYTHON37_INCLUDE_DIR}")
        set(OPENTS4_PY_LIB "${OPENTS4_PYTHON37_LIBRARY}")
    else()
        find_package(Python3 3.7 REQUIRED COMPONENTS Development)
        set(OPENTS4_PY_INC "${Python3_INCLUDE_DIRS}")
        set(OPENTS4_PY_LIB "${Python3_LIBRARIES}")
    endif()
    target_compile_definitions(opents4_runtime PRIVATE OPENTS4_ENABLE_PYTHON37)
    target_include_directories(opents4_runtime PRIVATE ${OPENTS4_PY_INC})
    target_link_libraries(opents4_runtime PRIVATE ${OPENTS4_PY_LIB})

    # Clean-room Python 3.7 boot harness loading user-owned TS4 archives at runtime.
    add_executable(opents4_pyboot
        tools/opents4_pyboot/main.cpp
    )
    target_link_libraries(opents4_pyboot PRIVATE opents4_runtime opents4_warnings)
endif()

# Layer 3c: Simulation clock & Distributor -> OmegaBus sync loop.
add_library(opents4_sim STATIC
    src/sim/clock.cpp
    src/sim/distributor.cpp
)
target_include_directories(opents4_sim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(opents4_sim
    PUBLIC opents4_world opents4_protocol opents4_core
    PRIVATE opents4_warnings
)

# Layer 4: Camera & rendering helpers (SDL3 viewer).
add_library(opents4_render STATIC
    src/render/camera.cpp
)
target_include_directories(opents4_render PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(opents4_render
    PUBLIC opents4_core
    PRIVATE opents4_warnings
)

# Layer 3d: Audio synthesis & optional SDL3 AudioStream mixer (Milestone B8).
add_library(opents4_audio STATIC
    src/audio/audio_engine.cpp
)
target_include_directories(opents4_audio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(opents4_audio PRIVATE opents4_warnings)

find_package(SDL3 QUIET)
if(SDL3_FOUND)
    target_compile_definitions(opents4_audio PRIVATE OPENTS4_WITH_SDL3_AUDIO)
    target_link_libraries(opents4_audio PRIVATE SDL3::SDL3)
    # Generate embedded MSL header from shaders/*.metal as single source of truth.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene.metal
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui.metal
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/embedded_shaders.hpp.in
    )
    file(READ ${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene.metal OPENTS4_SCENE_MSL)
    file(READ ${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui.metal OPENTS4_UI_MSL)
    configure_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/embedded_shaders.hpp.in
        ${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_shaders.hpp
        @ONLY
    )

    # Hardware-accelerated SDL_GPU (Metal) renderer library shared by viewers.
    add_library(opents4_gpu STATIC
        src/render/gpu_renderer.cpp
        src/render/lot_asset_cache.cpp
        src/render/ui_overlay.cpp
    )
    target_include_directories(opents4_gpu PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
    target_link_libraries(opents4_gpu PUBLIC opents4_render opents4_assets opents4_core SDL3::SDL3 PRIVATE opents4_warnings)

    add_executable(opents4_viewer
        tools/opents4_viewer/main.cpp
        tools/opents4_viewer/auto_discovery.cpp
        tools/opents4_viewer/hud_layer_stack.cpp
        tools/opents4_viewer/hud_overlay.cpp
        tools/opents4_viewer/live_metal_mode.cpp
        tools/opents4_viewer/save_lot_loader.cpp
    )
    target_link_libraries(opents4_viewer PRIVATE opents4_gpu opents4_gfx opents4_audio opents4_assets opents4_render opents4_sim opents4_world opents4_protocol opents4_core SDL3::SDL3 opents4_warnings)

    add_executable(opents4_ui_viewer
        tools/opents4_ui_viewer/main.cpp
    )
    target_link_libraries(opents4_ui_viewer PRIVATE opents4_gfx opents4_assets opents4_core SDL3::SDL3 opents4_warnings)

    add_executable(opents4_mesh_viewer
        tools/opents4_mesh_viewer/main.cpp
    )
    target_link_libraries(opents4_mesh_viewer PRIVATE opents4_gpu opents4_assets opents4_render opents4_core SDL3::SDL3 opents4_warnings)
endif()

# Tool: Headless OpenTS4 runtime console / batch runner.
add_executable(opents4_cli
    tools/opents4_cli/main.cpp
)
target_link_libraries(opents4_cli PRIVATE opents4_runtime opents4_warnings)

# Tool: Read-only DBPF .package inspector CLI.
add_executable(dbpf_inspect
    tools/dbpf_inspect/main.cpp
)
target_link_libraries(dbpf_inspect PRIVATE opents4_assets opents4_core opents4_warnings)

# Tool: Read-only STBL v5 localization lookup CLI.
add_executable(stbl_lookup
    tools/stbl_lookup/main.cpp
)
target_link_libraries(stbl_lookup PRIVATE opents4_assets opents4_core opents4_warnings)

# Automated unit test runner (zero external test framework downloads needed).
enable_testing()
add_executable(opents4_tests
    tests/test_main.cpp
    tests/test_hash.cpp
    tests/test_dbpf.cpp
    tests/test_stbl.cpp
    tests/test_resourceman.cpp
    tests/test_m3.cpp
    tests/test_m4.cpp
    tests/test_m5.cpp
    tests/test_m6.cpp
    tests/test_m7.cpp
    tests/test_m8.cpp
    tests/test_m9.cpp
    tests/test_b1_b6.cpp
    tests/test_b4_b10.cpp
    tests/test_gfx_world.cpp
)
target_include_directories(opents4_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(opents4_tests PRIVATE opents4_gfx opents4_render opents4_audio opents4_sim opents4_runtime opents4_world opents4_protocol opents4_assets opents4_core ZLIB::ZLIB opents4_warnings)
add_test(NAME opents4_tests COMMAND opents4_tests)
