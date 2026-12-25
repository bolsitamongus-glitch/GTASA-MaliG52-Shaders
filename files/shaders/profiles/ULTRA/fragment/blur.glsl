precision mediump float;
uniform sampler2D Diffuse;
varying mediump vec2 Out_Tex0;
varying mediump float Out_Z;
uniform mediump vec4 RedGrade;
uniform mediump vec4 GreenGrade;
uniform mediump vec4 BlueGrade;
void main() {
    vec2 d = vec2(0.001) * max(Out_Z, 0.0);
    vec2 d2 = d * 2.0;
    vec4 c = texture2D(Diffuse, Out_Tex0) * 0.16;
    c += texture2D(Diffuse, Out_Tex0 + vec2(d.x, 0.0)) * 0.08;
    c += texture2D(Diffuse, Out_Tex0 - vec2(d.x, 0.0)) * 0.08;
    c += texture2D(Diffuse, Out_Tex0 + vec2(0.0, d.y)) * 0.08;
    c += texture2D(Diffuse, Out_Tex0 - vec2(0.0, d.y)) * 0.08;
    c += texture2D(Diffuse, Out_Tex0 + d) * 0.08;
    c += texture2D(Diffuse, Out_Tex0 - d) * 0.08;
    c += texture2D(Diffuse, Out_Tex0 + vec2(d.x, -d.y)) * 0.08;
    c += texture2D(Diffuse, Out_Tex0 + vec2(-d.x, d.y)) * 0.08;
    c += texture2D(Diffuse, Out_Tex0 + vec2(d2.x, 0.0)) * 0.05;
    c += texture2D(Diffuse, Out_Tex0 - vec2(d2.x, 0.0)) * 0.05;
    c += texture2D(Diffuse, Out_Tex0 + vec2(0.0, d2.y)) * 0.05;
    c += texture2D(Diffuse, Out_Tex0 - vec2(0.0, d2.y)) * 0.05;
    gl_FragColor = vec4(dot(c, RedGrade), dot(c, GreenGrade), dot(c, BlueGrade), c.a);
}
