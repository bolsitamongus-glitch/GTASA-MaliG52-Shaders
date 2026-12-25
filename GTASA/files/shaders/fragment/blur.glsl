precision mediump float;
uniform sampler2D Diffuse;
varying mediump vec2 Out_Tex0;
varying mediump float Out_Z;
uniform mediump vec4 RedGrade;
uniform mediump vec4 GreenGrade;
uniform mediump vec4 BlueGrade;

void main()
{
    vec2 stepUV = vec2(0.001, 0.001) * max(Out_Z, 0.0);
    vec4 color = texture2D(Diffuse, Out_Tex0) * 0.36;
    color += texture2D(Diffuse, Out_Tex0 + vec2(stepUV.x, 0.0)) * 0.16;
    color += texture2D(Diffuse, Out_Tex0 - vec2(stepUV.x, 0.0)) * 0.16;
    color += texture2D(Diffuse, Out_Tex0 + vec2(0.0, stepUV.y)) * 0.16;
    color += texture2D(Diffuse, Out_Tex0 - vec2(0.0, stepUV.y)) * 0.16;

    gl_FragColor = vec4(
        dot(color, RedGrade),
        dot(color, GreenGrade),
        dot(color, BlueGrade),
        color.a
    );
}