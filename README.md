# GTASA Mali-G52 Shaders

Mod de postprocesado para **GTA San Andreas Android ARM32**, con objetivo inicial Mali-G52 MC2 y OpenGL ES 2.0 / GLSL ES 1.00.

## Cambios de esta versión

- El ZIP ahora contiene `mods/libGTASAMaliG52Shaders.so` y `files/shaders/` en el mismo nivel, para extraerlo en la carpeta de datos de GTA SA.
- La resolución de los cinco símbolos usa la dirección base de `libGTASA.so` mediante `aml->GetSym(gameBase, symbol)`.
- Se habilita la escritura de las páginas de los punteros mediante `aml->Unprot()` antes de sustituirlos.
- El módulo muestra avisos en pantalla y registra la ruta de datos, el perfil, los shaders leídos, los símbolos encontrados y el resultado de la sustitución.
- La carga de archivos ahora verifica también que exista el archivo de respaldo compartido antes de continuar.

## Instalación del ZIP

Extrae el contenido del ZIP dentro de:

`Android/data/com.rockstargames.gtasa/`

La estructura resultante debe ser:

```text
Android/data/com.rockstargames.gtasa/
├── mods/
│   └── libGTASAMaliG52Shaders.so
└── files/
    └── shaders/
        ├── profile.txt
        ├── fragment/
        ├── vertex/
        └── profiles/
```

No coloques el archivo dentro de `mods/mod/`. El módulo debe quedar directamente dentro de `mods/`.

## Implementación actual

- Módulo AML independiente en `src/main.cpp`.
- Reemplaza cinco punteros de fuentes GLSL exportados por el binario: `blurPShader`, `gradingPShader`, `shadowResolvePShader`, `contrastVShader` y `contrastPShader`.
- Perfiles seleccionables: LOW, MEDIUM, HIGH y ULTRA.
- Comprueba todos los archivos y símbolos antes de cambiar punteros.
- Restaura los punteros originales en `OnModUnload` si AML notifica la descarga.

## Límites y validación pendiente

La compilación ARM32 no demuestra que el motor compile los GLSL ni que el resultado visual sea correcto. La nueva versión añade avisos de diagnóstico para distinguir si el módulo se carga, si encuentra los archivos, si resuelve los símbolos y si sustituye los punteros. **Todavía hace falta comprobar en el teléfono que los shaders modificados se compilan y se usan en pantalla.**

La implementación no depende de SAShaderL ni de los headers privados `GTASA_STRUCTS*.h`. No cargues este módulo junto con otro que reemplace los mismos cinco punteros.

## Compilación

El workflow `.github/workflows/build-android.yml` instala Android NDK r25c, obtiene los headers públicos de AML y compila `armeabi-v7a`. Cuando termine correctamente, publicará el artefacto `GTASA_MaliG52_ARM32.zip`.
