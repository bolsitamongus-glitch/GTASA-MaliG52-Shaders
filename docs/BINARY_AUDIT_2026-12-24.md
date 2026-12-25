# Auditoría de binarios GTA SA Android — 2026-12-24

## Alcance
Se analizaron nueve adjuntos: ocho bibliotecas distintas y una segunda copia idéntica de `libGTASA.so`. No se modificó ninguna biblioteca original.

## Identidad y arquitectura
Todos los archivos examinados son ELF32, little-endian, ARM, tipo `ET_DYN`.

| Archivo | Bytes | SHA-256 |
|---|---:|---|
| `libGTASA.so` | 11,707,712 | `46c1a97f5423520e4965850cc034648e8a2a11c95f55b24788a4fa208506b9db` |
| `libGTASA(1).so` | 11,707,712 | `46c1a97f5423520e4965850cc034648e8a2a11c95f55b24788a4fa208506b9db` |
| `libSCAnd.so` | 5,223,872 | `483ca3cac1e5d2eba9d846fe9efe329094843e48065ebfcaaa5dfe9a9603f383` |
| `libTouchSenseSDK.so` | 302,396 | `89f193c75b2f31200c0fb767ddeab3cda0f72cabd9076e1822304dfbfc549` |
| `libImmEmulatorJ.so` | 1,307,640 | `fd1e2b411b081e02b91a2caed331c12b40ac181a07081879019d45a43bea2e66` |
| `libthreadfix.so` | 173,664 | `5b69a2844ceac85b32f382a9f60c7e7f4a55e3a0ee094e426913946beea459f4` |
| `libplugin_fastman92limitAdjuster.so` | 981,336 | `7b94a0ec89d98885a6e7e4b6097e20231a77d6e09a4c6f6b530acd704ea05d09` |
| `libAML.so` | 727,560 | `84ed9428c0e2436f715229836b7f94dace51bc4cafd06c0932c5b8184be35ab1` |
| `libFastman92pluginLoader.so` | 157,308 | `97ebf9a3575dee965a523bd8993700d0af1156fa89fc487724e2af4275642d8e` |

Las dos copias de `libGTASA.so` son idénticas según SHA-256.

## Dependencias directas de `libGTASA.so`
`readelf -d` informa: `libSCAnd.so`, `libandroid.so`, `libc.so`, `libm.so`, `liblog.so`, `libEGL.so`, `libGLESv2.so`, `libOpenSLES.so`, `libImmEmulatorJ.so`, `libstdc++.so`, `libdl.so` y `libFastman92pluginLoader.so`.

**`libAML.so` no aparece como dependencia DT_NEEDED directa de `libGTASA.so`.** AML funciona como cargador de mods separado. `libSCAnd.so` declara además `libGLESv1_CM.so`; la biblioteca principal del juego importa EGL y GLESv2.

## Símbolos gráficos exportados
Direcciones ELF (`st_value`), no direcciones absolutas de memoria en ejecución:

| Símbolo | Dirección ELF | Tamaño |
|---|---:|---:|
| `ES2Shader::CheckCompile` | `0x001CC6F1` | 220 |
| `ES2Shader::Build` | `0x001CCC05` | 1112 |
| `ES2Shader::Select` | `0x001CD369` | 1216 |
| `RQCreateShader` | `0x001CD829` | 248 |
| `RQShader::BuildSource` | `0x001CFA39` | 72 |
| `EmuShader::Select(bool)` | `0x001C0F61` | 1424 |
| `ProcessShaderCache` | `0x002A91B1` | 320 |
| `CPostEffects::Fog` | `0x005B3B41` | 1000 |
| `CPostEffects::Radiosity` | `0x005B4125` | 1844 |
| `blurPShader` | `0x0067A264` | 4 |
| `contrastPShader` | `0x0067A25C` | 4 |
| `contrastVShader` | `0x0067A258` | 4 |
| `gradingPShader` | `0x0067A260` | 4 |
| `shadowResolvePShader` | `0x0067A268` | 4 |

Los cinco objetos de shader coinciden por nombre con los punteros que SAShaderL obtiene mediante `aml->GetSym`. Esto confirma la existencia de los símbolos, pero no valida offsets de hooks, firmas C++ ni compatibilidad GLSL.

## Riesgos observados en el código público de SAShaderL
1. `FlagsToShaderName()` retorna `NULL` incondicionalmente antes de sus bloques `switch`; el mapeo restante queda inalcanzable.
2. `freadfull()` escribe `buf[i - 1] = 0`; un archivo vacío provoca un índice negativo. También debe comprobar límites y errores de lectura.
3. `OnModPreLoad()` registra uniforms pasando `m_snTimeInMilliseconds` y `UnderWaterness`, pero esos punteros se asignan en `OnModLoad()`. El registro guarda el valor recibido, no la dirección de la variable global que luego cambia; puede quedar ligado a `nullptr`.
4. Los offsets de hooks/parches son específicos de builds. Los símbolos exportados coincidentes no validan automáticamente esos offsets.
5. `ES3Shader.h` incluye estructuras privadas del juego. Este proyecto no copia ni suplanta esos archivos.

## Estado de compilación
En el entorno actual no están instalados Android NDK/`ndk-build` ni `glslangValidator`/`glslc`. No se ha producido un `.so` ARM32 ni se puede declarar que los shaders estén compilados. No instalar hasta completar compilación NDK, validación GLSL ES 1.00 y prueba en dispositivo.

## Próxima ruta
1. Mantener intactas las bibliotecas originales.
2. Diseñar una integración independiente con los cinco símbolos exportados, sin estructuras privadas, solo después de validar ciclo de vida y firmas.
3. Compilar ARM32 `armeabi-v7a` con NDK en CI.
4. Validar GLSL ES 1.00 con un compilador real.
5. Probar carga, compilación y estabilidad en dispositivo.
