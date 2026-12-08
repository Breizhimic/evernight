#version 330

// Carte de lumière (render/light_map) : un disque par lumière, même
// atténuation que pointAttenuation (lighting.glsl), additif.
in vec2 fragTexCoord;
in vec4 fragColor;

out vec4 finalColor;

void main() {
    vec2 q = fragTexCoord * 2.0 - 1.0;
    float x2 = dot(q, q);
    if (x2 >= 1.0) discard;
    float edge = 1.0 - x2;
    float a = edge * edge / (1.0 + 8.0 * x2);
    finalColor = vec4(fragColor.rgb * a, 1.0);
}
