# kzbridge.dll: kzvu.lib + kzipu.lib (MSVC static libraries) behind a C interface, so a game compiled by llvm-mingw
# can use them (stop 74). Build with MSVC after kzvu and kzipu (scripts/fetch_pcsx2.ps1):
#   cmake -S runtime/kzbridge -B out/kzbridge -A x64 && cmake --build out/kzbridge --config Release
cmake_minimum_required(VERSION 3.21)
project(kzbridge CXX)
set(CMAKE_CXX_STANDARD 20)

set(DOC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(KZB_KZVU_LIB "${DOC_ROOT}/out/kzvu/Release/kzvu.lib" CACHE FILEPATH "kzvu.lib")
set(KZB_KZIPU_LIB "${DOC_ROOT}/out/kzipu/Release/kzipu.lib" CACHE FILEPATH "kzipu.lib")

add_library(kzbridge SHARED kzbridge.cpp)
target_include_directories(kzbridge PRIVATE "${DOC_ROOT}/external/kzvu/include" "${DOC_ROOT}/external/kzipu/include")
target_link_libraries(kzbridge PRIVATE "${KZB_KZVU_LIB}" "${KZB_KZIPU_LIB}" pathcch)
