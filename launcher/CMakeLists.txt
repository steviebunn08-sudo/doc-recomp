# DoC Recomp.exe: the player's launcher (installer plan step 2, stop 76). It builds the game from the release payload
# on the first start (a window with the step, a progress bar and the log's last lines), then starts doc_recomp.exe.
# Built here with MSVC and shipped prebuilt in the payload (scripts\make_payload.ps1):
#   cmake -S launcher -B out/launcher -A x64 && cmake --build out/launcher --config Release
cmake_minimum_required(VERSION 3.21)
project(doc_launcher CXX RC)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Static C++ runtime: the launcher must start on a PC that has nothing installed yet.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_executable(doc_launcher WIN32
    doc_launcher.cpp
    hardware_check.cpp
    steam_shortcut.cpp
    ../runtime/iso9660.cpp
    doc_launcher.rc)
set_target_properties(doc_launcher PROPERTIES OUTPUT_NAME "DoC Recomp")
target_include_directories(doc_launcher PRIVATE ../runtime)
target_compile_definitions(doc_launcher PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(doc_launcher PRIVATE /utf-8 /W3)
# The manifest is in the .rc (common controls 6, DPI aware, no admin rights).
target_link_options(doc_launcher PRIVATE /MANIFEST:NO)
target_link_libraries(doc_launcher PRIVATE comctl32 comdlg32 shell32 winhttp bcrypt d3d11 dxgi dwmapi uxtheme)
