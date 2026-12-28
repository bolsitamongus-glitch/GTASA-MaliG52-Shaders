# GTASA Classic 2.00 — Color and Shadow Refresh

Lightweight shader overrides for GTA San Andreas Classic Android, designed around the public SAShaderLoader interface and low-cost GLSL ES operations.

## Compatibility and requirements

- Target: GTA San Andreas Classic Android 2.00.
- Hardware target: Mali-G52 class mobile GPUs.
- Requires a compatible **SAShaderLoader** installation. The loader and its native library are not included.
- This is an asset ZIP, not an APK or standalone AML plugin.
- The pack does not include or replace `timecyc.dat`.

## Install

Copy the `files/` directory from this archive into the game's AML data directory, preserving this structure:

```
<AML game data directory>/
└── files/
    └── shaders/
        ├── fragment/
        │   ├── contrast.glsl
        │   ├── grading.glsl
        │   └── shadowResolve.glsl
        └── vertex/
            └── contrast.glsl
```

Back up existing shader files before replacing them. To revert, remove only the overrides from this pack so SAShaderLoader falls back to its built-in shaders.

## Included shader adjustments

- `contrast.glsl`: restrained saturation lift; preserves source alpha.
- `grading.glsl`: retains the game's per-channel grading uniforms.
- `shadowResolve.glsl`: preserves the game's shadow mask and RedGrade alpha control, applies a mild curve and reduces resolved shadow opacity by 14%. It does not create new real-time shadows or change shadow-map resolution.
- `vertex/contrast.glsl`: lightweight screen-space pass-through.

The shadow adjustment uses one texture sample and no additional render pass. It is intended to make existing shadows less harsh, not to add PC-style soft shadow mapping.

## Validation status

The shader interfaces and paths are based on the public SAShaderLoader source. The pack has not been compiled against the user's exact loader build or tested in-game on a Mali-G52 device. A successful packaging workflow verifies only that the ZIP was created, not runtime compatibility.

## Upstream interface reference

https://github.com/AndroidModLoader/SAShaderL

SAShaderLoader is a separate project and is not bundled here.
