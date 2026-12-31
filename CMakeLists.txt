# trapteamrecomp - ReXGlue Recompiled Project
#
# SDK boilerplate lives in generated/rexglue.cmake.

cmake_minimum_required(VERSION 3.25)
project(trapteamrecomp LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build the SDK from the pinned submodule when present; otherwise generated/rexglue.cmake falls back
# to an installed SDK found through find_package. Pass -DREXSDK_DIR=<path> to use another checkout.
if(NOT REXSDK_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/rexglue-sdk/CMakeLists.txt")
    set(REXSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/rexglue-sdk" CACHE PATH
        "Path to the rexglue-sdk source tree" FORCE)
endif()

# Vulkan next to D3D12 (the SDK leaves it off on Windows): gpu_backend = "vulkan" picks it; D3D12
# stays the default (as in SwapForceRecomp, where both ran about equally fast).
set(REXGLUE_USE_VULKAN ON CACHE BOOL "Enable Vulkan graphics backend")
# The SDK's native Vulkan renderer (rexgpu-native.dll, by mitch030504, SDK PR #4) next to the Xenos one, picked with
# gpu_backend = "native" (F4 > Frame rate > Graphics interface). A normal variable, not the cache: the SDK's
# option() keeps it (CMP0077), so an older build folder's cached OFF doesn't win.
set(REXGLUE_BUILD_NATIVE_GPU ON)

# Builds keep no path of the machine they were made on: the source folder is mapped away in
# __FILE__ (the logs' source locations) and the debug info, for every target here and in the SDK and
# the library. The setups on GitHub Releases are passed on (checked: no user folder left in the exe
# and its DLLs).
add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:-ffile-prefix-map=${CMAKE_SOURCE_DIR}/=>")

# Profile-guided optimization, off unless asked for (thirdparty/skylanders-portal/cmake/pgo.cmake:
# SKYLANDERS_PGO=generate for training runs, SKYLANDERS_PGO_PROFILE=<profile> for the optimized
# build); before the SDK, so its targets get it too.
include(thirdparty/skylanders-portal/cmake/pgo.cmake)

include(generated/rexglue.cmake)

# Portal of Power support (thirdparty/skylanders-portal, shared with other Skylanders recomps).
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/skylanders-portal/CMakeLists.txt")
    message(FATAL_ERROR "thirdparty/skylanders-portal is missing. Run: git submodule update --init --recursive")
endif()
add_subdirectory(thirdparty/skylanders-portal)

# Recompiled code is generated from the user's own default.xex and is not in the repository.
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/generated/default/sources.cmake")
    message(WARNING
        "No recompiled code yet (generated/default/sources.cmake is missing).\n"
        "  1. Put your extracted game disc in rom/ (rom/default.xex must exist).\n"
        "  2. Run:  cmake --build --preset <preset> --target trapteamrecomp_codegen\n"
        "  3. Re-run:  cmake --preset <preset>\n"
        "  4. Build:  cmake --build --preset <preset>\n"
        "See README.md.")
endif()

# Sources
set(TRAPTEAMRECOMP_SOURCES
    src/main.cpp
    src/game/controller_picture.cpp
    src/game/kernel_stubs.cpp
    src/game/level_frame_cap.cpp
    src/game/player_health.cpp
    src/game/portal_prompt_watch.cpp
    src/game/game_fonts.cpp
    src/game/game_text.cpp
    src/game/toy_hats.cpp
    src/game/toy_portraits.cpp
    src/game/toy_upgrades.cpp
    src/localization.cpp
    src/settings_pages.cpp
    src/hooks/attribute_cheats_hook.cpp
    src/hooks/ball_pull_hook.cpp
    src/hooks/train_fight_hook.cpp
    src/hooks/figure_intro_hook.cpp
    src/hooks/frame_step_hook.cpp
    src/hooks/frame_time_hook.cpp
    src/hooks/fxaa_scale_hook.cpp
    src/hooks/gem_mark_hook.cpp
    src/hooks/intro_skip_hook.cpp
    src/hooks/level_finish_hook.cpp
    src/hooks/multiplier_cheats_hook.cpp
    src/hooks/nightmare_hook.cpp
    src/hooks/physics_rest_hook.cpp
    src/hooks/photo_marks_hook.cpp
    src/hooks/photo_mode_hook.cpp
    src/hooks/photo_walls_hook.cpp
    src/hooks/post_effects_hook.cpp
    src/hooks/save_now_hook.cpp
    src/hooks/scene_size_hook.cpp
    src/hooks/seller_hook.cpp
    src/hooks/shop_store_hook.cpp
    src/hooks/portal_mixer.cpp
    src/hooks/slide_hook.cpp
    src/hooks/turn_step_hook.cpp
    src/hooks/ultrawide_hook.cpp
    src/hooks/script_cheats_hook.cpp
    src/hooks/soul_gem_hook.cpp
    src/hooks/speaker_codec_hook.cpp
    src/hooks/water_ripple_hook.cpp
    src/hooks/where_hook.cpp
    src/hooks/player_place_hook.cpp
)

if(WIN32)
    add_executable(trapteamrecompiled WIN32 ${TRAPTEAMRECOMP_SOURCES})
else()
    add_executable(trapteamrecompiled ${TRAPTEAMRECOMP_SOURCES})
endif()

rexglue_setup_target(trapteamrecompiled GPU_PLUGINS xenos native)

# The developer kit (a separate private repository, tsapZ/SkylandersDevKit): level loading and
# level sweeps for test runs. Built only into a developer build folder (a local
# CMakeUserPresets.json preset), never into a release. Off unless SKYLANDERS_DEVKIT_DIR points at
# a checkout of it.
set(SKYLANDERS_DEVKIT_DIR "" CACHE PATH "A checkout of SkylandersDevKit to build in (empty: none)")
if(SKYLANDERS_DEVKIT_DIR)
    include("${SKYLANDERS_DEVKIT_DIR}/games/tt/devkit.cmake")
    skylanders_devkit_add(trapteamrecompiled)
endif()

if(REXSDK_DIR)
    # An installed SDK ships imgui's headers next to its own; an in-tree build must point at them.
    target_include_directories(trapteamrecompiled PRIVATE "${REXSDK_DIR}/thirdparty/imgui")
endif()

# Seed a fresh build dir with the settings-file template. Never overwrites an existing one: the
# in-game F4 Settings overlay saves the user's own changes to this exact file.
if(NOT EXISTS "${CMAKE_BINARY_DIR}/trapteamrecomp.toml")
    file(COPY_FILE "${CMAKE_CURRENT_SOURCE_DIR}/trapteamrecomp.toml.example" "${CMAKE_BINARY_DIR}/trapteamrecomp.toml")
endif()

target_link_libraries(trapteamrecompiled PRIVATE skylanders_portal_rex skylanders_alchemy)
# The exe's icon: the game's logo from the owner's disc (rom/nxeart), made at build time (#9).
skylanders_game_icon(trapteamrecompiled "${CMAKE_CURRENT_SOURCE_DIR}/rom")

# --- Pinned game executable -------------------------------------------------
# The disc check (skylanders-portal src/xex, cmake/game_xex.cmake): the supported discs' SHA-256
# from docs/game/default.xex.sha256 in the game and in trapteamrecomp_xexcheck, the installer's check,
# with their tests.
# The title update has its own exe, trapteamrecompiled_update, built from the USA disc (the only one it patches; its
# code is the PAL disc's) and the update's default.xexp (README, The title update). The game starts it when update\
# beside rom\ holds that update and the disc is the USA one (skylanders-portal src/xex/title_update.h), as
# Imaginators' 1.1.0 does.
skylanders_game_xex(TARGET trapteamrecompiled PREFIX trapteamrecomp TITLE "Skylanders: Trap Team"
                    HASH_FILE "${CMAKE_CURRENT_SOURCE_DIR}/docs/game/default.xex.sha256"
                    UPDATES "trapteamrecompiled_update@53c1e991809b9fa1f803bc65f2c8c24580a04331c72738187ce529c29267888f@44cfea0b2c6f6a5039c66f13c125af01c248e1bed431efd6d79a94763980d04d")
