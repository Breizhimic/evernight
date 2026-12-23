#version 330

// Silhouettes pleines des arbres (vue 2D) : couleur des sommets ; trou
// tramé quand l'arbre cache le joueur (see_through.glsl). L'alpha dit de
// quoi il s'agit : voir tree_fill.fs. Les masses se balancent avec leurs
// feuilles : sinon le vent les découvre d'un côté.
in vec3 vertexPosition;
in vec3 vertexNormal;     // longueur : 1 + hauteur au-dessus du pied (m) si ça se balance
in vec4 vertexColor;

uniform mat4 mvp;

#include "noise.glsl"
#include "wind.glsl"

out vec4 fragColor;
out vec3 fragWorld;
out vec3 fragNormal;
noperspective out vec3 fragNdc;

void main() {
    vec3 world = vertexPosition;
    float above = length(vertexNormal) - 1.0;
    if (above > 0.01) world.xz += treeSwayAt(gustAt(world.xz), above);
    gl_Position = mvp * vec4(world, 1.0);
    fragNdc = gl_Position.xyz / gl_Position.w;
    fragColor = vertexColor;
    fragWorld = vertexPosition;
    fragNormal = vertexNormal;
}
