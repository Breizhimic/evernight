#version 330

// Ombres portées de la vue 2D : chaque sommet d'un rocher, d'une colonne ou
// du cône d'un arbre est projeté sur le sol (le relief) le long des rayons
// de lumière. Le maillage « écrasé » ainsi obtenu a la forme de l'ombre
// (silhouette étirée à l'opposé de la lumière, longue pour une colonne).
//   pass 0 : lune (lumière parallèle) -> canal rouge
//   pass 1 : lumière ponctuelle (feu, lanterne) -> canal vert ; les ombres
//            partent en étoile autour de la lumière
in vec3 vertexPosition;

uniform mat4 mvp;
uniform int pass;
uniform vec3 lightDir;       // pass 0 : vers la lune (unitaire)
uniform float shadowLength;  // pass 0 : allonge l'ombre de la lune
uniform vec4 pointLight;     // pass 1 : xyz = position, w = rayon (m)

#include "terrain.glsl"

out float strength;

// Pass 0 : ombre la plus longue (m), = kLongestShadow de shadow_map.cpp. Au
// crépuscule, un arbre à 100 m de l'écran l'assombrirait encore.
const float LONGEST = 30.0;

void main() {
    vec3 p = vertexPosition;
    vec3 q;
    // Sol sous le sommet, puis sous le point d'arrivée (deux essais : le
    // relief peut changer entre les deux).
    float ground = terrainHeight(p.xz);
    if (pass == 0) {
        // Rayon parallèle : on descend de (p.y - sol) le long de la
        // direction de la lune (lune basse = ombre longue).
        vec2 dir = lightDir.xz / max(lightDir.y, 0.2) * shadowLength;
        float highest = LONGEST / max(length(dir), 0.01), h = max(p.y - ground, 0.0);
        q = vec3(p.x, 0.0, p.z) - vec3(dir.x, 0.0, dir.y) * min(h, highest);
        ground = terrainHeight(q.xz);
        h = max(p.y - ground, 0.0);
        q = vec3(p.x, 0.0, p.z) - vec3(dir.x, 0.0, dir.y) * min(h, highest);
        strength = 1.0 - smoothstep(0.5 * highest, highest, h);   // elle s'efface vers le bout
    } else {
        // Rayon issu de la lumière, passant par p, jusqu'au sol. Un point
        // plus haut que la lumière n'a pas d'ombre au sol : on borne
        // l'étirement (ombre longue, mais finie).
        vec3 L = pointLight.xyz;
        for (int k = 0; k < 2; k++) {
            float h = L.y - p.y;
            float t = h > 0.05 ? (L.y - ground) / h : 6.0;
            t = clamp(t, 1.0, 6.0);
            q = L + (p - L) * t;
            ground = terrainHeight(q.xz);
        }
        // L'ombre s'efface au bord de la portée de la lumière.
        float d = distance(q.xz, L.xz) / max(pointLight.w, 0.01);
        strength = 1.0 - smoothstep(0.5, 1.0, d);
    }
    q.y = ground;
    gl_Position = mvp * vec4(q, 1.0);
}
