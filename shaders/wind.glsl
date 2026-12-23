// Vent (inclus par #include "wind.glsl", après noise.glsl) : rafales et balancement des arbres,
// les mêmes pour les feuilles (glyph.vs) et leurs masses (tree_fill.vs).
uniform vec2 windDir;          // direction du vent (x, z), unitaire
uniform float windStrength;    // déplacement du haut d'un brin, en fraction de sa taille
uniform vec2 windOffset;       // défilement des rafales (m), cumulé image par image
uniform float treeSway;        // balancement de tout l'arbre (0 = autres glyphes)

// Rafales : un bruit de grande taille (~5 m) qui défile dans le sens du
// vent. Tout ce qui est dans une même zone plie ensemble. Le défilement est
// cumulé sur le processeur : quand la météo change la vitesse du vent, les
// rafales accélèrent sans sauter.
float gustAt(vec2 xz) {
    float gust = valueNoise((xz - windOffset) * 0.2);
    return gust * gust * (3.0 - 2.0 * gust);
}

// Déplacement (x, z) d'un point de l'arbre, `above` m au-dessus du sol :
// d'autant plus grand qu'il est haut, le pied du tronc reste fixe.
vec2 treeSwayAt(float gust, float above) {
    return windDir * (0.3 + 1.2 * gust) * windStrength * treeSway * above * above;
}
