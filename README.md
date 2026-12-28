# GTASA Classic 2.00 — Color Refresh

A lightweight shader override pack for GTA San Andreas Classic Android. It is designed for the SAShaderLoader interface and targets a natural, colorful image rather than a monochrome or heavily processed look.

## Important compatibility notes

- Target game: GTA San Andreas Classic Android 2.00.
- GPU target: Mali-G52 class hardware; the shaders use GLSL ES 1.00-compatible operations and `mediump` fragment precision.
- Dependency: a compatible build of **SAShaderLoader** must already be installed. This repository does not bundle that loader or its native library.
- This is an asset pack, not an APK or a standalone AML plugin.
- No custom `timecyc.dat` is included yet. A valid 2.00 baseline is required before safely authoring one; do not replace the game's timecycle with a guessed file.

## Install

Copy the contents of `GTASA/files/` into the game's AML data directory so the resulting structure is:

```
<AML game data directory>/
└── files/
    └── shaders/
        ├── fragment/
        │   ├── contrast.glsl
        │   └── grading.glsl
        └── vertex/
            └── contrast.glsl
```

Keep a backup of any existing shader files before replacing them. If the game fails to start or renders incorrectly, remove the three overrides to restore the loader's defaults.

## What the shaders do

- Contrast pass: small saturation lift while preserving luminance and alpha; no grayscale conversion.
- Grading pass: keeps the game's per-channel grading uniforms intact.
- Vertex pass: minimal screen-space pass-through matching the loader's expected varying.

The contrast shader intentionally uses a restrained adjustment to avoid clipping highlights and crushing shadows. It does not add bloom, blur, screen-space reflections, or expensive multi-sample effects.

## Validation status

The files are authored for the documented SAShaderLoader shader interface. They have **not** yet been compiled by an Android NDK build or verified in-game on a Mali-G52 device. A successful ZIP workflow only packages the files; it does not prove runtime compatibility.

## Upstream interface reference

The uniform names and shader-loader file locations follow the public SAShaderLoader interface by AndroidModLoader:
https://github.com/AndroidModLoader/SAShaderL

SAShaderLoader is a separate project and is not included here.
