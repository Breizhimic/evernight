#version 330

in vec4 fragColor;   // alpha : 1 = couleur telle quelle ; ~0,8 = éclairée ; ~0,6 = masse de feuillage ; 0,5 = conifère
in vec3 fragWorld;
in vec3 fragNormal;
noperspective in vec3 fragNdc;

uniform vec4 colDiffuse;
// 0 : tout sauf les feuillages ; 1 : feuillages seuls, pour l'image
// convertie en texte (rgb = couleur du symbole, a = ton : 0 à 0,5 ; pour un
// conifère, 0,5 à 1 : côté gauche, milieu, droit, un sixième chacun, voir
// stone_text.fs) ; 2 : feuillages seuls, en couleur (reflet dans l'eau).
uniform float part;
uniform vec2 windOffset;      // vent : voir wind.glsl
uniform float windStrength;
uniform float time;

#include "noise.glsl"
#include "lighting.glsl"
#include "see_through.glsl"

out vec4 finalColor;

// Touffes : bosses de ~60 cm et de ~25 cm.
float puffs(vec3 p) { return 0.65 * noise3(p * 1.7) + 0.35 * noise3(p * 4.1); }

void main() {
    if (seeThroughCut(fragNdc, 0.0)) discard;   // la silhouette disparaît tout à fait
    bool mass = fragColor.a < 0.7;
    if (mass == (part < 0.5)) discard;
    vec4 c = fragColor * colDiffuse;
    if (mass) {
        vec3 n = normalize(fragNormal);
        vec3 sun = normalize(moonDir * 0.7 + vec3(0.0, 0.8, 0.0));
        float gust = noise3(vec3((fragWorld.xz - windOffset) * 0.2, 0.0));
        float flutter = noise3(vec3(fragWorld.xz * 2.5, time * 1.6)) - 0.5;
        if (fragColor.a < 0.55) {
            // Conifère : clair au bout des branches, sombre au creux de
            // l'étage (seul le bas de sa pente dépasse de l'étage du dessus).
            // L'ombre reste sombre près d'une lanterne : après la lumière.
            if (dot(n, vec3(0.0, 1.0, 0.77)) < 0.0) discard;
            float deep = clamp((0.502 - fragColor.a) / 0.11, 0.0, 1.0);
            float tone = clamp(mix(1.0, 0.08, smoothstep(0.0, 0.8, deep)) + 0.55 * (dot(n, sun) - 0.45)
                               + 0.35 * (noise3(fragWorld * 4.0) - 0.5) + flutter * gust * 1.5 * windStrength, 0.0, 1.0);
            vec3 lit = softClip(c.rgb * 1.9 * sceneLighting(fragWorld, vec3(0.0, 1.0, 0.0), 0.6)) * mix(0.08, 1.0, tone);
            float side = n.x / max(length(n.xz), 0.001) + 0.5 * (hash13(floor(fragWorld * 9.0)) - 0.5);
            float third = side < -0.3 ? 0.0 : side > 0.3 ? 2.0 : 1.0;
            finalColor = vec4(applyFog(lit, fragWorld), part < 1.5 ? 0.5 + (third + 0.03 + 0.94 * tone) / 6.0 : 1.0);
            return;
        }
        // Bord déchiqueté : près du contour (surface vue de biais), des
        // trous au hasard ; rien de ce qui est vu par derrière.
        float facing = dot(n, normalize(vec3(0.0, 1.0, 0.77)));
        if (facing < 0.6 * noise3(fragWorld * 5.0)) discard;
        // Ton : dessus éclairé (lune relevée vers le haut), dessous sombre ;
        // chaque touffe a son côté clair et son creux ; contour sombre : deux
        // arbres voisins ne se fondent pas l'un dans l'autre.
        float relief = puffs(fragWorld + sun * 0.25) - puffs(fragWorld);
        float rim = 1.0 - smoothstep(0.3, 1.0, facing);
        float tone = clamp(0.43 + 0.45 * dot(n, sun) - 1.9 * relief - 0.2 * rim + flutter * gust * 2.0 * windStrength, 0.0, 0.999);
        vec3 lit = softClip(c.rgb * mix(0.12, 1.4, tone) * sceneLighting(fragWorld, vec3(0.0, 1.0, 0.0), 0.6));
        finalColor = vec4(applyFog(lit, fragWorld), part < 1.5 ? max(0.498 * tone, 0.004) : 1.0);
        return;
    }
    if (fragColor.a < 0.99) {
        // Palmes : couleur de la feuille (ses tons y sont déjà) sous la même
        // lumière que les glyphes du feuillage (normale vers le haut, sans
        // ombre portée), puis le brouillard.
        vec3 lit = softClip(c.rgb * sceneLighting(fragWorld, vec3(0.0, 1.0, 0.0), 0.6));
        finalColor = vec4(applyFog(lit, fragWorld), 1.0);
        return;
    }
    finalColor = vec4(c.rgb, 1.0);
}
