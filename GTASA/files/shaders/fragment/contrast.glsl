precision mediump float;
uniform sampler2D Diffuse;
varying mediump vec2 Out_Tex0;
uniform mediump vec3 ContrastMult;
uniform mediump vec3 ContrastAdd;

void main()
{
    vec4 color = texture2D(Diffuse, Out_Tex0);
    color.rgb = clamp(color.rgb * ContrastMult + ContrastAdd, 0.0, 1.0);
    gl_FragColor = color;
}