#version 330

// Particules de glyphes animées entièrement par la carte graphique : la
// position de chaque particule se calcule à partir du temps, rien n'est
// renvoyé au GPU à chaque image. Mêmes attributs que glyph.vs, détournés :
//   instPosSize.xyz = position de départ dans [0, 1)³, w = taille (m)
//   instRotation.x  = vitesse relative, y = décalage de phase (0..1),
//                     z = 1 pour une braise (feu)
// Le fragment shader est celui des glyphes (glyph.fs).
layout(location = 0) in vec2 corner;
layout(location = 1) in vec4 instPosSize;
layout(location = 2) in vec4 instRotation;
layout(location = 3) in vec4 instColor;
layout(location = 4) in float instGlyph;

uniform mat4 mvp;
uniform float atlasColumns;
uniform float time;
uniform int mode;              // 0 = pluie, 1 = feu (flammes et braises), 2 = éclaboussures au sol
uniform vec3 camRight;         // caméra : vecteurs droite et avant (face à la caméra)
uniform vec3 camForward;

// Pluie : volume qui suit le joueur, gouttes fixes dans le monde.
uniform vec3 areaMin;
uniform vec3 areaSize;
uniform vec2 rainWind;         // inclinaison : déplacement horizontal par mètre de chute
uniform float rainTravel;      // m parcourus par une goutte « moyenne » depuis le début (cumulé)
uniform vec2 rainDrift;        // m de dérive horizontale cumulée (vent)
uniform float rainDensity;     // part des gouttes affichées (météo)
uniform float rainSizeScale;   // taille des gouttes (bruine : plus petites)
uniform float rainStretch;     // allongement des gouttes (vue 2D : traits)
uniform float rainNearFade;    // 1 = gouttes rétrécies près de la caméra (rendu 3D)

// Feu : position du foyer, échelle (1 = brasier), éclat.
uniform vec3 emitter;
uniform float emitterScale;
uniform float emitterIntensity;

#include "lighting.glsl"
#include "terrain.glsl"

out vec2 fragUV;
out vec4 fragColor;
out float fragFog;
noperspective out vec3 fragNdc;

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

void main() {
    vec3 center;
    vec3 up = vec3(0.0, 1.0, 0.0);
    float size = instPosSize.w;
    float height = 1.0;   // allongement vertical du carré
    vec3 color;

    if (mode == 0) {
        // Chute : la goutte descend de `fallen` mètres et dérive avec le vent.
        // Le modulo replie le volume sur lui-même : une goutte sortie par le
        // bas réapparaît en haut, et les gouttes restent fixes dans le monde
        // quand le volume suit le joueur.
        // Chute et dérive cumulées sur le processeur : la météo peut changer
        // la vitesse de la pluie et le vent sans que les gouttes sautent.
        float fallen = rainTravel * instRotation.x + instRotation.y * areaSize.y;
        vec3 local = instPosSize.xyz * areaSize;
        local.y = mod(local.y - fallen, areaSize.y);
        vec2 xz = local.xz + rainDrift * instRotation.x;
        center.xz = areaMin.xz + mod(xz - areaMin.xz, areaSize.xz);
        center.y = areaMin.y + local.y;
        // Le trait | suit la direction de chute.
        up = normalize(vec3(-rainWind.x, 1.0, -rainWind.y));
        // Pas de gouttes géantes juste devant la caméra ; seule une partie
        // des gouttes tombe selon la météo (bruine, pluie, orage).
        size *= mix(1.0, smoothstep(1.0, 3.0, distance(center, viewPos)), rainNearFade) * rainSizeScale;
        size *= step(instRotation.w, rainDensity);
        height = rainStretch;
        // Les gouttes ne brillent qu'à la lumière (feux, lune).
        vec3 received = sceneLighting(center, -camForward, 1.0);
        color = instColor.rgb * (received * 1.2 + 0.12);
    } else if (mode == 2) {
        // Éclaboussure : un symbole apparaît un instant au sol, grandit et
        // s'efface, puis renaît ailleurs (position tirée au hasard à chaque
        // cycle, dans le volume de pluie autour du joueur).
        float cycle = time * 1.8 * instRotation.x + instRotation.y;
        float life = fract(cycle);
        float n = floor(cycle);
        vec2 r = vec2(hash12(instPosSize.xz + n * 1.618), hash12(instPosSize.zx * 1.37 + n * 2.414));
        center = vec3(areaMin.x + r.x * areaSize.x, 0.06, areaMin.z + r.y * areaSize.z);
        center.y += terrainHeight(center.xz);   // posée sur le relief
        up = vec3(0.0, 0.0, -1.0);   // couché au sol, le haut vers le nord
        float t = life / 0.2;        // visible pendant le premier cinquième du cycle
        size *= (0.5 + 0.9 * clamp(t, 0.0, 1.0)) * step(t, 1.0) * step(instRotation.w, rainDensity);
        vec3 received = sceneLighting(center, vec3(0.0, 1.0, 0.0), 0.5);
        color = instColor.rgb * (received * 1.2 + 0.15) * (1.0 - 0.7 * clamp(t, 0.0, 1.0));
    } else {
        // Feu : chaque particule monte du foyer, de plus en plus étroite et
        // froide (blanc-jaune -> orange -> rouge), puis renaît en bas.
        float life = fract(time * instRotation.x + instRotation.y);
        bool ember = instRotation.z > 0.5;
        vec2 spread = (instPosSize.xz - 0.5) * 2.0;
        float width = emitterScale * 0.28 * (ember ? 1.0 + 1.5 * life : 1.0 - 0.75 * life);
        float sway = sin(time * 3.1 + instRotation.y * 6.2832) * 0.1 * life * emitterScale;
        center = emitter + vec3(spread.x * width + sway, life * instPosSize.y * emitterScale, spread.y * width);
        size = instPosSize.w * emitterScale * (ember ? 1.0 : 1.0 - 0.5 * life);
        size *= 1.0 - smoothstep(0.85, 1.0, life);   // s'éteint en haut
        vec3 hot = vec3(1.0, 0.92, 0.55);
        vec3 warm = vec3(1.0, 0.5, 0.1);
        vec3 cool = vec3(0.65, 0.1, 0.02);
        color = life < 0.35 ? mix(hot, warm, life / 0.35) : mix(warm, cool, (life - 0.35) / 0.65);
        color *= (1.0 - 0.7 * life * life) * emitterIntensity;
        if (ember) color = vec3(1.0, 0.45, 0.12) * (1.0 - life) * emitterIntensity;
    }

    // Carré face à la caméra (axe horizontal = droite de la caméra).
    vec3 world = center + camRight * corner.x * size + up * corner.y * size * height;
    gl_Position = mvp * vec4(world, 1.0);
    fragNdc = gl_Position.xyz / gl_Position.w;   // (glyph.fs : voir à travers, inutilisé ici)
    fragFog = fogAmount(center) * (mode == 1 ? 0.4 : 1.0);   // le feu perce le brouillard

    float index = floor(instGlyph + 0.5);
    vec2 cell = vec2(mod(index, atlasColumns), floor(index / atlasColumns));
    vec2 inCell = vec2(corner.x + 0.5, 0.5 - corner.y);
    fragUV = (cell + inCell) / atlasColumns;
    fragColor = vec4(min(color, vec3(1.0)), 1.0);
}
