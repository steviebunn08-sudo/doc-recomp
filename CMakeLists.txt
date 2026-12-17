cmake_minimum_required(VERSION 3.21)
project(doc_recomp CXX C)

# Builds the Dirge of Cerberus executable from:
#   - PS2Recomp's IOP + runtime libraries (external/PS2Recomp, GPL-3.0)
#   - the runtime's standard runner entry point
#   - generated/ (recompiled game code, produced locally by scripts/recomp.*)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PS2X_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/external/PS2Recomp")
set(DOC_GENERATED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/generated" CACHE PATH "Recompiler output directory")

# The disc release this build is for (its serial): config/<serial> says how it is recompiled, runtime/doc_region.h holds
# the addresses the runtime hooks (docs/plans/other-regions.md). One build is for one release: the player's own disc.
set(DOC_REGION "SLUS-21419" CACHE STRING "Disc release: a folder of config/")
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/config/${DOC_REGION}/region.toml")
    message(FATAL_ERROR "DOC_REGION=${DOC_REGION}: no config/${DOC_REGION}/region.toml")
endif()
set(DOC_OVERLAY_DIR "${CMAKE_CURRENT_SOURCE_DIR}/generated_overlays" CACHE PATH "tools/recomp_overlays.py's output")

option(DOC_UNITY_BUILD "Batch generated files into unity translation units (much faster builds)" ON)
set(DOC_UNITY_BATCH_SIZE 64 CACHE STRING "Generated files per unity translation unit")

if(NOT EXISTS "${DOC_GENERATED_DIR}/register_functions.cpp")
    message(FATAL_ERROR
        "No recompiled code in ${DOC_GENERATED_DIR}. "
        "Run scripts/recomp.ps1 (Windows) or scripts/recomp.sh (Linux) first.")
endif()

# Apply our small, tracked changes to PS2Recomp (patches/ps2recomp/*.patch), in order.
# Applied patches are recorded by name in external/PS2Recomp/.applied-patches, so a
# reconfigure skips them. (Reverse-checking each patch on its own isn't enough: when a
# later patch edits the same lines, an applied earlier patch no longer reverse-applies.)
# To re-apply after changing a patch: reset the submodule (git -C external/PS2Recomp
# checkout -- . && git -C external/PS2Recomp clean -fd) and reconfigure.
# Git is looked for only when a patch is still to apply: a release payload (scripts/make_payload.ps1) carries
# PS2Recomp with every patch in and no patches/ folder, and builds without git.
file(GLOB DOC_PS2RECOMP_PATCHES "${CMAKE_CURRENT_SOURCE_DIR}/patches/ps2recomp/*.patch")
list(SORT DOC_PS2RECOMP_PATCHES)
set(DOC_PATCH_STAMP "${PS2X_ROOT}/.applied-patches")
set(DOC_APPLIED_PATCHES "")
if(EXISTS "${DOC_PATCH_STAMP}")
    file(STRINGS "${DOC_PATCH_STAMP}" DOC_APPLIED_PATCHES)
endif()
foreach(patch IN LISTS DOC_PS2RECOMP_PATCHES)
    get_filename_component(patch_name "${patch}" NAME)
    if(patch_name IN_LIST DOC_APPLIED_PATCHES)
        continue()
    endif()
    find_package(Git REQUIRED)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" apply --reverse --check "${patch}"
        WORKING_DIRECTORY "${PS2X_ROOT}"
        RESULT_VARIABLE already_applied OUTPUT_QUIET ERROR_QUIET)
    if(NOT already_applied EQUAL 0)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" apply --whitespace=nowarn "${patch}"
            WORKING_DIRECTORY "${PS2X_ROOT}"
            RESULT_VARIABLE apply_result)
        if(NOT apply_result EQUAL 0)
            message(FATAL_ERROR "Could not apply ${patch} to external/PS2Recomp. "
                "Is the submodule at the pinned commit? Try: git submodule update --init. "
                "If the tree already has these patches but no ${DOC_PATCH_STAMP}, reset the "
                "submodule (see the comment above) so they can be applied in order.")
        endif()
        message(STATUS "Applied ${patch}")
    endif()
    file(APPEND "${DOC_PATCH_STAMP}" "${patch_name}\n")
endforeach()

# Only the runtime-side pieces of PS2Recomp. The standalone tools are built separately.
set(PS2X_BUILD_RECOMP OFF CACHE BOOL "" FORCE)
set(PS2X_BUILD_ANALYZER OFF CACHE BOOL "" FORCE)
set(PS2X_BUILD_TEST OFF CACHE BOOL "" FORCE)
set(PS2X_BUILD_STUDIO OFF CACHE BOOL "" FORCE)
set(PS2X_BUILD_RUNTIME ON CACHE BOOL "" FORCE)
# PS2Recomp turns its very verbose logs on by default. They print several lines per
# frame, each flushed straight to the output, and cost DoC's menu about 60% of the game
# thread (profiled 2026-11-01). Off unless DOC_VERBOSE_LOGS=ON for a debugging session.
option(DOC_VERBOSE_LOGS "Enable PS2Recomp's very verbose (per-call) runtime logs" OFF)
set(PS2X_ENABLE_AGRESSIVE_LOGS ${DOC_VERBOSE_LOGS} CACHE BOOL "" FORCE)
# Stop 78: PS2Recomp's debug panel (ImGui, F1) draws behind PCSX2's GS window, where nobody can see it.
set(PS2X_ENABLE_DEBUG_UI OFF CACHE BOOL "" FORCE)
add_subdirectory("${PS2X_ROOT}" ps2recomp EXCLUDE_FROM_ALL)

# Our runtime additions (direct ISO reading, ...), compiled into PS2Recomp's runtime library.
target_sources(ps2_runtime PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime/iso9660.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime/stall_watchdog.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime/delay_thread.cpp")
target_include_directories(ps2_runtime PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/runtime")

# PS2Recomp is only tested with MSVC, which allows SSE4 intrinsics without flags.
# GCC/Clang need them enabled on the runtime libraries too, not just the game target.
if(NOT MSVC AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
    target_compile_options(ps2_runtime PRIVATE -msse4.1 -mavx)
    target_compile_options(ps2_iop PRIVATE -msse4.1 -mavx)
endif()

file(GLOB DOC_GENERATED_SOURCES CONFIGURE_DEPENDS "${DOC_GENERATED_DIR}/*.cpp")

add_executable(doc_recomp
    "${PS2X_ROOT}/ps2xRuntime/src/main.cpp"
    ${DOC_GENERATED_SOURCES}
)
# Sampling profiler (PS2TK_PROFILE). In the exe, not the runtime library: it is only a
# self-starting object, which the linker would drop from a static library.
target_sources(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/profiler.cpp")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/runtime/profiler.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)

target_include_directories(doc_recomp PRIVATE
    "${DOC_GENERATED_DIR}"
    "${PS2X_ROOT}/ps2xRuntime/src/lib"
    "${PS2X_ROOT}/ps2xRuntime/src/lib/Kernel"
)

target_link_libraries(doc_recomp PRIVATE ps2_runtime)

# Stop 76: the icon (runtime/doc_recomp.rc), for the settings window, the game window and the taskbar.
if(WIN32)
    enable_language(RC)
    target_sources(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/doc_recomp.rc")
endif()

# Code the game loads at runtime (tools/recomp_overlays.py, runtime/overlay_swap.cpp). Without them the boss overlays
# never start: Dragonfly GL stands idle (stop 33). Kept out of the unity batches so they do not shift.
file(GLOB DOC_OVERLAY_SOURCES CONFIGURE_DEPENDS "${DOC_OVERLAY_DIR}/*.cpp")
if(DOC_OVERLAY_SOURCES)
    set(DOC_OVERLAY_SWAP "${CMAKE_CURRENT_SOURCE_DIR}/runtime/overlay_swap.cpp")
    target_sources(doc_recomp PRIVATE ${DOC_OVERLAY_SOURCES} ${DOC_OVERLAY_SWAP})
    set_source_files_properties(${DOC_OVERLAY_SOURCES} ${DOC_OVERLAY_SWAP} PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
    target_include_directories(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime")
    list(LENGTH DOC_OVERLAY_SOURCES DOC_OVERLAY_COUNT)
    message(STATUS "Overlays: ${DOC_OVERLAY_COUNT} files")
else()
    message(WARNING "Nothing in ${DOC_OVERLAY_DIR}: run tools/recomp_overlays.py. Bosses that use overlays will not work.")
endif()

# Stop 74: built by llvm-mingw (not MSVC), the game reaches kzvu and kzipu (MSVC static libraries) through
# kzbridge.dll, their C interface (runtime/kzbridge). Its import library stands in for both .lib files below.
if(NOT MSVC)
    set(DOC_KZBRIDGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/out/kzbridge/Release" CACHE PATH "folder with kzbridge.dll")
    if(EXISTS "${DOC_KZBRIDGE_DIR}/kzbridge.dll")
        set(DOC_KZVU_LIB "${DOC_KZBRIDGE_DIR}/kzbridge.lib")
        set(DOC_KZIPU_LIB "${DOC_KZBRIDGE_DIR}/kzbridge.lib")
        target_sources(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/kzbridge/kzbridge_client.cpp")
        set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/runtime/kzbridge/kzbridge_client.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
        target_include_directories(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/kzbridge")
        add_custom_command(TARGET doc_recomp POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${DOC_KZBRIDGE_DIR}/kzbridge.dll" "$<TARGET_FILE_DIR:doc_recomp>")
        message(STATUS "kzvu/kzipu through kzbridge.dll (${DOC_KZBRIDGE_DIR})")
    endif()
endif()

# Stop 75: pcsx2gs.dll and kzbridge.dll are built with MSVC and need its C++ runtime, which a PC without Visual Studio
# may not have. A release build (scripts/make_payload.ps1) points this at Microsoft's redistributable DLLs, copied
# next to the exe.
set(DOC_MSVC_RUNTIME_DIR "" CACHE PATH "folder with msvcp140.dll and vcruntime140*.dll to copy next to the exe")
if(DOC_MSVC_RUNTIME_DIR)
    file(GLOB DOC_MSVC_RUNTIME_DLLS "${DOC_MSVC_RUNTIME_DIR}/msvcp140*.dll" "${DOC_MSVC_RUNTIME_DIR}/vcruntime140*.dll")
    if(DOC_MSVC_RUNTIME_DLLS)
        add_custom_command(TARGET doc_recomp POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DOC_MSVC_RUNTIME_DLLS} "$<TARGET_FILE_DIR:doc_recomp>")
        message(STATUS "MSVC runtime DLLs will be copied next to the exe (${DOC_MSVC_RUNTIME_DIR})")
    else()
        message(WARNING "No msvcp140*.dll or vcruntime140*.dll in DOC_MSVC_RUNTIME_DIR=${DOC_MSVC_RUNTIME_DIR}")
    endif()
endif()

# PCSX2's VU1 (microVU) through kzvu (KillzoneRecomp, GPL-3.0+; via PS2Recomp-Fixer). Build it first:
#   cmake -S external/kzvu -B out/kzvu -DKZVU_PCSX2_DIR=<PCSX2 646df006a4> && cmake --build out/kzvu --config Release
# (scripts/fetch_pcsx2.ps1 fetches that PCSX2 commit). Without the library the port keeps the VU1 interpreter.
set(DOC_KZVU_LIB "${CMAKE_CURRENT_SOURCE_DIR}/out/kzvu/Release/kzvu.lib" CACHE FILEPATH "kzvu.lib")
if(EXISTS "${DOC_KZVU_LIB}")
    target_sources(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/kzvu_vu1.cpp")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/runtime/kzvu_vu1.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
    target_include_directories(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/external/kzvu/include")
    target_link_libraries(doc_recomp PRIVATE "${DOC_KZVU_LIB}" pathcch)
    # only main.cpp needs the hook; a target-wide define would recompile all generated code
    set_source_files_properties("${PS2X_ROOT}/ps2xRuntime/src/main.cpp" PROPERTIES COMPILE_DEFINITIONS PS2TK_VU1_INSTALL_HOOK=1 SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
    message(STATUS "VU1: PCSX2 microVU through kzvu (${DOC_KZVU_LIB})")
else()
    message(STATUS "VU1: PS2Recomp interpreter (no kzvu.lib at ${DOC_KZVU_LIB})")
endif()

# Small fixes to the game's own code, by replacing guest functions.
target_sources(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/game_fixes.cpp")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/runtime/game_fixes.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
# Stop 52: keyboard and mouse through the game's own USB support (PS2TK_KBM=on); usb_hid_host.cpp is the Win32 side.
target_sources(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/usb_hid.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/runtime/usb_hid_host.cpp")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/runtime/usb_hid.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/runtime/usb_hid_host.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
# Stop 55: the keys of the keyboard-as-controller (W A S D walk, arrows aim; settings.ini key_* lines).
target_sources(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/pad_keys.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/runtime/pad_options.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/runtime/game_controls.cpp")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/runtime/pad_keys.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/runtime/pad_options.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/runtime/game_controls.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
# Stop 47: 16:9 widescreen (PS2TK_WIDESCREEN=on); compiles generated/sub_0040C570_0x40c570.cpp a second time.
target_sources(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/widescreen.cpp")
# Stop 48: the settings window before the game (a static object, like the profiler) and the screen choice.
# Stop 84: the port's own menus in the system's language (the file is UTF-8; MSVC must be told).
target_sources(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/translations.cpp")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/runtime/translations.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
if(MSVC)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/runtime/translations.cpp" PROPERTIES COMPILE_OPTIONS "/utf-8")
endif()
target_sources(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/launcher.cpp")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/runtime/launcher.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
# Stop 80: what crashed, into last-run.log.
target_sources(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/crash_note.cpp")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/runtime/crash_note.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
if(WIN32)
    target_link_libraries(doc_recomp PRIVATE comctl32)
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/runtime/widescreen.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
set_property(SOURCE "${PS2X_ROOT}/ps2xRuntime/src/main.cpp" APPEND PROPERTY COMPILE_DEFINITIONS PS2TK_GAME_FIXES_INSTALL_HOOK=1)

# PCSX2's IPU through kzipu (KillzoneRecomp, GPL-3.0+): the MPEG-2 decoder for the game's movies. Build it first:
#   cmake -S external/kzipu -B out/kzipu -A x64 -DKZIPU_PCSX2_DIR=<PCSX2 646df006a4> "-DKZ_ARCH_FLAG=/arch:AVX2"
#   cmake --build out/kzipu --config Release
# (scripts/fetch_pcsx2.ps1 does both). Without the library the game runs without movies.
set(DOC_KZIPU_LIB "${CMAKE_CURRENT_SOURCE_DIR}/out/kzipu/Release/kzipu.lib" CACHE FILEPATH "kzipu.lib")
if(EXISTS "${DOC_KZIPU_LIB}")
    target_sources(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/kzipu_ipu.cpp")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/runtime/kzipu_ipu.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
    target_include_directories(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/external/kzipu/include")
    target_link_libraries(doc_recomp PRIVATE "${DOC_KZIPU_LIB}")
    set_property(SOURCE "${PS2X_ROOT}/ps2xRuntime/src/main.cpp" APPEND PROPERTY COMPILE_DEFINITIONS PS2TK_IPU_INSTALL_HOOK=1)
    message(STATUS "IPU: PCSX2 IPU through kzipu (${DOC_KZIPU_LIB})")
else()
    message(STATUS "IPU: none, no movies (no kzipu.lib at ${DOC_KZIPU_LIB})")
endif()

# PCSX2's GS (the default renderer; docs/pcsx2gs-plan.md in the toolkit): the bridge from PS2Recomp-Fixer. It loads
# pcsx2gs.dll at run time and falls back to the software GS without it.
option(DOC_PCSX2_GS "Build the PCSX2 GS bridge" ON)
if(DOC_PCSX2_GS AND WIN32)
    file(GLOB DOC_PCSX2GS_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/runtime/pcsx2gs/*.cpp")
    target_sources(doc_recomp PRIVATE ${DOC_PCSX2GS_SOURCES})
    set_source_files_properties(${DOC_PCSX2GS_SOURCES} PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
    target_include_directories(doc_recomp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/pcsx2gs" "${PS2X_ROOT}/ps2xRuntime/include")
    set_property(SOURCE "${PS2X_ROOT}/ps2xRuntime/src/main.cpp" APPEND PROPERTY COMPILE_DEFINITIONS PS2TK_GS_INSTALL_HOOK=1)
    # pcsx2gs.dll and its resources next to the exe (built separately: toolkit docs/pcsx2gs-plan.md)
    set(DOC_PCSX2GS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/out/pcsx2gs/Release" CACHE PATH "folder with pcsx2gs.dll")
    if(EXISTS "${DOC_PCSX2GS_DIR}/pcsx2gs.dll")
        add_custom_command(TARGET doc_recomp POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${DOC_PCSX2GS_DIR}/pcsx2gs.dll" "$<TARGET_FILE_DIR:doc_recomp>"
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${DOC_PCSX2GS_DIR}/resources" "$<TARGET_FILE_DIR:doc_recomp>/resources"
            # Seed the shader cache only once: the game adds to it while it plays (cmake/copy_dir_if_missing.cmake).
            COMMAND ${CMAKE_COMMAND} -DSRC=${DOC_PCSX2GS_DIR}/shadercache_pcsx2 -DDST=$<TARGET_FILE_DIR:doc_recomp>/shadercache_pcsx2
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/copy_dir_if_missing.cmake)
        message(STATUS "GS: pcsx2gs.dll will be copied next to the exe")
    endif()
    # Stop 53: Kenney's Input Prompts (CC0) for the in-game menu's Controls tab, next to the exe.
    add_custom_command(TARGET doc_recomp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/input-prompts"
                "$<TARGET_FILE_DIR:doc_recomp>/resources/input-prompts")
endif()

# The files that include runtime/doc_region.h learn the release (only they: a target-wide define would recompile all the
# generated code). The US one is the header's default and gets no define.
if(NOT DOC_REGION STREQUAL "SLUS-21419")
    string(REPLACE "-" "_" DOC_REGION_ID "${DOC_REGION}")
    foreach(f widescreen game_controls usb_hid game_fixes overlay_swap launcher pcsx2gs/pcsx2gs_glue pcsx2gs/hd_movies)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/runtime/${f}.cpp" APPEND PROPERTY COMPILE_DEFINITIONS DOC_REGION_NOT_US=1 "DOC_REGION_${DOC_REGION_ID}=1")
    endforeach()
    message(STATUS "Disc release: ${DOC_REGION}")
endif()

# register_functions.cpp is one enormous function (~200k lines) that only runs at
# startup. Optimising it exhausts compiler memory, so build it alone, unoptimised.
set(DOC_REGISTRY_CPP "${DOC_GENERATED_DIR}/register_functions.cpp")
set_source_files_properties("${DOC_REGISTRY_CPP}" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
if(MSVC)
    set_source_files_properties("${DOC_REGISTRY_CPP}" PROPERTIES COMPILE_OPTIONS "/Od")
else()
    # clang refuses a precompiled header built at another optimisation level, so no PCH for this one file.
    set_source_files_properties("${DOC_REGISTRY_CPP}" PROPERTIES COMPILE_OPTIONS "-O0;-g0" SKIP_PRECOMPILE_HEADERS ON)
endif()

if(DOC_UNITY_BUILD)
    set_target_properties(doc_recomp PROPERTIES
        UNITY_BUILD ON
        UNITY_BUILD_BATCH_SIZE "${DOC_UNITY_BATCH_SIZE}")
endif()

target_precompile_headers(doc_recomp PRIVATE
    "${PS2X_ROOT}/ps2xRuntime/include/ps2_runtime_macros.h"
    "${PS2X_ROOT}/ps2xRuntime/include/ps2_runtime.h"
    "${PS2X_ROOT}/ps2xRuntime/include/ps2_syscalls.h"
    "${PS2X_ROOT}/ps2xRuntime/include/ps2_stubs.h"
)

if(MSVC)
    target_compile_options(doc_recomp PRIVATE /FS /bigobj)
    # /MAP: function addresses for tools/profile_report.py (written next to the exe).
    target_link_options(doc_recomp PRIVATE "/FORCE:MULTIPLE" "/MAP")
    target_link_libraries(doc_recomp PRIVATE winmm dbghelp)
else()
    target_compile_options(doc_recomp PRIVATE -msse4.1 -mavx)
    # MinGW's headers default to an older Windows; the settings window uses Windows 10's per-monitor DPI calls.
    if(WIN32)
        target_compile_definitions(doc_recomp PRIVATE _WIN32_WINNT=0x0A00 WINVER=0x0A00)
        # MinGW ignores #pragma comment(lib, ...): the libraries the runtime names that way, plus the MSVC list below.
        target_link_libraries(doc_recomp PRIVATE comdlg32 dwmapi dxgi gdiplus ole32 shell32 uxtheme winmm dbghelp)
        # libc++ and libunwind inside the exe, so it needs no llvm-mingw DLLs next to it.
        target_link_options(doc_recomp PRIVATE -static)
        # Stop 78: the function names go into doc_recomp.pdb (for crash reports and the profiler), not into the exe.
        target_link_options(doc_recomp PRIVATE "-Wl,--pdb=doc_recomp.pdb")
    endif()
    target_link_options(doc_recomp PRIVATE "-Wl,--allow-multiple-definition")
endif()

if(COMMAND ps2x_stage_ffmpeg_runtime_dlls)
    ps2x_stage_ffmpeg_runtime_dlls(doc_recomp)
endif()
