#version 330

in float strength;

uniform int pass;

out vec4 finalColor;

void main() {
    // Mélange « maximum » : là où plusieurs triangles se recouvrent, l'ombre
    // ne devient pas plus noire.
    finalColor = pass == 0 ? vec4(strength, 0.0, 0.0, 1.0) : vec4(0.0, strength, 0.0, 1.0);
}
