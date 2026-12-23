#version 330

// Plans d'eau (mer, lacs) et rubans des rivières : on transmet la position
// monde au fragment shader, qui fait tout le travail. Rivières : distance à
// la berge, courant et irrégularité de la berge, par sommet (plans :
// attributs absents, 0).
layout(location = 0) in vec3 position;
layout(location = 1) in float bank;
layout(location = 2) in vec2 flow;
layout(location = 3) in float roughness;

uniform mat4 mvp;

out vec3 worldPos;
out float bankDist;
out vec2 flowVel;
out float bankRough;

void main() {
    worldPos = position;
    bankDist = bank;
    flowVel = flow;
    bankRough = roughness;
    gl_Position = mvp * vec4(position, 1.0);
}
