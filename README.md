# MiModGrafico

AML mod for GTA San Andreas Android (ARMv7) with safe replacement of the game's built-in post-processing shader sources.

## What this build does

- Keeps the existing file redirector for `texdb/`, `data/`, `shaders/` and `textures/`.
- Attempts to resolve GTA SA's exported `gradingPShader` and `contrastPShader` source-pointer symbols through AML's symbol resolver.
- Loads replacement GLSL from `files/MiModGrafico/shaders/fragment/` before the game compiles those built-in post-processing shaders.
- Uses no hard-coded game-code offsets, inline patches, or guessed addresses for these two overrides.
- Logs every successful override or safe skip in `files/MiModGrafico/logs/MiModGrafico.log`.
- Keeps the original `data/timecyc.dat` and `data/visualfx.dat` untouched.

## Important compatibility behavior

The symbol resolver may not expose these symbols in every GTA SA Android build. If a symbol is unavailable, the mod logs `[SHADER_SKIP]` and leaves the game's original shader pointer unchanged. A successful native build does not prove that the device's game binary exports the symbols or that the visual result has been tested.

The shader files use the game's existing uniforms (`Diffuse`, `RedGrade`, `GreenGrade`, `BlueGrade`, `ContrastMult`, and `ContrastAdd`). They preserve the original grading and contrast pipeline while applying restrained color/contrast adjustments. No grayscale filter is included.

## Install

Copy the generated `files/MiModGrafico/` directory into AML's files directory, preserving the folder structure. The separately built `libMiModGrafico.so` remains the AML loader module.

## Attribution

The shader interface and built-in post-processing compatibility were researched against AndroidModLoader's SAShaderL project (MIT License, Copyright 2023 AndroidModLoader). The shader sources in this repository are adapted implementations; see `THIRD_PARTY_NOTICES.md`.

## Validation limits

GitHub Actions checks compilation and packages the data ZIP. In-game verification still requires the exact GTA SA Android build and a device run. Check the log for `[SHADER_OVERRIDE]` before expecting the new grading or contrast shader to be active.
