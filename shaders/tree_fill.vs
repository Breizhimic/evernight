#version 330

// Silhouettes pleines des arbres (vue 2D) : couleur des sommets ; trou
// tramé quand l'arbre cache le joueur (see_through.glsl). Les silhouettes
// des feuillus (alpha < 1) sont éclairées comme leurs feuilles.
in vec3 vertexPosition;
in vec4 vertexColor;

uniform mat4 mvp;

out vec4 fragColor;
out vec3 fragWorld;
noperspective out vec3 fragNdc;

void main() {
    gl_Position = mvp * vec4(vertexPosition, 1.0);
    fragNdc = gl_Position.xyz / gl_Position.w;
    fragColor = vertexColor;
    fragWorld = vertexPosition;
}
