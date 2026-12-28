precision mediump float;
uniform sampler2D Diffuse;
varying mediump vec2 Out_Tex0;
uniform mediump vec3 ContrastMult;
uniform mediump vec3 ContrastAdd;

void main()
{
    vec4 sourceColor = texture2D(Diffuse, Out_Tex0);

    // Preserve the loader's game-provided contrast controls.
    vec3 graded = sourceColor.rgb * ContrastMult + ContrastAdd;

    // Gentle saturation lift around perceived luminance.
    // The coefficient is deliberately conservative for mobile GPUs.
    float luminance = dot(graded, vec3(0.299, 0.587, 0.114));
    vec3 vivid = mix(vec3(luminance), graded, 1.08);

    // Keep output in the valid display range and preserve transparency.
    gl_FragColor = vec4(clamp(vivid, 0.0, 1.0), sourceColor.a);
}
