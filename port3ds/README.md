# 3DS host layer

This directory will contain the libctru host implementation. The upstream runtime exposes the PCE machine through `pce_init`, `pce_boot`, `pce_run_frame`, `pce_audio_render`, and the framebuffer in `Pce::vdc`. The 3DS host must bridge those interfaces to HID, GFX, NDSP, and SDMC.

## Important constraints

- Do not ship copyrighted disc assets or BIOS files.
- Keep upstream runtime and decompilation changes isolated from the 3DS host layer.
- Do not claim 60 FPS until frame-time measurements on a New 3DS show it consistently.
- The PCE framebuffer is up to 832x256; the 3DS top screen is 400x240, so presentation needs a deliberate crop/scale strategy rather than a raw copy.
