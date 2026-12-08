#version 330

// Pierre statique en art ASCII, appliquée directement sur le maillage.
// Projection triplanaire : chaque face prend la grille du plan monde (X, Y ou
// Z) le plus parallèle à elle. Chaque case choisit un symbole selon
// l'éclairage, sur un fond sombre. Rien ne bouge.

in vec3 worldPos;
in vec3 worldNormal;
in vec4 tint;

uniform sampler2D texture0;    // atlas SDF (lié par raylib comme texture de matériau)
uniform float atlasColumns;
uniform float atlasSize;
uniform float sdfPerTexel;
uniform vec2 cellInAtlas;      // boîte d'un caractère dans sa case d'atlas
uniform vec2 cellSize;         // case de la grille (m)
uniform float ramp[32];        // rampe : cases d'atlas (-1 = vide)
uniform float rampCount;
uniform float exposure;
uniform vec3 darkColor;        // symboles des zones sombres
uniform vec3 litColor;         // symboles des zones éclairées
uniform vec3 backgroundColor;  // fond entre les symboles
// 1 = mode « texte » : pas de symbole ici ; on écrit la couleur du symbole
// (rgb) et son ton (alpha) dans une image cachée, convertie ensuite en
// lignes de texte alignées sur l'écran (shaders/stone_text.fs).
uniform float textMode;
// Falaises (couleur alpha 254) : seuls les pixels plus raides que ceci
// (composante verticale de la normale lissée) sont de la pierre ; le reste
// de la pente est de l'herbe (glyphes du sol).
uniform float cliffNormalY;

#include "lighting.glsl"

out vec4 finalColor;

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

void main() {
    vec3 n = normalize(worldNormal);
    if (tint.a < 0.999 && n.y > cliffNormalY) discard;
    vec3 a = abs(n);

    // Plan de projection et sens de lecture : le haut des symboles vers le
    // haut du monde sur les faces verticales, vers -Z (loin de la caméra) sur
    // les faces horizontales ; jamais vus en miroir.
    vec2 plane;
    float axis;   // identifiant du plan (pour varier le hasard par plan)
    if (a.y >= a.x && a.y >= a.z) {
        plane = vec2(worldPos.x, worldPos.z);
        axis = 0.0;
    } else if (a.x >= a.z) {
        plane = vec2(-worldPos.z * sign(n.x), -worldPos.y);
        axis = 1.0;
    } else {
        plane = vec2(worldPos.x * sign(n.z), -worldPos.y);
        axis = 2.0;
    }

    vec2 cellCoord = plane / cellSize;
    vec2 texel = cellCoord * cellInAtlas * (atlasSize / atlasColumns);
    vec2 tdx = dFdx(texel), tdy = dFdy(texel);
    float texelsPerPixel = sqrt(max(dot(tdx, tdx), dot(tdy, tdy)));
    vec2 cellsPerPixel = fwidth(cellCoord);

    vec2 cellId = floor(cellCoord);
    vec2 local = cellCoord - cellId;
    float cellRandom = hash12(cellId + axis * 1000.0);

    // Lumière reçue au centre de la case (lune + feux) ; un peu plus sombre
    // près du sol (occlusion approximative) et une variation par case qui
    // donne le grain de la pierre. Sa luminosité choisit le symbole, sa
    // teinte colore la pierre (orange près d'un feu, bleutée sous la lune).
    vec3 received = sceneLighting(worldPos, n, 0.0);
    float lum = dot(received, vec3(0.299, 0.587, 0.114));
    float ground = clamp(worldPos.y * 1.5 + 0.35, 0.35, 1.0);
    float light = lum * ground * (0.75 + 0.5 * cellRandom);
    // Falaise : le dégradé de sa teinte (sombre au pied, claire en haut,
    // strates) choisit aussi les lettres (légères en bas, encrées en haut).
    if (tint.a < 0.999) light *= 0.35 + 1.0 * dot(tint.rgb, vec3(0.3333));
    float tone = clamp(1.0 - exp(-light * exposure * 1.6), 0.0, 0.999);
    vec3 lightHue = received / max(max(received.r, max(received.g, received.b)), 1e-4);

    float glyph = ramp[int(tone * rampCount)];
    vec3 color = mix(darkColor, litColor, tone) * tint.rgb * mix(vec3(1.0), lightHue, 0.7);
    vec3 background = backgroundColor * (0.5 + 0.8 * light) * mix(vec3(1.0), lightHue, 0.5);
    if (textMode > 0.5) {
        // Lettres plutôt grises : la teinte des lumières (feu, lune) n'est
        // qu'à moitié appliquée.
        vec3 textColor = mix(darkColor, litColor, tone) * tint.rgb * mix(vec3(1.0), lightHue, 0.35);
        finalColor = vec4(applyFog(textColor, worldPos), max(tone, 0.004));
        return;
    }

    float ink = 0.0;
    if (glyph >= 0.0) {
        vec2 inner = 0.5 + (local - 0.5) * cellInAtlas;
        vec2 atlasCell = vec2(mod(glyph, atlasColumns), floor(glyph / atlasColumns));
        vec2 uv = (atlasCell + inner) / atlasColumns;
        float lod = clamp(log2(max(texelsPerPixel, 1e-6)), 0.0, 4.0);
        float dist = textureLod(texture0, uv, lod).r;
        float threshold = 0.5 - clamp((texelsPerPixel - 1.0) * 0.5 * sdfPerTexel, 0.0, 0.3);
        float halfPixel = max(0.5 * texelsPerPixel * sdfPerTexel, 1e-4);
        ink = smoothstep(threshold - halfPixel, threshold + halfPixel, dist);
    }

    // De loin (case < 3 px), couverture moyenne au lieu du symbole.
    float cellPixels = 1.0 / max(max(cellsPerPixel.x, cellsPerPixel.y), 1e-6);
    float far = smoothstep(3.5, 1.5, cellPixels);
    ink = mix(ink, 0.15 + 0.45 * tone, far);

    // Surface opaque : symbole mélangé au fond, pas de transparence.
    finalColor = vec4(applyFog(mix(background, color, ink), worldPos), 1.0);
}
