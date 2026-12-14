# DoC Recomp.exe: the player's launcher (installer plan step 2, stop 76). It builds the game from the release payload
# on the first start (a window with the step, a progress bar and the log's last lines), then starts doc_recomp.exe.
# Built here with MSVC and shipped prebuilt in the payload (scripts\make_payload.ps1):
#   cmake -S launcher -B out/launcher -A x64 && cmake --build out/launcher --config Release
cmake_minimum_required(VERSION 3.21)
project(doc_launcher C CXX RC)
# The port's version, one place for the launcher, the installer and the payload (stop 79).
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION")
file(STRINGS ../VERSION DOC_VERSION LIMIT_COUNT 1)
string(STRIP "${DOC_VERSION}" DOC_VERSION)
if(NOT DOC_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
    message(FATAL_ERROR "VERSION must be three numbers, like 0.1.1")
endif()
file(CONFIGURE OUTPUT doc_version_numbers.h CONTENT [[
#define DOC_VERSION "@DOC_VERSION@"
#define DOC_VERSION_W L"@DOC_VERSION@"
#define DOC_VERSION_NUMBERS @CMAKE_MATCH_1@,@CMAKE_MATCH_2@,@CMAKE_MATCH_3@,0
]] @ONLY)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Static C++ runtime: the launcher must start on a PC that has nothing installed yet.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_executable(doc_launcher WIN32
    doc_launcher.cpp
    hardware_check.cpp
    log_report.cpp
    log_sender.cpp
    steam_shortcut.cpp
    unpack.cpp
    update_check.cpp
    third_party/miniz/miniz.c
    ../runtime/iso9660.cpp
    doc_launcher.rc)
set_target_properties(doc_launcher PROPERTIES OUTPUT_NAME "DoC Recomp")
target_include_directories(doc_launcher PRIVATE ../runtime "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(doc_launcher PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(doc_launcher PRIVATE /utf-8 /W3)
# The manifest is in the .rc (common controls 6, DPI aware, no admin rights).
target_link_options(doc_launcher PRIVATE /MANIFEST:NO)
target_link_libraries(doc_launcher PRIVATE comctl32 comdlg32 shell32 winhttp bcrypt d3d11 dxgi dwmapi uxtheme)

# Checks of what goes into a log that is sent (stop 80): out/launcher/Release/log_report_test.exe
add_executable(log_report_test log_report_test.cpp log_report.cpp)
target_compile_definitions(log_report_test PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(log_report_test PRIVATE /utf-8 /W3)

# The launcher's own unpacker and folder move (0.1.4): out/launcher/Release/unpack_test.exe
#   unpack_test unpack <archive> <folder>   |   unpack_test move <from> <to> [hold|lock] [seconds]
add_executable(unpack_test unpack_test.cpp unpack.cpp third_party/miniz/miniz.c)
target_compile_definitions(unpack_test PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(unpack_test PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/utf-8 /W3>)
set_source_files_properties(third_party/miniz/miniz.c PROPERTIES COMPILE_OPTIONS /wd4005) # WIN32_LEAN_AND_MEAN twice
