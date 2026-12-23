#version 330

// Conversion en art ASCII d'une image cachée (couleur + profondeur).
// L'écran est découpé en cases (cellPx) à partir d'un point d'ancrage ;
// chaque case choisit un symbole et une couleur d'après l'image.

uniform sampler2D atlas;          // SDF des glyphes
uniform sampler2D sceneColor;     // rendu caché : rgb = couleur, a = présence (< 1 : vu à travers l'eau)
uniform sampler2D sceneDepth;     // profondeur du rendu caché
uniform vec2 screenSize;          // pixels
uniform vec2 anchor;              // origine de la grille (pixels, origine en bas à gauche)
uniform vec2 cellPx;              // taille d'une case (pixels)
uniform vec2 cellInAtlas;         // boîte d'un caractère dans sa case d'atlas
uniform float atlasColumns;
uniform float atlasSize;
uniform float sdfPerTexel;
uniform float softEdges;
uniform float ramp[24];           // rampe de tons : cases d'atlas (-1 = vide)
uniform float rampCount;
uniform float edgeGlyphs[4];      // | - / \ .
uniform float edgeThreshold;
uniform float exposure;
uniform float forcedDepth;        // >= 0 : profondeur imposée (sprite de la vue 2D)
uniform float backgroundScale;    // fond de la silhouette = couleur x ceci

out vec4 finalColor;

vec4 tap(vec2 px) {
    return texture(sceneColor, px / screenSize);
}

// Luminosité pondérée par la présence : le bord de la silhouette compte
// comme un contour.
float lumAt(vec2 px) {
    vec4 c = tap(px);
    return dot(c.rgb, vec3(0.299, 0.587, 0.114)) * c.a;
}

void main() {
    vec2 cellCoord = (gl_FragCoord.xy - anchor) / cellPx;
    vec2 cellId = floor(cellCoord);
    vec2 local = cellCoord - cellId;
    vec2 center = anchor + (cellId + 0.5) * cellPx;

    // 1. Présence, couleur moyenne et profondeur la plus proche, mesurées en
    //    5 points de la case.
    vec2 o = cellPx * 0.3;
    vec2 points[5] = vec2[](center, center + vec2(-o.x, -o.y), center + vec2(o.x, -o.y),
                            center + vec2(-o.x, o.y), center + o);
    float coverage = 0.0, hits = 0.0;
    vec3 color = vec3(0.0);
    float depth = 1.0;
    for (int i = 0; i < 5; i++) {
        vec4 c = tap(points[i]);
        coverage += c.a;
        color += c.rgb * c.a;
        if (c.a > 0.0) {
            hits += 1.0;
            depth = min(depth, texture(sceneDepth, points[i] / screenSize).r);
        }
    }
    if (hits < 1.5) discard;          // moins de 2 points sur 5 : case vide
    color /= coverage;
    float presence = coverage / hits;   // 1, sauf sous l'eau

    // 2. Contours : filtre de Sobel sur les cases voisines. gx et gy disent
    //    de combien la luminosité change de gauche à droite et de bas en haut.
    vec2 dx = vec2(cellPx.x, 0.0);
    vec2 dy = vec2(0.0, cellPx.y);
    float tl = lumAt(center - dx + dy), t = lumAt(center + dy), tr = lumAt(center + dx + dy);
    float l = lumAt(center - dx), r = lumAt(center + dx);
    float bl = lumAt(center - dx - dy), b = lumAt(center - dy), br = lumAt(center + dx - dy);
    float gx = (tr + 2.0 * r + br) - (tl + 2.0 * l + bl);
    float gy = (tl + 2.0 * t + tr) - (bl + 2.0 * b + br);
    float strength = length(vec2(gx, gy));

    float lum = dot(color, vec3(0.299, 0.587, 0.114));
    float tone = clamp(1.0 - exp(-lum * exposure * 2.0), 0.0, 0.999);

    // Silhouette exacte (pixel par pixel) : là où le personnage est présent,
    // un fond sombre de sa couleur passe sous les symboles. Le décor ne se
    // voit plus entre les caractères et la silhouette reste lisible.
    float here = tap(gl_FragCoord.xy).a;
    bool inside = here > (softEdges > 0.5 ? 0.02 : 0.5);

    float glyph;
    if (strength > edgeThreshold) {
        // Le contour est perpendiculaire au gradient : on choisit le trait
        // le plus proche de sa direction.
        float edgeAngle = mod(degrees(atan(gy, gx)) + 90.0, 180.0);
        int k = (edgeAngle < 22.5 || edgeAngle >= 157.5) ? 1 : (edgeAngle < 67.5 ? 2 : (edgeAngle < 112.5 ? 0 : 3));
        glyph = edgeGlyphs[k];
    } else {
        glyph = ramp[int(tone * rampCount)];
    }
    // 3. Dessin du symbole dans la case (comme pour l'eau).
    vec2 inner = 0.5 + (vec2(local.x, 1.0 - local.y) - 0.5) * cellInAtlas;
    vec2 atlasCell = vec2(mod(max(glyph, 0.0), atlasColumns), floor(max(glyph, 0.0) / atlasColumns));
    vec2 uv = (atlasCell + inner) / atlasColumns;
    float texelsPerPixel = (atlasSize / atlasColumns) * cellInAtlas.y / cellPx.y;
    float lod = clamp(log2(max(texelsPerPixel, 1e-6)), 0.0, 4.0);
    float dist = glyph < 0.0 ? 0.0 : textureLod(atlas, uv, lod).r;
    float threshold = 0.5 - clamp((texelsPerPixel - 1.0) * 0.5 * sdfPerTexel, 0.0, 0.3);

    // Couleur : teinte de l'image, intensité selon le ton (plancher pour
    // garder les zones sombres lisibles).
    vec3 hue = color / max(max(color.r, max(color.g, color.b)), 1e-4);
    vec3 glyphColor = hue * (0.30 + 0.75 * tone);

    // Fond de la silhouette : sombre, de la couleur de l'objet. Plus clair
    // quand les cases sont petites (de loin) : la forme reste lisible.
    vec3 background = color * backgroundScale;

    float halfPixel = max(0.5 * texelsPerPixel * sdfPerTexel, 1e-4);
    float ink = softEdges > 0.5 ? smoothstep(threshold - halfPixel, threshold + halfPixel, dist)
                                : step(threshold, dist);

    gl_FragDepth = forcedDepth >= 0.0 ? forcedDepth : depth;
    if (inside) {
        // Dans la silhouette : pixel opaque (sauf sous l'eau), symbole mélangé au fond sombre.
        finalColor = vec4(mix(background, glyphColor, ink), here);
    } else {
        // Hors silhouette (bord de case) : seul le symbole est dessiné.
        if (softEdges > 0.5) {
            if (ink <= 0.0) discard;
            finalColor = vec4(glyphColor, ink * presence);
        } else {
            if (ink < 0.5) discard;
            finalColor = vec4(glyphColor, 1.0);
        }
    }
}
