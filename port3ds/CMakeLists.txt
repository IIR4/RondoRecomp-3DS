cmake_minimum_required(VERSION 3.20)
project(RondoRecomp3DS C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)

# This file is configured with devkitPro's 3DS toolchain. The upstream project
# supplies the PCE machine and decompiled game as the pce and decomp targets.
include(3ds)

set(RONDO_UPSTREAM "${CMAKE_CURRENT_LIST_DIR}/../upstream/RondoRecomp")
if(NOT EXISTS "${RONDO_UPSTREAM}/CMakeLists.txt")
  message(FATAL_ERROR "Missing upstream source. Clone with git submodules enabled.")
endif()

add_subdirectory("${RONDO_UPSTREAM}" "${CMAKE_BINARY_DIR}/rondo-upstream")

add_executable(rondo3ds main.c)
target_include_directories(rondo3ds PRIVATE "${RONDO_UPSTREAM}/runtime")
target_compile_options(rondo3ds PRIVATE -O2 -ffunction-sections -fdata-sections)
target_link_options(rondo3ds PRIVATE -Wl,--gc-sections)
target_link_libraries(rondo3ds PRIVATE decomp pce citro3d ctru m)

ctr_create_3dsx(rondo3ds.3dsx rondo3ds)
