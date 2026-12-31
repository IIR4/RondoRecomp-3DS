cmake_minimum_required(VERSION 3.20)
project(RondoRecomp3DS C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)

# Configure with: -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/3DS.cmake
set(RONDO_UPSTREAM "${CMAKE_CURRENT_LIST_DIR}/../upstream/RondoRecomp")
if(NOT EXISTS "${RONDO_UPSTREAM}/CMakeLists.txt")
  message(FATAL_ERROR "Missing upstream source. Clone with git submodules enabled.")
endif()

add_subdirectory("${RONDO_UPSTREAM}" "${CMAKE_BINARY_DIR}/rondo-upstream")

# Upstream coroutine.c supports x86-64 and AArch64 only. New 3DS is ARMv6K,
# so replace that source with the ARM11/VFP context switch implementation.
if(NOT TARGET pce OR NOT TARGET decomp)
  message(FATAL_ERROR "Upstream pce/decomp targets were not created.")
endif()
get_target_property(_pce_sources pce SOURCES)
list(FILTER _pce_sources EXCLUDE REGEX "(^|/)runtime/util/coroutine\\.c$")
set_property(TARGET pce PROPERTY SOURCES "${_pce_sources}")
target_sources(pce PRIVATE "${CMAKE_CURRENT_LIST_DIR}/coroutine_3ds.c")
target_include_directories(pce PRIVATE "${RONDO_UPSTREAM}/runtime/util")

add_executable(rondo3ds main.c)
target_include_directories(rondo3ds PRIVATE
  "${RONDO_UPSTREAM}/runtime"
  "${RONDO_UPSTREAM}/decomp/include"
  "${RONDO_UPSTREAM}/decomp/port")
target_compile_options(rondo3ds PRIVATE -O2 -ffunction-sections -fdata-sections)
target_link_options(rondo3ds PRIVATE -Wl,--gc-sections)
target_link_libraries(rondo3ds PRIVATE decomp pce ctru citro3d m)

ctr_generate_smdh(rondo3ds.smdh
  NAME "RondoRecomp 3DS"
  DESCRIPTION "Castlevania Rondo of Blood homebrew port"
  AUTHOR "IIR4")

ctr_create_3dsx(rondo3ds
  SMDH rondo3ds.smdh)

install(FILES "${CMAKE_CURRENT_BINARY_DIR}/rondo3ds.3dsx" TYPE BIN)
