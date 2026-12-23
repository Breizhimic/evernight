#version 330

// Eau en art ASCII : la surface est découpée en une grille fixe de cases.
// Chaque case calcule le reflet du ciel vu à travers les vagues, puis choisit
// un symbole (selon la luminosité) et une couleur (selon le reflet).

in vec3 worldPos;
in float bankDist;              // rivière : m jusqu'à la berge (< 0 sous la berge)
in vec2 flowVel;                // rivière : courant (m/s, vers l'aval)
in float bankRough;             // rivière : m dont la berge avance ou recule
uniform float riverMode;        // 1 = rubans des rivières (pas de masque)
float surfaceY;                 // hauteur de la surface au point dessiné (m)

uniform sampler2D atlas;        // SDF des glyphes
uniform sampler2D waterMask;    // distance lisse à la côte (m) : > 0 dans l'eau, < 0 sur la terre
uniform sampler2D waterBody;    // étendue d'eau la plus proche (x 255), lue sans filtrage
uniform float bodyId;           // numéro de l'étendue d'eau dessinée (0 = mer)
uniform float atlasColumns;
uniform float atlasSize;
uniform float sdfPerTexel;
uniform float softEdges;        // 1 = bords adoucis (alpha-to-coverage)

uniform vec4 maskRect;          // xy = coin (x, z) du masque, zw = taille (m)
uniform float maskMeters;       // m : distance où l'eau est « au large » x 2 (écume, fond)
uniform float wadeDistance;     // m : largeur de la bande où l'on peut marcher
uniform float time;             // secondes
uniform vec2 cellSize;          // taille d'une case de niveau 0 (m)
uniform float pixelsPerMeter;   // pixels occupés par 1 m vu à 1 m de distance
uniform float cellPixels;       // taille voulue d'une case à l'écran (px)
uniform float rainSplash;       // gouttes de pluie sur l'eau (0 = pas de pluie)
uniform float moonLight;        // clarté de la lune, sans les éclairs
uniform vec2 cellInAtlas;       // part de la case d'atlas occupée par un caractère
uniform float ramp[16];         // cases d'atlas, du moins au plus encré (-1 = vide)
uniform float rampCount;
uniform float exposure;         // luminosité -> position dans la rampe
uniform float waveStrength;     // multiplie la pente des vagues

// Reflet de la scène : image rendue depuis une caméra symétrique sous l'eau.
uniform sampler2D reflectionTex;   // rgb = couleur reflétée, a = présence
uniform mat4 viewProj;             // caméra principale : monde -> écran
uniform float reflectionStrength;
// Vue 2D : le reflet est déjà dessiné tête en bas sous chaque objet, à sa
// place à l'écran (pas de retournement) ; la carte est vue de dessus (cases
// non écrasées) ; le regard part d'un œil virtuel au sud, en hauteur (vue de
// trois quarts) : presque parallèle, assez convergent pour qu'un reflet de
// lune scintille à un endroit de l'eau. w = 0 : rendu 3D.
uniform float reflectionFlip;      // 1 = image miroir à retourner (rendu 3D)
uniform vec4 eye2d;                // xyz = œil virtuel, w = 1 en vue 2D

// Anneaux autour du personnage : xy = centre (x, z), z = instant de
// naissance (s), w = force (0 = inactif).
uniform vec4 rings[24];
uniform float ringSpeed;           // m/s : vitesse du front de l'onde
uniform float ringLife;            // s
uniform float ringStrength;        // pente des ondes
uniform float ringWavelength;      // m entre deux crêtes
uniform float ringWidth;           // m : largeur du paquet de crêtes derrière le front
uniform float ringBrightness;      // éclaircissement des crêtes / assombrissement des creux
uniform float ringGlyphs[2];       // symboles réservés aux crêtes : faible, forte (-1 = rampe)

// Sillage (barque, nageur) : chemin des dernières positions, du point 0 (qui
// suit) au plus ancien ; xy = (x, z), z = instant de passage (s), w = vitesse
// (m/s, 0 = pas de sillage).
uniform vec4 wake[16];
uniform vec4 wakeBox;              // xmin, zmin, xmax, zmax : hors de la boîte, rien à chercher
uniform float wakeLife;            // s
uniform float wakeWidth;           // m : demi-largeur au départ

// Lune (moonDir), feux (lightPos...), brouillard, caméra (viewPos).
#include "noise.glsl"
#include "lighting.glsl"

out vec4 finalColor;

const float PI = 3.14159265;
const float EDGE = 0.5;

// Bruit des côtes : copie exacte de world::Island::shoreWiggle (mêmes
// hasards entiers que src/world/noise.h), pour que l'eau suive la même côte
// que le sable posé par le moteur.
uniform float shoreNoise;          // amplitude (m), 0 = rien
uniform int shoreSeed;

uint hash32(uint x) {
    x ^= x >> 16u;
    x *= 0x7feb352du;
    x ^= x >> 15u;
    x *= 0x846ca68bu;
    x ^= x >> 16u;
    return x;
}

float unitFloat(uint h) {
    return float(h >> 8u) * (1.0 / 16777216.0);
}

// Entier -> uint en gardant les bits (complément à deux), comme le C++ :
// uint(x) d'un entier négatif n'est pas garanti en GLSL (souvent 0).
uint bitsOf(int x) {
    return x >= 0 ? uint(x) : ~uint(-(x + 1));
}

float cornerNoise(int x, int y, uint seed) {
    return unitFloat(hash32(bitsOf(x) * 0x8da6b343u ^ bitsOf(y) * 0xd8163841u ^ hash32(seed)));
}

float valueNoiseInt(vec2 p, uint seed) {
    vec2 f = floor(p);
    ivec2 i = ivec2(f);
    vec2 t = p - f;
    t = t * t * (3.0 - 2.0 * t);
    float a = cornerNoise(i.x, i.y, seed), b = cornerNoise(i.x + 1, i.y, seed);
    float c = cornerNoise(i.x, i.y + 1, seed), d = cornerNoise(i.x + 1, i.y + 1, seed);
    float top = a + (b - a) * t.x;
    float bottom = c + (d - c) * t.x;
    return top + (bottom - top) * t.y;
}

float shoreWiggle(vec2 p) {
    if (shoreNoise <= 0.0) return 0.0;
    float sum = 0.0, amplitude = 0.5, total = 0.0;
    vec2 q = p * 0.03;
    for (int i = 0; i < 3; i++) {
        sum += amplitude * valueNoiseInt(q, uint(shoreSeed) + uint(i) * 101u);
        total += amplitude;
        q *= 2.0;
        amplitude *= 0.5;
    }
    return (sum / total - 0.5) * 2.0 * shoreNoise;
}

// Berges irrégulières : copie exacte de world::RiverNetwork::bankNoise.
float bankNoise(vec2 p) {
    return 1.2 * valueNoiseInt(p * 0.45, uint(shoreSeed) + 311u) + 0.8 * valueNoiseInt(p * 1.1, uint(shoreSeed) + 421u) - 1.0;
}

// Lune reflétée (vue 2D) : rayon du disque sur l'eau (m).
const float MOON_RADIUS = 1.25;

// Pente de la surface (dh/dx, dh/dz) : somme de vagues sinusoïdales de
// directions et de longueurs différentes. Pas de géométrie : seule la
// normale est déformée, ce qui suffit à faire bouger les reflets.
// Une vague plus courte que ~2 cases ne peut pas être dessinée par la grille
// (elle deviendrait du bruit) : on l'atténue selon la taille des cases.
vec2 waveSlope(vec2 p, float t, float cellLen) {
    const vec2 dirs[5] = vec2[](vec2(1.0, 0.25), vec2(-0.55, 1.0), vec2(0.3, -1.0),
                                vec2(0.85, 0.7), vec2(-1.0, -0.35));
    const float lengths[5] = float[](3.3, 1.9, 1.2, 0.75, 0.5);     // m
    const float slopes[5] = float[](0.07, 0.06, 0.05, 0.04, 0.03);  // pente max
    vec2 s = vec2(0.0);
    for (int i = 0; i < 5; i++) {
        vec2 d = normalize(dirs[i]);
        float k = 2.0 * PI / lengths[i];
        float speed = sqrt(9.81 / k);          // vitesse d'une vague d'eau profonde
        float phase = k * (dot(d, p) - speed * t * 0.5);
        float resolved = mix(0.25, 1.0, smoothstep(1.5, 3.0, lengths[i] / cellLen));
        s += d * slopes[i] * resolved * cos(phase);
    }
    return s;
}

// Taille des cases : elles gardent à peu près la même taille à l'écran (comme
// celles du personnage), quelle que soit la distance. Les cases de niveau L
// mesurent cellSize * 2^L : chaque case de niveau L+1 contient exactement
// 2 x 2 cases de niveau L, et la grille reste fixe dans le monde.
// levelAt(p) : niveau (non entier) dont la case ferait cellPixels à l'écran
// au point p (x, z) de la surface.
float levelAt(vec2 p) {
    vec3 p3 = vec3(p.x, surfaceY, p.y);
    float depth = max((viewProj * vec4(p3, 1.0)).w, 0.05);   // distance le long de la visée
    vec3 toEye = viewPos - p3;
    // Vue de biais, la case est écrasée en hauteur : on prend son côté moyen.
    // Vue 2D : la carte est vue de dessus, rien n'est écrasé.
    float facing = eye2d.w > 0.5 ? 1.0 : max(toEye.y / length(toEye), 0.05);
    float side = sqrt(cellSize.x * cellSize.y) * pixelsPerMeter / depth * sqrt(facing);
    return clamp(log2(cellPixels / side), -4.0, 6.0);
}

// Ciel de nuit vu dans la direction r : dégradé, étoiles, lune et son halo,
// voilés par les nuages comme la lumière de la lune (0,37 : temps calme).
vec3 sky(vec3 r) {
    float e = clamp(r.y, 0.0, 1.0);
    float clear = clamp(moonLight / 0.37, 0.0, 1.0);
    vec3 c = mix(vec3(0.08, 0.10, 0.18), vec3(0.012, 0.016, 0.04), sqrt(e));

    // Étoiles : le ciel est projeté sur un plan et découpé en cellules ; une
    // cellule sur ~60 contient une étoile. Les vagues les font scintiller.
    vec2 sp = r.xz / max(r.y, 0.05) * 30.0;
    vec2 starCell = floor(sp);
    float starHash = hash12(starCell);
    float star = step(0.984, starHash) * smoothstep(0.45, 0.1, length(fract(sp) - 0.5));
    c += vec3(0.55, 0.6, 0.75) * star * (0.4 + 0.6 * fract(starHash * 91.0)) * clear;

    float m = max(dot(r, moonDir), 0.0);
    float disc = smoothstep(0.9945, 0.9962, m);              // ~5,5° de rayon
    float halo = pow(m, 60.0) * 0.5 + pow(m, 8.0) * 0.06;
    return c + vec3(0.80, 0.86, 1.0) * (disc * 1.6 + halo) * clear;
}

void main() {
    // Dérivées calculées d'abord (avant tout discard), pour les cases de
    // niveau 0 : coordonnées continues en cases et en texels d'atlas.
    vec2 baseCoord = worldPos.xz / cellSize;
    vec2 texel = baseCoord * cellInAtlas * (atlasSize / atlasColumns);
    vec2 tdx = dFdx(texel);
    vec2 tdy = dFdy(texel);
    float texelsPerPixel0 = sqrt(max(dot(tdx, tdx), dot(tdy, tdy)));
    vec2 cellsPerPixel0 = fwidth(baseCoord);

    // Terre : rien à dessiner. Point d'une autre étendue d'eau (la mer sous
    // un lac, un autre lac) : rien non plus, c'est son plan qui le dessine.
    // Le masque garde la distance lisse à la côte, un texel par case de la
    // carte (le filtrage bilinéaire refait la lecture du moteur) ; on y
    // ajoute le bruit des côtes, comme le moteur. L'eau dépasse de 30 cm
    // sous la plage : pas de fente entre les deux.
    // Rivière (ruban) : la distance à la berge vient du ruban lui-même, plus
    // son irrégularité.
    surfaceY = worldPos.y;
    float coast;
    if (riverMode > 0.5) {
        coast = bankDist + bankRough * bankNoise(worldPos.xz);
        // Dans la mer ou un lac (embouchure, rivière qui traverse un lac) :
        // leur plan dessine l'eau là où leur côte est plus loin que la berge.
        // Ailleurs, le ruban le recouvre : l'écume de la côte barrerait
        // l'embouchure d'un trait.
        vec2 seaUV = (worldPos.xz - maskRect.xy) / maskRect.zw;
        float sea = texture(waterMask, seaUV).r;
        if (abs(sea) <= 4.0 * shoreNoise + 2.0) sea += shoreWiggle(worldPos.xz);
        if (sea > coast) discard;
    } else {
        vec2 maskUV = (worldPos.xz - maskRect.xy) / maskRect.zw;
        float smoothDistance = texture(waterMask, maskUV).r;
        coast = smoothDistance;
        if (abs(smoothDistance) <= 4.0 * shoreNoise + 2.0) coast += shoreWiggle(worldPos.xz);
        ivec2 bodySize = textureSize(waterBody, 0);
        ivec2 bodyTexel = clamp(ivec2(maskUV * vec2(bodySize)), ivec2(0), bodySize - 1);
        if (abs(texelFetch(waterBody, bodyTexel, 0).r * 255.0 - bodyId) > 0.5) discard;
    }
    if (coast < -0.3) discard;
    float water = clamp(0.5 + coast / maskMeters, 0.0, 1.0);
    float shore = 1.0 - smoothstep(0.5, 0.6, water);    // 1 contre la côte, 0 au large

    // Niveau des cases ici. Près du passage d'un niveau au suivant, chaque
    // grande case (niveau fin + 1) choisit au hasard d'être dessinée entière
    // ou en 4 petites, avec une probabilité qui suit la distance : la
    // transition se fait case par case, sans symboles superposés ni bande
    // floue. Le choix est calculé au centre de la grande case : tous ses
    // pixels font le même. Hors de cette bande, une seule taille : les cases
    // font de 0,7 à 1,4 fois cellPixels à l'écran.
    float fine = floor(levelAt(worldPos.xz));
    vec2 coarseSize = cellSize * exp2(fine + 1.0);
    vec2 coarseId = floor(worldPos.xz / coarseSize);
    float coarseShare = smoothstep(0.38, 0.62, levelAt((coarseId + 0.5) * coarseSize) - fine);
    float level = hash12(coarseId + fine * 37.1 + 0.5) < coarseShare ? fine + 1.0 : fine;
    float scale = exp2(level);
    vec2 cs = cellSize * scale;                         // taille de la case (m)
    float cellLen = sqrt(cs.x * cs.y);
    float texelsPerPixel = texelsPerPixel0 / scale;
    float salt = level * 17.3;                          // hasard différent à chaque niveau

    // Case de la grille : tout le calcul du reflet se fait au centre de la
    // case, pour qu'elle n'affiche qu'un seul symbole.
    vec2 cellCoord = worldPos.xz / cs;
    vec2 cellId = floor(cellCoord);
    vec2 local = cellCoord - cellId;
    vec2 center = (cellId + 0.5) * cs;

    // Rivière : les vagues descendent avec le courant. Décalées depuis le
    // début de la partie, elles se cisailleraient sans fin dans les virages :
    // deux copies, décalées de 4 s au plus, se relaient (chacune s'efface
    // quand elle repart de zéro ; la racine garde la hauteur des vagues).
    vec2 slope;
    if (riverMode > 0.5) {
        float a = fract(time * 0.25), b = fract(time * 0.25 + 0.5), w = abs(2.0 * a - 1.0);
        slope = mix(waveSlope(center - flowVel * 4.0 * a, time, cellLen), waveSlope(center - flowVel * 4.0 * b, time, cellLen), w) /
                sqrt(w * w + (1.0 - w) * (1.0 - w));
    } else {
        slope = waveSlope(center, time, cellLen);
    }
    slope *= waveStrength;

    // Anneaux : chaque anneau est un paquet de 2 ou 3 crêtes concentriques.
    // Le front avance à ringSpeed ; les crêtes le suivent sur ringWidth.
    // La hauteur h (+ crête, - creux) éclaircit ou assombrit directement les
    // cases, ce qui change leur symbole : on voit des cercles même avec des
    // cases de 11 x 17 cm. La pente correspondante fait onduler le reflet.
    float ripple = 0.0;   // hauteur : + crête, - creux
    float foamRing = 0.0; // crêtes étroites (~1 case), dessinées en écume
    float k = 6.2831853 / ringWavelength;
    // Cases trop grandes pour dessiner chaque crête (loin) : le paquet de
    // crêtes devient un seul anneau d'écume, aussi large que lui.
    float resolved = smoothstep(0.7, 0.35, cellLen / ringWavelength);
    for (int i = 0; i < 24; i++) {
        vec4 ring = rings[i];
        float age = time - ring.z;
        if (ring.w <= 0.0 || age < 0.0 || age > ringLife) continue;
        vec2 d = center - ring.xy;
        float dist = length(d);
        float x = dist - age * ringSpeed;                  // < 0 : derrière le front
        // Enveloppe : nulle devant le front, maximale juste derrière, puis
        // retombe sur ringWidth (les crêtes intérieures sont plus faibles).
        float envelope = (1.0 - smoothstep(-0.03, 0.03, x)) * exp(x / (0.5 * ringWidth));
        envelope *= smoothstep(0.0, 0.25, dist);           // pas de pic au centre
        // Amortissement : avec l'âge et en s'élargissant (l'énergie s'étale).
        float fade = 1.0 - age / ringLife;
        fade = fade * sqrt(fade) * ring.w / (1.0 + 0.3 * dist);
        float phase = x * k;
        float wave = cos(phase);
        ripple += wave * envelope * fade * resolved;
        // Crête étroite : pow(cos+, 4) ne garde que le haut de l'onde, environ
        // un quart de longueur d'onde : un cercle net de symboles.
        float peak = max(wave, 0.0);
        peak *= peak;
        foamRing += mix(0.35, peak * peak, resolved) * envelope * fade;
        slope += (dist > 1e-4 ? d / dist : vec2(0.0)) * (-sin(phase)) * envelope * fade * ringStrength * resolved;
    }

    // Sillage : point du chemin le plus proche de la case (continu, pas des
    // anneaux posés de loin en loin). En ce point : une bande d'écume au
    // milieu, qui s'élargit, et deux crêtes, les bras du V, qui s'écartent à
    // 0,36 fois la vitesse (angle de Kelvin, ~20°) ; dans un virage, le bras
    // extérieur tourne en arc autour du coude.
    if (all(greaterThan(center, wakeBox.xy)) && all(lessThan(center, wakeBox.zw))) {
        float side = 1e9, age = 0.0, speed = 0.0;
        bool ahead = false;
        for (int i = 0; i < 15; i++) {
            vec4 a = wake[i], b = wake[i + 1];
            if ((a.w <= 0.0 && b.w <= 0.0) || time - a.z > wakeLife) continue;
            vec2 ab = b.xy - a.xy;
            float len2 = dot(ab, ab);
            if (len2 < 1e-6 || len2 > 6.25) continue;   // trou dans le chemin (sorti de l'eau, monté en barque)
            float raw = dot(center - a.xy, ab) / len2;
            float t = clamp(raw, 0.0, 1.0);
            float d = length(center - (a.xy + ab * t));
            if (d < side) {
                side = d;
                age = time - mix(a.z, b.z, t);
                speed = mix(a.w, b.w, t);
                ahead = i == 0 && raw < 0.0;   // devant la poupe ou le nageur : rien
            }
        }
        if (!ahead && age >= 0.0 && age < wakeLife) {
            float fade = 1.0 - age / wakeLife;
            // Écume du milieu : s'efface lentement (la trace reste) ; crêtes : vite.
            float core = 0.8 * exp(-pow(side / (wakeWidth * (0.7 + 0.5 * age)), 2.0)) * fade * min(speed / 1.5, 1.0);
            fade *= fade;
            // Crête : au moins une demi-case de large (de loin, sinon pointillés).
            float arm = side - (wakeWidth + 0.36 * speed * age);
            float crestWidth = max(0.15 + 0.08 * age, 0.6 * cellLen);
            float crest = exp(-arm * arm / (crestWidth * crestWidth)) * fade * min(speed / 1.5, 1.0);
            foamRing = max(foamRing, max(core, crest));
        }
    }

    vec3 n = normalize(vec3(-slope.x, 1.0, -slope.y));
    // Vue 2D : eye2d.y = hauteur de l'œil au-dessus de l'eau.
    vec3 eye = eye2d.w > 0.5 ? vec3(eye2d.x, surfaceY + eye2d.y, eye2d.z) : viewPos;
    vec3 v = normalize(vec3(center.x, surfaceY, center.y) - eye);
    vec3 r = reflect(v, n);
    r.y = abs(r.y);

    // Fresnel : l'eau reflète plus quand on la regarde de biais.
    float cosTheta = clamp(dot(-v, n), 0.0, 1.0);
    float fresnel = 0.25 + 0.75 * pow(1.0 - cosTheta, 3.0);
    // Reflet de la scène : position du centre de la case à l'écran, puis
    // lecture de l'image miroir retournée verticalement, décalée par les
    // vagues. Là où rien n'est reflété (alpha 0), on voit le ciel.
    vec4 clip = viewProj * vec4(center.x, surfaceY, center.y, 1.0);
    vec2 screen = clip.xy / clip.w * 0.5 + 0.5;
    vec2 mirrorUV = vec2(screen.x, reflectionFlip > 0.5 ? 1.0 - screen.y : screen.y) + slope * vec2(0.04, -0.04);
    vec4 scene = texture(reflectionTex, clamp(mirrorUV, 0.001, 0.999));
    vec3 reflected = mix(sky(r), scene.rgb * reflectionStrength, scene.a);
    vec3 col = vec3(0.004, 0.008, 0.02) + reflected * fresnel;

    // Vue 2D : la lune reflétée en un disque net, à peine ondulé par les
    // vagues (son bord tremble), avec ses mers sombres et un halo. Elle est
    // là où le regard, renvoyé par l'eau, part vers la lune. Les reflets des
    // objets passent devant.
    if (eye2d.w > 0.5) {
        vec3 m = normalize(moonDir);
        vec2 moonPoint = eye2d.xz + (eye2d.y / max(m.y, 0.05)) * m.xz;
        vec2 d = (center - moonPoint) + slope * 0.8;
        float rr = length(d) / MOON_RADIUS;
        vec2 q = d / MOON_RADIUS;
        float brightness = clamp(moonLight / 0.3, 0.0, 1.5);
        // Mers (taches sombres) : bruit lu sur le disque ; bord un peu plus
        // sombre (assombrissement centre-bord).
        float maria = smoothstep(0.52, 0.68, 0.6 * valueNoise(q * 2.3 + 4.0) + 0.4 * valueNoise(q * 5.1 + 9.0));
        float limb = sqrt(max(1.0 - rr * rr, 0.0));
        // Luminosité moyenne : les symboles varient entre mers et plaines
        // (trop clair, tout le disque prendrait le même symbole).
        vec3 moonCol = vec3(0.86, 0.9, 1.0) * (1.0 - 0.6 * maria) * (0.65 + 0.35 * limb) * 0.55 * brightness;
        float disc = (1.0 - smoothstep(0.93, 1.0, rr)) * (1.0 - scene.a);
        float halo = exp(-max(rr - 1.0, 0.0) * 1.3) * (1.0 - disc) * (1.0 - scene.a);
        col = mix(col, moonCol, disc) + vec3(0.45, 0.5, 0.65) * 0.14 * halo * brightness;
    }

    // Feux et lanternes : chacun laisse sur l'eau une traînée de reflets
    // chauds (reflet spéculaire de la lumière, cassé par les vagues), et
    // éclaire un peu la surface autour de lui.
    vec3 p3 = vec3(center.x, surfaceY, center.y);
    for (int i = 0; i < 8; i++) {
        if (i >= lightCount) break;
        vec3 toLight = lightPos[i].xyz - p3;
        float d = length(toLight);
        float reach = lightPos[i].w * 2.5;
        if (d >= reach) continue;
        float spec = pow(max(dot(r, toLight / d), 0.0), 40.0);
        float fall = clamp(1.0 - d / reach, 0.0, 1.0);
        col += lightColor[i].rgb * (spec * 0.9 + 0.03) * fall * fall;
    }

    // Berge : reflet vert de l'herbe, et écume qui va et vient.
    col += vec3(0.006, 0.02, 0.012) * shore;
    float foam = smoothstep(0.7, 1.0, shore) * (0.5 + 0.5 * sin(time * 1.3 - water * 150.0));
    col += vec3(0.05, 0.06, 0.07) * foam;
    // Anneaux : les creux assombrissent un peu l'eau (contraste).
    col *= 1.0 - 0.5 * clamp(-ripple * ringBrightness, 0.0, 1.0);

    // Luminosité -> symbole (rampe), avec un léger tramage par case.
    // Courbe douce 1 - exp(-x) : les fortes luminosités (lune) se répartissent
    // sur plusieurs symboles au lieu de tous tomber sur le dernier.
    float lum = dot(col, vec3(0.299, 0.587, 0.114));
    float tone = 1.0 - exp(-lum * exposure);
    // Crête d'anneau : agit directement sur le ton (donc sur le symbole),
    // quelle que soit la luminosité de l'eau autour.
    // Pluie : de temps en temps, une case reçoit une goutte (bref « ◦ »).
    float dropSeed = hash12(cellId * 1.37 + 11.0 + salt) * 13.0;
    float dropPhase = fract(time * 1.7 + dropSeed);
    float drop = step(hash12(cellId + salt + floor(time * 1.7 + dropSeed)), rainSplash * 0.08) *
                 (1.0 - smoothstep(0.0, 0.25, dropPhase));
    foamRing = max(foamRing, drop * 0.3);

    float foamAmount = clamp(foamRing * ringBrightness, 0.0, 1.0);
    tone = mix(tone, max(tone, 0.5 + 0.45 * foamAmount), step(0.08, foamAmount));
    tone = clamp(tone + (hash12(cellId + salt) - 0.5) * 0.10, 0.0, 0.999);
    float glyph = ramp[int(tone * rampCount)];
    // Crête d'anneau : symbole qui lui est réservé, pour ne pas la confondre
    // avec les reflets de la lune (crête faible, puis forte).
    if (foamAmount > 0.12 && ringGlyphs[0] >= 0.0) {
        glyph = foamAmount > 0.45 ? ringGlyphs[1] : ringGlyphs[0];
    }

    // Couleur du symbole : teinte du reflet, intensité selon le ton ; les
    // crêtes d'anneau tirent vers un blanc bleuté (écume).
    vec3 hue = col / max(max(col.r, max(col.g, col.b)), 1e-4);
    hue = mix(hue, vec3(0.80, 0.90, 1.0), min(1.5 * foamAmount, 1.0));
    vec3 glyphColor = hue * (0.22 + 0.78 * tone * sqrt(tone));

    // Très loin (niveau maximal atteint), une case peut faire moins de 3
    // pixels : on remplace le symbole par une couverture moyenne, sinon il
    // scintille.
    float cellPx = scale / max(max(cellsPerPixel0.x, cellsPerPixel0.y), 1e-6);
    float far = smoothstep(3.5, 1.5, cellPx);

    float alpha = 0.0;
    if (glyph >= 0.0) {
        vec2 inner = 0.5 + (local - 0.5) * cellInAtlas;
        vec2 atlasCell = vec2(mod(glyph, atlasColumns), floor(glyph / atlasColumns));
        vec2 uv = (atlasCell + inner) / atlasColumns;
        float lod = clamp(log2(max(texelsPerPixel, 1e-6)), 0.0, 4.0);
        float dist = textureLod(atlas, uv, lod).r;
        float threshold = EDGE - clamp((texelsPerPixel - 1.0) * 0.5 * sdfPerTexel, 0.0, 0.3);
        if (softEdges > 0.5) {
            float halfPixel = max(0.5 * texelsPerPixel * sdfPerTexel, 1e-4);
            alpha = smoothstep(threshold - halfPixel, threshold + halfPixel, dist);
        } else {
            alpha = dist < threshold ? 0.0 : 1.0;
        }
    }
    alpha = mix(alpha, 0.15 + 0.5 * tone, far);
    if (softEdges < 0.5) alpha = step(0.5, alpha);

    // Eau opaque : un fond sombre entre les symboles cache ce qui est sous
    // la surface (jambes du personnage dans l'eau peu profonde).
    vec3 background = vec3(0.012, 0.018, 0.04) + col * 0.15;
    // Eau peu profonde : le fond sableux transparaît entre les symboles
    // (éclairé par la lune et les feux), de plus en plus sombre vers le
    // large ; au-delà de la bande où l'on marche, l'eau profonde est noire.
    float fromShore = max(water - 0.5, 0.0) * maskMeters;          // m depuis le rivage
    float shallow = 1.0 - smoothstep(0.0, max(wadeDistance, 0.01), fromShore);
    vec3 seabed = vec3(0.55, 0.50, 0.38) * (sceneLighting(p3, vec3(0.0, 1.0, 0.0), 0.0) + 0.04);
    background = mix(background, seabed, shallow * 0.85);
    // Bord de la zone praticable : une ligne plus claire (là où le fond
    // plonge), pour qu'on voie jusqu'où l'on peut marcher.
    float dropOff = smoothstep(0.6, 0.0, abs(fromShore - wadeDistance)) * step(0.5, wadeDistance);
    background += vec3(0.03, 0.045, 0.06) * dropOff;
    finalColor = vec4(applyFog(mix(background, glyphColor, alpha), p3), 1.0);
}
