// Hauteur du relief (inclus par #include "terrain.glsl").
// La carte des hauteurs (render/terrain_map) ne couvre que la zone où le
// relief n'est pas nul ; ailleurs (ou sans carte : largeur 0), sol à 0.

uniform sampler2D heightMap;
uniform vec4 heightRect;       // x, z du coin + largeur, profondeur (m)

float terrainHeight(vec2 xz) {
    if (heightRect.z <= 0.0) return 0.0;
    vec2 uv = (xz - heightRect.xy) / heightRect.zw;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return 0.0;
    return textureLod(heightMap, uv, 0.0).r;
}
