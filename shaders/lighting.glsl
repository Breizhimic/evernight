// Éclairage et brouillard partagés par tous les shaders (inclus par
// #include "lighting.glsl", après noise.glsl : voir render/shader_loader).
//
// Nuit : une lune faible et bleutée, une lumière ambiante très sombre, et
// jusqu'à 8 lumières ponctuelles chaudes (feux, lanternes) qui font les
// îlots de lumière. Le brouillard fond le lointain dans le noir.

uniform vec3 moonDir;          // vers la lune (unitaire)
uniform vec3 moonColor;        // couleur x intensité
uniform vec3 ambientColor;     // lumière ambiante (couleur x intensité)
uniform vec4 lightPos[8];      // xyz = position (m), w = rayon (m)
uniform vec4 lightColor[8];    // rgb = couleur x intensité
uniform int lightCount;
uniform vec3 fogColor;
uniform float fogDensity;      // par mètre
uniform float fogHeight;       // m au-dessus de la mer : plus haut, le brouillard s'éclaircit
uniform vec3 viewPos;          // position de la caméra
uniform vec2 fogDrift;         // m : déplacement cumulé des nappes de brouillard (vent)

// Carte de lumière (render/light_map) : fenêtres et lanternes du monde,
// peintes vues de dessus autour de la caméra. rect : x0, z0, côtés (m) ;
// côté 0 = pas de carte. Valeurs divisées par 4 dans la texture.
uniform sampler2D lightMap;
uniform vec4 lightMapRect;

// Ondes de la cloche à main et des chefs (anneaux qui s'élargissent), cercles
// de feu au sol.
uniform vec4 glowRings[8];         // x, z du centre, rayon (m), force
uniform vec4 glowRingColors[8];    // rgb, épaisseur de l'anneau (m ; 0 = cercle plein)
uniform int glowRingCount;

vec3 mapLights(vec3 p) {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 8; i++) {
        if (i >= glowRingCount) break;
        float off = length(p.xz - glowRings[i].xy) - glowRings[i].z;
        off = glowRingColors[i].w > 0.0 ? off / glowRingColors[i].w : max(off, 0.0) / 0.2;
        sum += glowRingColors[i].rgb * glowRings[i].w * exp(-off * off);
    }
    if (lightMapRect.z <= 0.0) return sum;
    vec2 uv = (p.xz - lightMapRect.xy) / lightMapRect.zw;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return sum;
    return sum + textureLod(lightMap, vec2(uv.x, 1.0 - uv.y), 0.0).rgb * 4.0;
}

// Couleur éclairée trop forte (près d'une lanterne ou d'un feu) : au lieu
// d'écrêter chaque canal à 1 (tout devient blanc-jaune), on comprime en
// douceur la valeur la plus forte au-delà de 0,8 et on garde la teinte (le
// bois reste brun, le fer gris).
vec3 softClip(vec3 c) {
    float peak = max(c.r, max(c.g, c.b));
    if (peak <= 0.8) return c;
    float squeezed = 0.8 + 0.2 * (1.0 - exp(-(peak - 0.8) / 0.2));
    return c * (squeezed / peak);
}

// Atténuation d'une lumière ponctuelle : 1 / (1 + (d/r)² x 8), ramenée à 0
// au bord du rayon pour que la lumière s'arrête net.
float pointAttenuation(float d, float radius) {
    float x = d / radius;
    float edge = clamp(1.0 - x * x, 0.0, 1.0);
    return edge * edge / (1.0 + 8.0 * x * x);
}

// Lumière des feux et lanternes reçue en p. `n` = normale ; wrap > 0 laisse
// passer un peu de lumière sur les faces tournées à l'opposé (herbe fine).
// shade : part de la lumière n° shadeLight cachée par une ombre portée (-1 = aucune).
vec3 pointLights(vec3 p, vec3 n, float wrap, float shade, int shadeLight) {
    vec3 sum = mapLights(p);
    for (int i = 0; i < 8; i++) {
        if (i >= lightCount) break;
        vec3 toLight = lightPos[i].xyz - p;
        float d = length(toLight);
        if (d >= lightPos[i].w) continue;
        float facing = (dot(n, toLight / max(d, 1e-4)) + wrap) / (1.0 + wrap);
        vec3 c = lightColor[i].rgb * max(facing, 0.0) * pointAttenuation(d, lightPos[i].w);
        if (i == shadeLight) c *= 1.0 - shade;
        sum += c;
    }
    return sum;
}

// Éclairage complet (ambiante + lune + lumières ponctuelles), avec ombres
// portées (vue 2D) : shadow.x retire une part de la lune, shadow.y une part de
// la lumière ponctuelle n° shadowLight (-1 = aucune).
vec3 sceneLightingShadowed(vec3 p, vec3 n, float wrap, vec2 shadow, int shadowLight) {
    float moon = max((dot(n, moonDir) + wrap) / (1.0 + wrap), 0.0);
    return ambientColor + moonColor * moon * (1.0 - shadow.x) + pointLights(p, n, wrap, shadow.y, shadowLight);
}

vec3 sceneLighting(vec3 p, vec3 n, float wrap) {
    return sceneLightingShadowed(p, n, wrap, vec2(0.0), -1);
}

// Part du brouillard en p (0 = net, 1 = couleur du brouillard) : croît avec
// la distance, plus épais dans les terres basses et sur l'eau, et en nappes
// (bruit de ~8 m) qui dérivent avec le vent.
float fogAmount(vec3 p) {
    float d = length(p - viewPos);
    float heightFactor = exp(-max(p.y, 0.0) / max(fogHeight, 0.01));
    vec2 q = (p.xz - fogDrift) * 0.12;
    float patches = 0.65 * valueNoise(q) + 0.35 * valueNoise(q * 2.3 + 7.0);
    return 1.0 - exp(-fogDensity * d * (0.4 + 0.6 * heightFactor) * (0.45 + 1.1 * patches));
}

vec3 applyFog(vec3 color, vec3 p) {
    return mix(color, fogColor, fogAmount(p));
}
