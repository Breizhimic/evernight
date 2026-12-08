// Voir à travers ce qui cache le joueur (arbres) : dans un disque autour de
// lui à l'écran, ce qui est devant lui est en partie abandonné, selon une
// trame régulière (matrice de Bayer 4 x 4) : un voile, sans transparence ni
// tri. seeThrough : xyz = centre du joueur (coordonnées normalisées de
// l'écran), w = rayon (même unité, verticale) ; w = 0 : rien.
uniform vec4 seeThrough;
uniform float viewAspect;   // largeur / hauteur de l'image

float bayer4(vec2 pixel) {
    ivec2 p = ivec2(mod(pixel, 4.0));
    int m[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
    return (float(m[p.x + p.y * 4]) + 0.5) / 16.0;
}

// true : pixel à abandonner. keep = part gardée au centre du trou.
bool seeThroughCut(vec3 ndc, float keep) {
    if (seeThrough.w <= 0.0 || ndc.z >= seeThrough.z) return false;   // derrière le joueur
    float d = length((ndc.xy - seeThrough.xy) * vec2(viewAspect, 1.0)) / seeThrough.w;
    float opacity = mix(keep, 1.0, smoothstep(0.7, 1.0, d));
    return opacity < 1.0 && bayer4(gl_FragCoord.xy) >= opacity;
}
