# GTASA AML Shader Loader

Independent AML native module for GTA San Andreas Classic Android 2.00 (ARM32).

## What it does
- Reads GLSL files from `files/shaders/vertex/` and `files/shaders/fragment/`.
- Uses AML's `GetAndroidDataPath()`; no hard-coded package path.
- Connects the supplied built-in shader sources to GTA SA's exported shader-source pointers when those symbols are available:
  - `gradingPShader`
  - `shadowResolvePShader`
  - `contrastVShader`
  - `contrastPShader`
- Keeps source text in memory for the lifetime of the module.
- Logs each successful connection and exposes read-only diagnostic accessors:
  - `GTASA_GetShaderSource()`
  - `GTASA_GetLoadedShaderCount()`
  - `GTASA_GetConnectedShaderCount()`

## Safety and compatibility
- No LOW/MEDIUM/HIGH/ULTRA profiles.
- Does not replace or modify the on-disk `libGTASA.so`.
- Does not write fixed offsets or install rendering hooks.
- Does not modify `timecyc.dat`.
- If a game symbol is missing, that shader is skipped and the game keeps its original shader source.

The symbol names and pointer-based replacement approach are based on the public AndroidModLoader SAShaderL implementation for GTA SA Android. This build uses symbol lookups with null checks instead of copying its offset hooks. The exact runtime result still needs to be confirmed on the target APK: a successful native build does not prove that every symbol is exported by that particular game binary or that every supplied GLSL interface matches it.

## Build
GitHub Actions builds `libgtasa_shader_reader.so` for `armeabi-v7a` with Android NDK 27.2.12479018.

Install the library using AML's normal mod-loading arrangement and place the shader files in the game's Android data `files/shaders` directory.

## Runtime verification
Check logcat for:
- `Read complete` — GLSL files were read.
- `Connected ... -> ...` — a game shader source pointer was found and replaced.
- `Shader source connection complete: N/4` — number of connected shader slots.

A count below four means the missing game symbols were not exported/resolved. A count of four confirms pointer connections, but visual correctness still requires in-game testing.
