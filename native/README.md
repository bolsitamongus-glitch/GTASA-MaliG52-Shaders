# GTASA AML Shader Reader

Independent AML native module for GTA San Andreas Classic Android.

## What it does
- Reads `.glsl` files from `files/shaders/vertex/` and `files/shaders/fragment/`.
- Uses AML's `GetAndroidDataPath()`; no hard-coded package path.
- Keeps source text in memory and exposes read-only C accessors.
- Limits each shader to 1 MiB and the in-memory cache to 8 MiB.

## What it deliberately does not do
- No graphics profiles.
- No patching or replacement of `libGTASA.so`.
- No OpenGL hooks or rendering changes.
- No changes to `timecyc.dat`.

## Build
GitHub Actions builds `libgtasa_shader_reader.so` for `armeabi-v7a` with Android NDK 27.2.12479018.

This is an AML module, not a standalone Android app. Install the library using AML's normal mod-loading arrangement and place shader files in the game's Android data `files/shaders` directory.

**Important:** This first native stage reads and caches shader files only. It does not yet make the game compile or use them. That requires a verified mapping to the game's actual shader-loading path.
