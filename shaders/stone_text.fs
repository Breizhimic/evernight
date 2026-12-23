#version 330

// Pierre en blocs de texte : les rochers et colonnes, rendus dans une image
// cachée (rgb = couleur du symbole, a = ton, profondeur), sont convertis en
// lignes de caractères alignées sur l'écran, comme du texte dans un terminal.
// La grille est accrochée au monde (ancre = projection de l'origine) : en vue
// orthographique, tout se décale d'un bloc quand la caméra bouge, donc les
// lettres restent collées aux objets. Le volume vient seulement de la lumière
// (ton -> symbole plus ou moins encré, couleur plus ou moins claire).

uniform sampler2D atlas;          // SDF des glyphes
uniform sampler2D sceneColor;     // rgb = couleur du symbole, a = ton (0..1)
uniform sampler2D sceneDepth;     // profondeur (1 = rien)
uniform vec2 screenSize;          // pixels
uniform vec2 anchor;              // origine de la grille (pixels, origine en bas à gauche)
uniform vec2 cellPx;              // taille d'une case (pixels)
uniform vec2 cellInAtlas;         // boîte d'un caractère dans sa case d'atlas
uniform float atlasColumns;
uniform float atlasSize;
uniform float sdfPerTexel;
uniform float softEdges;
uniform float ramp[32];           // rampe de tons : cases d'atlas (-1 = vide)
uniform float rampCount;
// Feuillages : symboles de chaque côté d'un conifère (gauche, milieu, droite),
// rangés après la rampe ; ton codé par tree_fill.fs. 0 : pas de conifères.
uniform float needles;
uniform float backgroundScale;    // fond entre les lettres = couleur des lettres x ceci
uniform float bold;               // épaississement des traits (seuil SDF abaissé)

out vec4 finalColor;

float depthAt(vec2 px) {
    return texture(sceneDepth, px / screenSize).r;
}

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

void main() {
    // Hors de la pierre (pixel par pixel) : rien.
    float depth = depthAt(gl_FragCoord.xy);
    if (depth >= 1.0) discard;

    vec2 cellCoord = (gl_FragCoord.xy - anchor) / cellPx;
    vec2 cellId = floor(cellCoord);
    vec2 local = cellCoord - cellId;
    vec2 center = anchor + (cellId + 0.5) * cellPx;

    // Couleur et ton de la case : lus en son centre ; si le centre tombe
    // hors de la pierre (bord de la silhouette), au pixel lui-même.
    vec2 samplePx = depthAt(center) < 1.0 ? center : gl_FragCoord.xy;
    vec4 c = texture(sceneColor, samplePx / screenSize);
    // Petite variation par case : deux cases de même ton ne prennent pas
    // toujours la même lettre (texture de texte, pas de motif régulier).
    float tone = c.a, first = 0.0, count = rampCount;
    if (needles > 0.5) {
        tone = 2.0 * c.a;
        if (c.a >= 0.5) {
            float side = min(floor((c.a - 0.5) * 6.0), 2.0);
            tone = (c.a - 0.5) * 6.0 - side;
            first = rampCount + side * needles;
            count = needles;
        }
    }
    tone = clamp(tone + (hash12(cellId) - 0.5) * 0.28, 0.0, 0.999);
    float glyph = ramp[int(first + tone * count)];

    float ink = 0.0;
    if (glyph >= 0.0) {
        vec2 inner = 0.5 + (vec2(local.x, 1.0 - local.y) - 0.5) * cellInAtlas;
        vec2 atlasCell = vec2(mod(glyph, atlasColumns), floor(glyph / atlasColumns));
        vec2 uv = (atlasCell + inner) / atlasColumns;
        float texelsPerPixel = (atlasSize / atlasColumns) * cellInAtlas.y / cellPx.y;
        float lod = clamp(log2(max(texelsPerPixel, 1e-6)), 0.0, 4.0);
        float dist = textureLod(atlas, uv, lod).r;
        // Gras seulement si les cases sont assez grandes : petites, les
        // lettres sont déjà épaissies (lecture d'un niveau de mipmap réduit)
        // et deviendraient des pavés.
        float boldHere = bold * clamp((cellPx.y - 8.0) / 6.0, 0.0, 1.0);
        float threshold = 0.5 - boldHere - clamp((texelsPerPixel - 1.0) * 0.5 * sdfPerTexel, 0.0, 0.3);
        float halfPixel = max(0.5 * texelsPerPixel * sdfPerTexel, 1e-4);
        ink = softEdges > 0.5 ? smoothstep(threshold - halfPixel, threshold + halfPixel, dist)
                              : step(threshold, dist);
    }

    // Fond sombre de la couleur de la pierre à ce pixel : la silhouette est
    // pleine (le décor ne se voit pas entre les lettres) et garde un léger
    // dégradé de lumière, sans bords de cases visibles.
    vec3 background = texture(sceneColor, gl_FragCoord.xy / screenSize).rgb * backgroundScale;
    gl_FragDepth = depth;
    finalColor = vec4(mix(background, c.rgb, ink), 1.0);
}
