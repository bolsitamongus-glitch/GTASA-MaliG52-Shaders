# Compatibilidad objetivo

| Elemento | Objetivo |
|---|---|
| Juego | GTA San Andreas Android 2.00 |
| ABI | armeabi-v7a (ARM32) |
| GPU | Mali-G52 MC2 |
| API gráfica | OpenGL ES 2.0 |
| Lenguaje | GLSL ES 1.00 |

## Reglas
- No usar sintaxis exclusiva de GLSL ES 3.00.
- No asumir soporte de extensiones opcionales.
- Conservar nombres y tipos de uniforms requeridos por SAShaderL.
- Verificar offsets de hooks contra el binario exacto; nunca reutilizar offsets de otra versión sin comprobarlos.

## Limitaciones actuales
No se ha ejecutado un compilador GLSL en este entorno y no se ha compilado el módulo nativo ARM32. La presencia de los archivos no demuestra compatibilidad en tiempo de ejecución.