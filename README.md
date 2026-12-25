# GTASA Mali G52 Shaders

Proyecto independiente de mejora gráfica para **GTA San Andreas Android 2.00 (ARM32)**, orientado inicialmente a **Mali-G52 MC2 / OpenGL ES 2.0 / GLSL ES 1.00**.

## Objetivos
- Perfiles LOW, MEDIUM, HIGH y ULTRA.
- Ajustes de color, contraste, blur y composición de sombras mediante shaders compatibles con GLSL ES 1.00.
- Mantener los nombres de uniforms y las interfaces que espera SAShaderL.
- No reemplazar modelos, vehículos, personajes ni archivos de contenido del juego.

## Estructura
- `GTASA/files/shaders/`: shaders activos con la estructura que carga SAShaderL.
- `profiles/`: documentación y parámetros propuestos para cada nivel.
- `docs/`: compatibilidad, instalación y estado de integración.

## Estado real
Este repositorio contiene el primer esqueleto de trabajo y los shaders GLSL iniciales. **Todavía no incluye un `.so` compilado**, ni se ha probado dentro del juego. La integración de hooks debe validarse contra el `libGTASA.so` exacto de GTA SA 2.00 y el loader SAShaderL. No instales estos archivos como si fueran un mod terminado.

## Base técnica
El formato de shader sigue la interfaz pública de SAShaderL: `Diffuse`, `Out_Tex0`, `Out_Z`, `RedGrade`, `GreenGrade`, `BlueGrade`, `ContrastMult` y `ContrastAdd`. El loader original es un proyecto externo; este repositorio no lo suplanta ni modifica.

## Próximos hitos
1. Validar cada shader con un compilador GLSL ES 1.00.
2. Implementar selector de perfiles real en el loader/configuración.
3. Verificar offsets y hooks con el binario objetivo.
4. Compilar ARM32 con NDK y probar en dispositivo.
5. Publicar un paquete instalable solo después de superar esas pruebas.
