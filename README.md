# GTASA Mali-G52 Shaders

Mod de postprocesado para **GTA San Andreas Android ARM32**, con objetivo inicial Mali-G52 MC2 y OpenGL ES 2.0 / GLSL ES 1.00.

## Implementación actual

- Módulo AML independiente en `src/main.cpp`.
- Reemplaza cinco punteros de fuentes GLSL exportados por el binario: `blurPShader`, `gradingPShader`, `shadowResolvePShader`, `contrastVShader` y `contrastPShader`.
- Perfiles seleccionables: LOW, MEDIUM, HIGH y ULTRA. La carga de perfil modifica el coste del blur (5, 5, 9 y 13 muestras).
- Verifica que estén presentes los cinco archivos y los cinco símbolos antes de cambiar ningún puntero.
- Restaura los punteros originales en `OnModUnload` si AML notifica la descarga.
- No modifica ni reemplaza bibliotecas originales del juego.

## Arquitectura

Esta implementación **no depende de SAShaderL ni de los headers privados `GTASA_STRUCTS*.h`**. Utiliza el SDK público de AML y los cinco símbolos que se verificaron en el `libGTASA.so` adjunto. No instala hooks de código ni utiliza offsets hardcodeados.

No cargues este módulo junto con SAShaderL u otro mod que reemplace los mismos cinco punteros: ambos competirían por las mismas variables globales.

## Perfiles

Edita `files/shaders/profile.txt` con uno de estos valores: `LOW`, `MEDIUM`, `HIGH` o `ULTRA`. El valor inicial es `MEDIUM`. Los shaders de blur específicos están en `files/shaders/profiles/<PERFIL>/fragment/`; los demás shaders son compartidos.

## Compilación

El workflow `.github/workflows/build-android.yml` instala Android NDK r25c, obtiene los headers públicos de AML y compila `armeabi-v7a`. Cuando termine correctamente, publicará el artefacto `GTASA_MaliG52_ARM32.zip`.

## Estado y límites

El código C++ pasó una comprobación sintáctica local con headers stub, pero **eso no equivale a una compilación NDK**. No hay todavía un `.so` compilado ni prueba dentro del juego. Los shaders aún necesitan validación con un compilador GLSL ES 1.00 y prueba en dispositivo. La existencia de los símbolos en el binario está comprobada; la carga real y el resultado visual todavía no.

Consulta `docs/BINARY_AUDIT_2026-12-24.md` para tamaños, hashes, dependencias y símbolos verificados.