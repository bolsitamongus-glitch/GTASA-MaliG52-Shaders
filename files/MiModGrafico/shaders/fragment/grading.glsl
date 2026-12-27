precision mediump float;
uniform sampler2D Diffuse;
varying mediump vec2 Out_Tex0;
uniform mediump vec4 RedGrade;
uniform mediump vec4 GreenGrade;
uniform mediump vec4 BlueGrade;

void main() {
    vec4 sourceColor = texture2D(Diffuse, Out_Tex0);
    vec3 gradedColor = vec3(
        dot(sourceColor, RedGrade),
        dot(sourceColor, GreenGrade),
        dot(sourceColor, BlueGrade)
    );

    float luminance = dot(gradedColor, vec3(0.299, 0.587, 0.114));
    vec3 naturalColor = mix(vec3(luminance), gradedColor, 1.035);
    gl_FragColor = vec4((naturalColor - 0.5) * 1.025 + 0.5, sourceColor.a);
}
