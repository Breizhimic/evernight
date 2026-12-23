#version 330

// Éclairage du personnage avant conversion en ASCII : couleur de la texture,
// lumière principale, lumière ambiante et liseré (rim) sur les contours.
// La luminosité obtenue choisira les symboles : il faut des contrastes.
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec3 fragPosition;
in vec3 fragRest;

uniform sampler2D texture0;   // texture du modèle (raylib)
uniform vec4 colDiffuse;      // teinte du matériau (raylib)
uniform float clipBelow;      // m : rien sous cette hauteur (reflet d'un nageur : seulement ce qui sort de l'eau)
uniform vec2 soak;            // x = m sous clipBelow où le corps s'efface peu à peu, vu à travers l'eau
                              // (0 : coupe nette) ; y = temps (s), clapotis de la surface
uniform float selfLight;      // lumière propre (ennemis lisibles la nuit) : 0 = aucune
uniform vec3 glow;            // pièce qui brille (yeux des morts) : sa couleur, 0 = aucune
// Habitants : la texture de KayKit est une grille de 8 x 4 cases en dégradé
// (peau, cheveux, étoffes) ; a > 0 : la case prend cette couleur, a = force du
// dégradé (render/coat).
uniform float dyed;
uniform vec4 dyes[32];
// Bêtes : bas des pattes et taches, selon l'endroit du corps au repos.
uniform vec4 coatLegs;        // couleur, hauteur (unités du modèle ; 0 = aucune)
uniform vec4 coatSpots;       // couleur, seuil des taches (0 = aucune)
uniform vec2 coatGrain;       // largeur d'une tache (unités du modèle), tirage

#include "noise.glsl"
#include "lighting.glsl"

out vec4 finalColor;

void main() {
    float under = clipBelow - fragPosition.y;   // m sous l'eau
    if (soak.x > 0.0) under += 0.02 * (sin(fragPosition.x * 14.0 + soak.y * 3.0) + sin(fragPosition.z * 17.0 - soak.y * 2.3));
    if (under > soak.x) discard;
    vec3 albedo = texture(texture0, fragTexCoord).rgb * colDiffuse.rgb;
    if (dyed > 0.5) {
        vec2 at = fragTexCoord * vec2(8.0, 4.0);
        ivec2 cell = clamp(ivec2(at), ivec2(0), ivec2(7, 3));
        vec4 dye = dyes[cell.y * 8 + cell.x];
        if (dye.a > 0.0) albedo = dye.rgb * mix(1.0 + 0.25 * dye.a, 1.0 - 0.4 * dye.a, fract(at.y));
    }
    if (coatSpots.a > 0.0 && noise3(fragRest / coatGrain.x + coatGrain.y) < coatSpots.a) albedo = coatSpots.rgb;
    if (coatLegs.a > 0.0) albedo = mix(coatLegs.rgb, albedo, smoothstep(0.8, 1.2, fragRest.y / coatLegs.a));
    vec3 n = normalize(fragNormal);
    vec3 v = normalize(viewPos - fragPosition);

    // Lumière reçue (lune + feux + lanterne), un peu enveloppante pour que
    // le personnage ne soit jamais un trou noir.
    vec3 received = sceneLighting(fragPosition, n, 0.25);
    // Liseré : plus fort quand la surface est vue de biais (bord de la
    // silhouette) ; de la couleur de la lune et des feux proches.
    float rim = pow(1.0 - max(dot(n, v), 0.0), 2.5);
    vec3 rimLight = (moonColor + pointLights(fragPosition, -v, 1.0, 0.0, -1)) * rim * 0.6;

    // Lumière propre : un fond de clarté et un liseré plus marqué, pour que
    // les ennemis se détachent de l'herbe sombre loin de la lanterne.
    vec3 color = albedo * (received * 1.3 + vec3(selfLight)) + rimLight + vec3(0.55, 0.6, 0.7) * rim * selfLight;
    if (any(greaterThan(glow, vec3(0.0)))) color = glow;   // sa propre couleur, sans lumière : se voit dans le noir
    float alpha = 1.0;   // « il y a du personnage ici » ; sous l'eau, de moins en moins
    if (soak.x > 0.0 && under > -0.05) {
        float deep = clamp(under / soak.x, 0.0, 1.0);
        alpha = 1.0 - deep;
        color *= mix(vec3(1.0), vec3(0.5, 0.8, 1.0), smoothstep(0.0, 0.5, deep));
        color += received * 0.5 * (1.0 - smoothstep(0.0, 0.05, abs(under)));   // liseré là où l'eau touche le corps
    }
    finalColor = vec4(applyFog(color, fragPosition), alpha);
}
