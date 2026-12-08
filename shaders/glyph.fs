#version 330

in vec2 fragUV;
in vec4 fragColor;
in float fragFog;            // part du brouillard (0 = net)
noperspective in vec3 fragNdc;   // position à l'écran (coordonnées normalisées)

uniform sampler2D atlas;     // SDF : 0.5 = bord du glyphe, plus = dedans
uniform float atlasSize;     // côté de l'atlas, en texels
uniform float edge;          // seuil du bord (0.5 = forme exacte)
uniform float sdfPerTexel;   // variation du SDF pour 1 texel de distance
uniform float softEdges;     // 1 = bords adoucis (alpha-to-coverage), 0 = nets
uniform vec3 fogColor;

#include "see_through.glsl"

out vec4 finalColor;

void main() {
    // Arbre devant le joueur : trou tramé autour de lui (il reste un voile).
    if (seeThroughCut(fragNdc, 0.18)) discard;
    // Combien de texels de l'atlas couvre un pixel de l'écran ?
    vec2 texel = fragUV * atlasSize;
    vec2 dx = dFdx(texel);
    vec2 dy = dFdy(texel);
    float texelsPerPixel = sqrt(max(dot(dx, dx), dot(dy, dy)));

    // Niveau de mipmap choisi à la main et plafonné à 4 (cases de 4 px) :
    // au-delà, les cases voisines de l'atlas se mélangeraient.
    float lod = clamp(log2(max(texelsPerPixel, 1e-6)), 0.0, 4.0);
    float dist = textureLod(atlas, fragUV, lod).r;

    // Glyphe petit à l'écran : on l'épaissit d'un demi-pixel (plafonné) pour
    // que les traits fins ne disparaissent pas au loin.
    float grow = clamp((texelsPerPixel - 1.0) * 0.5 * sdfPerTexel, 0.0, 0.3);

    float threshold = edge - grow;

    if (softEdges > 0.5) {
        // Transition sur un pixel d'écran autour du bord. L'alpha ne sert pas
        // à mélanger les couleurs : le GPU le traduit en nombre d'échantillons
        // MSAA couverts (alpha-to-coverage).
        float halfPixel = max(0.5 * texelsPerPixel * sdfPerTexel, 1e-4);
        float alpha = smoothstep(threshold - halfPixel, threshold + halfPixel, dist);
        if (alpha <= 0.0) discard;
        finalColor = vec4(mix(fragColor.rgb, fogColor, fragFog), alpha);
    } else {
        // Hors du glyphe : pixel abandonné. Pas de transparence partielle,
        // donc pas besoin de trier les glyphes de l'arrière vers l'avant.
        if (dist < threshold) discard;
        finalColor = vec4(mix(fragColor.rgb, fogColor, fragFog), 1.0);
    }
}
