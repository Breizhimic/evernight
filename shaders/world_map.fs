#version 330

// Carte du jeu (render/world_map). Deux modes :
//  0 : contenu exploré, peint dans une image cachée : couleurs des zones,
//      relief ombré, courbes de niveau, eau (plus sombre au large), trait
//      de côte ;
//  1 : composition à l'écran : ce contenu là où l'on a exploré, ailleurs un
//      fond sombre où l'on ne voit que les côtes et les frontières des zones
//      (en pointillés) ; bord nuageux entre les deux ; masque rond
//      (mini-carte).

in vec2 fragTexCoord;

uniform sampler2D texture0;    // mode 1 : contenu (image cachée)
uniform sampler2D colorMap;    // rgb : couleur de la zone ; a : hauteur / heightScale
uniform sampler2D coastMap;    // m à la côte (> 0 dans l'eau)
uniform sampler2D borderMap;   // frontières des zones
uniform sampler2D exploreMap;  // zones explorées (0..1)
uniform int mode;
uniform vec4 viewRect;         // x0, z0, largeur, profondeur couvertes (m)
uniform vec4 mapRect;          // grilles de la carte
uniform vec4 exploreRect;      // grille des zones explorées
uniform float mpp;             // m par pixel
uniform float circle;          // 1 : mini-carte ronde
uniform float heightScale;     // m pour alpha = 1
uniform vec2 texel;            // 1 / taille de colorMap
uniform float cellSize;        // m par case de colorMap
uniform float darkness;        // 0 : carte claire ; 1 : carte de nuit ([map] darkness)
uniform sampler2D forestMap;   // densité des forêts (même rectangle que colorMap)
uniform float hasForest;
uniform vec4 contentUV;        // mode 1 : place de la vue dans l'image cachée (u gauche, v haut, largeur, hauteur)

out vec4 finalColor;

float hash(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}

// Trait d'épaisseur ~`px` pixels là où v vaut 0 (v en m).
float inkLine(float v, float px) {
    float w = px * mpp;
    return 1.0 - smoothstep(0.5 * w, 1.5 * w, abs(v));
}

// Ambiance de nuit : couleurs moins saturées, un peu plus froides, plus
// sombres (les tons moyens baissent plus que les clairs : pow).
vec3 nightGrade(vec3 c) {
    float l = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 cool = mix(c, l * vec3(0.78, 0.90, 1.12), 0.40);
    vec3 night = pow(max(cool, vec3(0.0)), vec3(1.35)) * 0.42;
    return mix(c, night, darkness);
}

vec3 paintedMap(vec2 world, vec2 m) {
    bool outside = any(lessThan(m, vec2(0.0))) || any(greaterThan(m, vec2(1.0)));
    float coast = outside ? 300.0 : texture(coastMap, m).r;
    vec4 c = texture(colorMap, m);
    vec3 col;
    if (coast > 0.0) {
        // Eau : claire près du bord, sombre au large, reflets légers.
        float depth = smoothstep(0.0, 160.0, coast);
        col = mix(vec3(0.42, 0.58, 0.66), vec3(0.16, 0.27, 0.40), depth);
        col *= 0.96 + 0.08 * noise(world * 0.02);
    } else {
        // Terre : couleur de la zone, relief ombré (lumière du nord-ouest,
        // relief exagéré), courbes de niveau tous les 5 m (plus marquées
        // tous les 20 m), effacées quand elles deviennent trop serrées.
        float h = c.a * heightScale;
        float hx = (texture(colorMap, m + vec2(texel.x, 0.0)).a - texture(colorMap, m - vec2(texel.x, 0.0)).a) * heightScale;
        float hz = (texture(colorMap, m + vec2(0.0, texel.y)).a - texture(colorMap, m - vec2(0.0, texel.y)).a) * heightScale;
        vec3 n = normalize(vec3(-hx * 3.0, 2.0 * cellSize, -hz * 3.0));
        float shade = clamp(0.72 + 0.5 * dot(n, normalize(vec3(-0.55, 0.7, -0.45))) - 0.25, 0.55, 1.15);
        col = c.rgb * shade;
        float ci = h / 5.0;
        float fw = fwidth(ci);
        float d = abs(fract(ci + 0.5) - 0.5) / max(fw, 1e-4);
        // Pas de courbe à 0 m : elle couvrirait les plaines côtières entières
        // (hauteur arrondie à 0) d'une tache sombre au bord en escalier.
        float line = (1.0 - smoothstep(0.5, 1.3, d)) * (1.0 - smoothstep(0.25, 0.6, fw)) * step(0.5, ci);
        bool major = abs(mod(floor(ci + 0.5), 4.0)) < 0.5;
        col *= 1.0 - line * (major ? 0.28 : 0.14);
        // Forêts : plus sombres, d'un vert plus froid, tachetées de houppiers
        // (taches de ~3 à 8 m), bord progressif.
        if (hasForest > 0.5) {
            float f = texture(forestMap, m).r;
            float canopy = smoothstep(0.12, 0.55, f);
            float crowns = noise(world * 0.32) * 0.6 + noise(world * 0.85) * 0.4;
            vec3 forestCol = c.rgb * vec3(0.5, 0.64, 0.46) * shade * (0.65 + 0.6 * crowns);
            col = mix(col, forestCol, 0.85 * canopy);
        }
        // Grain du papier.
        col *= 0.95 + 0.1 * noise(world * 0.08);
    }
    // Trait de côte.
    col = mix(col, vec3(0.16, 0.14, 0.13), 0.85 * inkLine(coast, 1.3));
    return nightGrade(col);
}

// Grande carte vue de près : un houppier par case de 3,2 m, serrés là où la
// forêt est dense, rares ailleurs. Mêmes couleurs que les vrais arbres de la
// mini-carte (WorldMap::drawOverlays).
vec3 crowns(vec3 col, vec2 world) {
    const float kCell = 3.2;
    float shade = 1.0 - 0.5 * darkness;
    vec3 tint = vec3(0.92, 0.97, 1.0) * shade, dark = vec3(30.0, 52.0, 32.0) / 255.0 * tint, light = vec3(52.0, 84.0, 50.0) / 255.0 * tint;
    vec2 cell = floor(world / kCell);
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            vec2 c = cell + vec2(i, j);
            vec2 at = (c + 0.15 + 0.7 * vec2(hash(c + 7.3), hash(c + 19.1))) * kCell;
            vec2 m = (at - mapRect.xy) / mapRect.zw;
            if (texture(coastMap, m).r > -1.0) continue;
            if (hash(c + 3.7) > mix(0.04, 0.9, smoothstep(0.15, 0.5, texture(forestMap, m).r))) continue;
            float r = mix(1.1, 2.8, hash(c + 11.9));
            float px = 0.5 * mpp;
            col = mix(col, dark, 0.92 * (1.0 - smoothstep(r - px, r + px, distance(world, at))));
            col = mix(col, light, 0.92 * (1.0 - smoothstep(0.6 * r - px, 0.6 * r + px, distance(world, at - 0.25 * r))) * step(3.0 * mpp, r));
        }
    }
    return col;
}

void main() {
    if (mode == 0) {
        vec2 world = viewRect.xy + fragTexCoord * viewRect.zw;
        vec2 m = (world - mapRect.xy) / mapRect.zw;
        vec3 col = paintedMap(world, m);
        if (circle < 0.5 && hasForest > 0.5 && mpp < 1.6) col = crowns(col, world);
        finalColor = vec4(col, 1.0);
        return;
    }

    // Composition. Image cachée retournée : coordonnées monde depuis le bas.
    vec2 uv = vec2((fragTexCoord.x - contentUV.x) / contentUV.z, (contentUV.y - fragTexCoord.y) / contentUV.w);
    if (circle > 0.5 && length(uv - 0.5) > 0.5) discard;
    vec2 world = viewRect.xy + uv * viewRect.zw;
    vec2 m = (world - mapRect.xy) / mapRect.zw;
    vec3 content = texture(texture0, fragTexCoord).rgb;

    // Inexploré : fond sombre, côte en trait clair, frontières des zones en
    // pointillés, quadrillage d'1 km, teinte très légère de la zone.
    bool outside = any(lessThan(m, vec2(0.0))) || any(greaterThan(m, vec2(1.0)));
    float coast = outside ? 300.0 : texture(coastMap, m).r;
    vec3 fog;
    if (coast > 0.0) {
        fog = vec3(0.10, 0.12, 0.17);
    } else {
        fog = mix(vec3(0.20, 0.22, 0.26), texture(colorMap, m).rgb * 0.45, 0.14);
        float border = outside ? 0.0 : smoothstep(0.2, 0.5, texture(borderMap, m).r);
        float dash = step(0.4, fract((world.x + world.y) / (9.0 * mpp)));
        fog = mix(fog, vec3(0.56, 0.59, 0.64), 0.75 * border * dash);
    }
    vec2 g = abs(fract(world / 1000.0 + 0.5) - 0.5) * 1000.0;
    float grid = 1.0 - smoothstep(0.4 * mpp, 1.2 * mpp, min(g.x, g.y));
    fog += vec3(0.04, 0.045, 0.05) * grid;
    fog = mix(fog, vec3(0.62, 0.66, 0.72), 0.8 * inkLine(coast, 1.2));
    fog *= 1.0 - 0.4 * darkness;   // reste plus sombre que l'exploré

    // Bord nuageux : la valeur explorée (bord progressif) plus un bruit.
    float explored = texture(exploreMap, (world - exploreRect.xy) / exploreRect.zw).r;
    float cloud = noise(world * 0.025) * 0.6 + noise(world * 0.08) * 0.4;
    float e = smoothstep(0.35, 0.65, explored + (cloud - 0.5) * 0.45);
    vec3 col = mix(fog, content, e);
    // Liseré clair le long du bord de l'exploré.
    col += vec3(0.10, 0.09, 0.07) * (1.0 - 0.5 * darkness) * (1.0 - abs(e * 2.0 - 1.0)) * step(0.02, e) * step(e, 0.98);
    finalColor = vec4(col, 1.0);
}
