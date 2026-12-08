#version 330

// Éclairage du personnage avant conversion en ASCII : couleur de la texture,
// lumière principale, lumière ambiante et liseré (rim) sur les contours.
// La luminosité obtenue choisira les symboles : il faut des contrastes.
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec3 fragPosition;

uniform sampler2D texture0;   // texture du modèle (raylib)
uniform vec4 colDiffuse;      // teinte du matériau (raylib)
uniform float clipBelow;      // m : rien sous cette hauteur (reflet d'un nageur : seulement ce qui sort de l'eau)
uniform float selfLight;      // lumière propre (ennemis lisibles la nuit) : 0 = aucune

#include "lighting.glsl"

out vec4 finalColor;

void main() {
    if (fragPosition.y < clipBelow) discard;
    vec3 albedo = texture(texture0, fragTexCoord).rgb * colDiffuse.rgb;
    vec3 n = normalize(fragNormal);
    vec3 v = normalize(viewPos - fragPosition);

    // Lumière reçue (lune + feux + lanterne), un peu enveloppante pour que
    // le personnage ne soit jamais un trou noir.
    vec3 received = sceneLighting(fragPosition, n, 0.25);
    // Liseré : plus fort quand la surface est vue de biais (bord de la
    // silhouette) ; de la couleur de la lune et des feux proches.
    float rim = pow(1.0 - max(dot(n, v), 0.0), 2.5);
    vec3 rimLight = (moonColor + pointLights(fragPosition, -v, 1.0)) * rim * 0.6;

    // Lumière propre : un fond de clarté et un liseré plus marqué, pour que
    // les ennemis se détachent de l'herbe sombre loin de la lanterne.
    vec3 color = albedo * (received * 1.3 + vec3(selfLight)) + rimLight + vec3(0.55, 0.6, 0.7) * rim * selfLight;
    finalColor = vec4(applyFog(color, fragPosition), 1.0);   // alpha 1 = « il y a du personnage ici »
}
