# New Nintendo 3DS port layer

## Current implementation

- libctru application lifecycle and top-screen framebuffer presentation.
- New Nintendo 3DS button mapping to PC Engine controls.
- Upstream decompiled game program activated through `decomp_program`.
- NDSP stereo PCM output at the upstream 44.1 kHz sample rate.
- PC Engine backup RAM loaded from and saved to SD storage.
- ARMv6K coroutine context switching for the New 3DS ARM11 CPU.
- CMake target and GitHub Actions build workflow for a homebrew `.3dsx` artifact.

## Build

Install devkitPro with devkitARM, libctru, citro3d and 3ds-cmake. Clone this repository with submodules:

```sh
git clone --recurse-submodules https://github.com/IIR4/RondoRecomp-3DS.git
cmake -S port3ds -B build-3ds -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/3DS.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-3ds --target rondo3ds
```

GitHub Actions is configured to build the `.3dsx` and publish it as an artifact. The ARMv6K coroutine implementation is specific to the New 3DS target and replaces the upstream x86-64/AArch64 implementation in the build.

## SD card layout

Put your own legally obtained disc image and its referenced track files in:

`sdmc:/3ds/RondoRecomp/`

The launcher currently opens a CUE sheet named `game.cue`. Keep every track file referenced by that CUE sheet alongside it. Although the upstream PC Engine runtime can read CHD images, this launcher currently expects the path `game.cue`; CHD autodetection is not yet implemented.

The BRAM save is stored as `save.bram` in the same directory. No game disc image, BIOS, or other copyrighted game assets are included.

## Still outstanding

- CIA packaging and install testing.
- Touch-screen menus, configurable controls, and settings.
- Robust suspend/resume and error recovery.
- GPU-accelerated scaling and frame-time profiling.
- Real New Nintendo 3DS testing, compatibility testing and performance measurements.

60 FPS is not claimed until it is measured consistently on real hardware.
