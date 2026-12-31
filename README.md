# RondoRecomp-3DS

A Nintendo 3DS homebrew porting project for RondoRecomp.

## Current status

The first hardware-facing host layer is now in the repository:
- libctru startup/shutdown and top-screen framebuffer presentation.
- New Nintendo 3DS button mapping to PC Engine controls.
- Initial devkitPro CMake target for a .3dsx build.

This is **not a playable release yet**. Audio output, persistent saves, menus, CIA packaging, performance profiling, and real-hardware testing remain unfinished. No 60 FPS result has been measured.

## Requirements

- New Nintendo 3DS / New Nintendo 3DS XL
- A devkitPro 3DS development environment to build the project
- The player's own game data; copyrighted game files are not included

## Source

- Upstream RondoRecomp: https://github.com/gminustwo/RondoRecomp
- The upstream source is tracked as a submodule at upstream/RondoRecomp.

## Port implementation

See port3ds/README.md for the current implementation, build configuration, expected SD-card layout, and remaining work.

## Performance

60 FPS is a target only. It must be measured on real New Nintendo 3DS hardware before being claimed.
