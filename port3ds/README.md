# New Nintendo 3DS port layer

## Implemented host layer

- libctru application lifecycle and top-screen framebuffer presentation.
- New Nintendo 3DS button mapping to PC Engine controls.
- Upstream decompiled game program activated through `decomp_program`.
- NDSP stereo PCM output at the upstream 44.1 kHz sample rate.
- PC Engine backup RAM loaded from SD, saved through a temporary file, and recovered from a backup if replacement is interrupted.
- Correct fixed-stride source framebuffer addressing and New 3DS column-major BGR8 presentation.
- Bottom-screen status dashboard with live frame-rate estimate.
- Touch and X/Y controls for smooth palette fades and optional widescreen rendering.
- Versioned SD-card settings with validation and backup-safe replacement.
- ARMv6K coroutine context switching for the New 3DS ARM11 CPU.
- CMake cross-build target and GitHub Actions upload of a homebrew `.3dsx` file.

## Build

Install devkitPro with devkitARM, libctru, citro3d and 3ds-cmake. Clone this repository with submodules:

```sh
git clone --recurse-submodules https://github.com/IIR4/RondoRecomp-3DS.git
cmake -S port3ds -B build-3ds -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/3DS.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-3ds --target rondo3ds_3dsx --parallel 2
```

Build the `rondo3ds_3dsx` target: this also invokes devkitPro's 3DSX generation step. CI verifies that `build-3ds/rondo3ds.3dsx` exists and is non-empty before uploading it.

## SD card layout

Create `sdmc:/3ds/RondoRecomp/` and put your own legally obtained game disc image there:

- `game.cue` and every track file referenced by the CUE sheet, or
- `game.chd`.

The launcher checks for `game.cue` first, then falls back to `game.chd`. The upstream disc reader supports both formats. The BRAM save is stored as `save.bram` in the same directory.

No game disc image, BIOS, or other copyrighted game assets are included.

## Not yet verified / outstanding

- CI cross-build verified successfully on 2026-12-31; the `.3dsx` artifact was uploaded. This confirms compilation and packaging as homebrew, not on-device runtime compatibility.
- CIA packaging and install testing.
- A full graphical touch menu and configurable per-button remapping.
- Automatic fallback from an invalid/unbootable CUE image to a valid CHD image.
- Robust suspend/resume and broader runtime error recovery.
- GPU-accelerated scaling and detailed frame-time profiling.
- Real New Nintendo 3DS boot, gameplay, compatibility, audio and save testing.
- Sustained frame-rate measurement on real hardware.

A successful cross-compile is not proof of a successful boot or playable game. 60 FPS remains a target, not a measured result.
