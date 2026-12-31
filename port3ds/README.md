# 3DS host layer

This directory contains the first libctru host implementation for New Nintendo 3DS.

## Implemented in this initial pass

- libctru application startup and shutdown.
- PCE machine initialization from `sdmc:/3ds/RondoRecomp/game.cue`.
- New 3DS buttons mapped to the PC Engine I/II, Select, Run and direction inputs.
- PCE framebuffer presented on the top screen with aspect-ratio-preserving nearest-neighbour scaling.
- A devkitPro CMake target that links the upstream `pce` and `decomp` libraries and emits a `.3dsx`.

## Not implemented or verified yet

- NDSP audio output (the upstream mixer is 44.1 kHz stereo).
- BRAM persistence and save-state UI.
- Pause/settings menus, touch-screen UI, and suspend/resume handling.
- Frame pacing and performance profiling on New 3DS hardware.
- CIA packaging and installation testing.
- Full playthrough compatibility. A successful compile is not proof that the game runs correctly.

## Build prerequisites

Use devkitPro with devkitARM, libctru, citro3d and the 3DS CMake toolchain. Configure this directory with:

```sh
cmake -S port3ds -B build-3ds -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/3DS.cmake" -DCMAKE_BUILD_TYPE=Release
cmake --build build-3ds --target rondo3ds
```

The upstream repository is a git submodule; clone this repository with submodules enabled.

## Game files

The host expects the player's own disc image and related files under `sdmc:/3ds/RondoRecomp/`. Do not commit or distribute copyrighted game data or BIOS files.

## Performance target

60 FPS is a target, not a measured result. The PCE framebuffer can be as large as 832x256, while the 3DS top screen is 400x240. This initial presenter uses CPU nearest-neighbour scaling; profiling may show that a GPU texture path is needed.
