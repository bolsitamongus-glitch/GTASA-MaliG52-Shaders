precision mediump float;
uniform sampler2D Diffuse;
varying mediump vec2 Out_Tex0;
uniform mediump vec3 ContrastMult;
uniform mediump vec3 ContrastAdd;

void main() {
    vec4 sourceColor = texture2D(Diffuse, Out_Tex0);
    vec3 adjusted = sourceColor.rgb * ContrastMult + ContrastAdd;
    adjusted = (adjusted - 0.5) * 1.025 + 0.5;
    gl_FragColor = vec4(adjusted, sourceColor.a);
}
