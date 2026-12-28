precision mediump float;
uniform sampler2D Diffuse;
varying mediump vec2 Out_Tex0;
uniform mediump vec4 RedGrade;
uniform mediump vec4 GreenGrade;
uniform mediump vec4 BlueGrade;

void main()
{
    vec4 color = texture2D(Diffuse, Out_Tex0);

    // Retain the game's original per-channel grading matrix.
    gl_FragColor = vec4(
        dot(color, RedGrade),
        dot(color, GreenGrade),
        dot(color, BlueGrade),
        color.a
    );
}
