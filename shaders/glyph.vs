#version 330

// Un glyphe = un carré (2 triangles) recopié une fois par instance.
// Les attributs d'instance correspondent à render::GlyphInstance (40 octets).
layout(location = 0) in vec2 corner;         // coin du carré, dans [-0.5, 0.5]
layout(location = 1) in vec4 instPosSize;    // xyz = centre (m), w = côté (m)
layout(location = 2) in vec4 instRotation;   // quaternion (x, y, z, w)
layout(location = 3) in vec4 instColor;      // rgb = couleur, a = souplesse (0 = rigide)
layout(location = 4) in float instGlyph;     // numéro de case dans l'atlas

uniform mat4 mvp;              // vue x projection de la caméra
uniform float atlasColumns;    // cases par ligne de l'atlas
uniform float time;            // secondes

// « Pousseurs » : ce qui écarte l'herbe, un chemin : 0 = le joueur, puis sa
// traînée de la plus récente à la plus ancienne.
// xy = position (x, z), z = rayon (m), w = force (0 = inactif).
uniform vec4 pushers[16];
uniform vec4 pushBox;          // xmin, zmin, xmax, zmax : hors de la boîte, rien à chercher

// Brins debout : rétrécissent puis disparaissent entre x et y mètres de la
// caméra (fondu continu : pas de frontière visible entre zones de détail).
uniform vec2 bladeFade;

// Fausses ombres : xy = centre (x, z), z = rayon, w = force ; direction
// d'étirement (x, z) et longueur relative dans shadowDirs.
uniform vec4 shadowCasters[24];
uniform vec4 shadowDirs[24];

// Ombres portées de la vue 2D (render/shadow_map) : image écran, r = lune,
// g = lumière ponctuelle n° shadowLight. Lue sous le pied du glyphe.
uniform sampler2D shadowMap;
uniform float shadowMapOn;
uniform int shadowLight;
uniform float shadowStrength;

#include "noise.glsl"
#include "lighting.glsl"
#include "terrain.glsl"
#include "wind.glsl"

out vec2 fragUV;
out vec4 fragColor;
out float fragFog;
noperspective out vec3 fragNdc;

// Assombrissement par les fausses ombres en (x, z) : ellipses étirées à
// l'opposé de la lumière, plus sombres au centre.
float shadowAt(vec2 p) {
    float lit = 1.0;
    for (int i = 0; i < 24; i++) {
        vec4 c = shadowCasters[i];
        if (c.w <= 0.0) continue;
        vec2 dir = shadowDirs[i].xy;
        float stretch = shadowDirs[i].z;
        vec2 d = p - c.xy;
        float along = dot(d, dir);
        // Le centre de l'ombre est décalé vers l'arrière de l'objet.
        float a = (along - c.z * stretch * 0.5) / (c.z * (1.0 + stretch));
        float b = (d.x * dir.y - d.y * dir.x) / c.z;
        float e = a * a + b * b;
        lit *= 1.0 - c.w * (1.0 - smoothstep(0.25, 1.0, e));
    }
    return lit;
}

// Rotation d'un vecteur par un quaternion unitaire.
vec3 rotate(vec4 q, vec3 v) {
    return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v);
}

void main() {
    // Glyphe debout (normale horizontale) ou couché (normale verticale) ?
    float upright = 1.0 - abs(rotate(instRotation, vec3(0.0, 0.0, 1.0)).y);

    float size = instPosSize.w;
    vec3 base3 = instPosSize.xyz;
    if (upright > 0.5 && bladeFade.y > 0.0) {
        float fade = 1.0 - smoothstep(bladeFade.x, bladeFade.y, distance(base3.xz, viewPos.xz));
        // Le pied reste au sol pendant que le brin rapetisse.
        base3.y -= 0.375 * size * (1.0 - fade);
        size *= fade;
    }
    vec3 world = base3 + rotate(instRotation, vec3(corner, 0.0) * size);
    float flex = instColor.a;
    float shade = 1.0;

    if (flex > 0.0) {
        vec2 base = instPosSize.xz;

        float gust = gustAt(base);

        // Petite oscillation propre à chaque brin, en travers du vent.
        float sway = sin(time * 2.7 + hash12(base) * 6.2832);
        vec2 across = vec2(-windDir.y, windDir.x);
        vec2 push = (windDir * (0.3 + 1.2 * gust) + across * sway * 0.15) * windStrength;
        // Arbres : tout l'arbre se balance avec les rafales, d'autant plus que
        // le glyphe est haut (le pied du tronc reste fixe). Vent seul : le
        // joueur n'écarte pas la cime.
        if (treeSway > 0.0) {
            // Hauteur au-dessus du sol (pas l'altitude : sur une colline,
            // le feuillage ne doit pas glisser hors de sa silhouette).
            world.xz += treeSwayAt(gust, max(base3.y - terrainHeight(instPosSize.xz), 0.0));
        }

        // Écrasement : le chemin des pousseurs couche les brins dans le sens
        // de la marche (à peine vers les bords : sinon ils s'écartent en une
        // tranchée de terre nue), d'autant plus fort qu'ils sont près (courbe
        // en (1 - d/r)², rayon et force pris le long du segment) : traînée
        // continue quelle que soit la vitesse. Le plus fort l'emporte (pas
        // de double poussée aux coudes). Chaque brin a sa part de hasard,
        // en direction et en distance : pas de bord net.
        float trampled = 0.0;
        float own = hash12(base * 7.3 + 1.7);
        if (all(greaterThan(base, pushBox.xy)) && all(lessThan(base, pushBox.zw))) {
            vec2 trample = vec2(0.0);
            for (int i = 0; i < 16; i++) {
                vec4 a = pushers[i];
                vec4 b = a;   // dernier point, ou chemin coupé : un disque
                if (i < 15) {
                    vec4 n = pushers[i + 1];
                    vec2 gap = n.xy - a.xy;
                    if ((a.w > 0.0 || n.w > 0.0) && dot(gap, gap) < 9.0) b = n;
                }
                if (a.w <= 0.0 && b.w <= 0.0) continue;
                vec2 ab = b.xy - a.xy;
                float len2 = dot(ab, ab);
                float t = len2 > 1e-6 ? clamp(dot(base - a.xy, ab) / len2, 0.0, 1.0) : 0.0;
                vec2 away = base - (a.xy + ab * t);
                float d = length(away);
                float r = mix(a.z, b.z, t) * (0.7 + 0.6 * own);
                if (d >= r) continue;
                float k = 1.0 - d / r;
                k *= k * mix(a.w, b.w, t);
                if (k > trampled) {
                    trampled = k;
                    // a est le plus récent : -ab = sens de la marche (nul à l'arrêt : en rond).
                    vec2 lay = (d > 1e-4 ? away / d : vec2(0.0, 1.0)) * (len2 > 1e-4 ? 0.35 : 1.0) - (len2 > 1e-4 ? ab / sqrt(len2) : vec2(0.0));
                    float turn = (hash12(base * 3.1) - 0.5) * 1.4;
                    trample = mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * normalize(lay) * k;
                }
            }
            push += trample;
        }
        // Un brin ne peut pas se coucher plus qu'à l'horizontale.
        float pushLength = length(push);
        if (pushLength > 1.3) push *= 1.3 / pushLength;

        // Le pied reste fixe, le haut se déplace : le brin se courbe.
        // h = 0 en bas du carré, 1 en haut ; h² donne une courbure douce.
        float h = corner.y + 0.5;
        vec2 offset = push * (flex * h * h * size);
        world.xz += offset;
        // Un brin couché est moins haut : son sommet descend (sans passer
        // sous le sol).
        world.y -= upright * min(0.5 * dot(offset, offset) / max(size, 1e-3), 0.7 * h * h * size);

        // Reflet de rafale : les brins couchés renvoient plus de lumière.
        shade *= 1.0 + 0.35 * gust * flex;
        // Herbe écrasée : un peu plus sombre (on voit le dessous des brins).
        shade *= 1.0 - 0.15 * min(trampled, 1.0);
        // Brin debout : pied dans l'ombre, pointe éclairée.
        shade *= mix(1.0, mix(0.45, 1.1, h), upright);
    }

    gl_Position = mvp * vec4(world, 1.0);
    fragNdc = gl_Position.xyz / gl_Position.w;

    // Lumière reçue (normale vers le ciel, un peu « enveloppante » pour les
    // brins fins) et fausses ombres pour ce qui est près du sol.
    // Ombres portées : lues à l'endroit de l'écran où se trouve le pied du
    // glyphe (sur le relief). Seulement près du sol.
    float groundY = terrainHeight(instPosSize.xz);
    bool nearGround = instPosSize.y - groundY < 0.4;
    vec2 shadow = vec2(0.0);
    if (shadowMapOn > 0.5 && nearGround) {
        vec4 footClip = mvp * vec4(instPosSize.x, groundY, instPosSize.z, 1.0);
        vec2 footUV = footClip.xy / footClip.w * 0.5 + 0.5;
        shadow = textureLod(shadowMap, footUV, 0.0).rg * shadowStrength;
    }
    vec3 light = sceneLightingShadowed(world, vec3(0.0, 1.0, 0.0), 0.6, shadow, shadowLight);
    if (nearGround) light *= shadowAt(instPosSize.xz);
    fragFog = fogAmount(world);

    // Case de l'atlas : colonne et ligne à partir du numéro.
    float index = floor(instGlyph + 0.5);
    vec2 cell = vec2(mod(index, atlasColumns), floor(index / atlasColumns));
    // Haut du carré (corner.y = +0.5) = haut de la case (v le plus petit).
    vec2 inCell = vec2(corner.x + 0.5, 0.5 - corner.y);
    fragUV = (cell + inCell) / atlasColumns;
    fragColor = vec4(softClip(instColor.rgb * shade * light), 1.0);
}
