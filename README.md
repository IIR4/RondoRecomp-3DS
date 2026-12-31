# RondoRecomp-3DS

A Nintendo 3DS homebrew porting project for RondoRecomp.

## Status

This repository contains the 3DS port layer; the upstream game decompilation and PC Engine runtime are tracked as a Git submodule at `upstream/RondoRecomp`.

**This is an active porting project, not a playable build yet.** A successful compile is not proof of gameplay compatibility or 60 FPS. Performance must be measured on real New Nintendo 3DS hardware.

## Requirements

- New Nintendo 3DS / New Nintendo 3DS XL
- Custom firmware and a homebrew launcher
- Your own legally obtained Rondo of Blood disc image (the project does not distribute game data)

## Source

- Upstream: https://github.com/gminustwo/RondoRecomp
- 3DS system libraries: devkitPro / libctru

## Planned port layers

1. devkitARM + libctru build and packaging (`.3dsx`, then CIA)
2. 3DS input mapping and frame pacing
3. PCE framebuffer conversion and top-screen presentation
4. NDSP audio output and buffering
5. SD-card game-data discovery and save storage
6. profiling, memory tuning, and real-hardware compatibility tests

## Build status

The initial repository scaffold is in place. No CIA or playable artifact is available yet.
