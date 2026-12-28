precision mediump float;
uniform sampler2D Diffuse;
varying mediump vec2 Out_Tex0;
uniform mediump vec4 RedGrade;

void main()
{
    vec4 source = texture2D(Diffuse, Out_Tex0);

    // Keep the game's original shadow mask and alpha control.
    // A gentle curve and a small opacity reduction reduce overly heavy
    // black patches without adding texture samples or extra render passes.
    mediump float shadowMask = clamp(1.0 - source.r, 0.0, 1.0);
    shadowMask = pow(shadowMask, 1.15);

    gl_FragColor = vec4(0.0, 0.0, 0.0, shadowMask * RedGrade.a * 0.86);
}
