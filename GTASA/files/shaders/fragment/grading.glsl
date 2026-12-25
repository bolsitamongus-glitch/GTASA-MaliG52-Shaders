precision mediump float;
uniform sampler2D Diffuse;
varying mediump vec2 Out_Tex0;
uniform mediump vec4 RedGrade;
uniform mediump vec4 GreenGrade;
uniform mediump vec4 BlueGrade;

void main()
{
    vec4 color = texture2D(Diffuse, Out_Tex0);
    gl_FragColor = vec4(
        clamp(dot(color, RedGrade), 0.0, 1.0),
        clamp(dot(color, GreenGrade), 0.0, 1.0),
        clamp(dot(color, BlueGrade), 0.0, 1.0),
        color.a
    );
}