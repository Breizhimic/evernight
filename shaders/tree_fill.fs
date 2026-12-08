#version 330

in vec4 fragColor;
in vec3 fragWorld;
noperspective in vec3 fragNdc;

uniform vec4 colDiffuse;

#include "lighting.glsl"
#include "see_through.glsl"

out vec4 finalColor;

void main() {
    if (seeThroughCut(fragNdc, 0.0)) discard;   // la silhouette disparaît tout à fait
    vec4 c = fragColor * colDiffuse;
    if (fragColor.a < 0.99) {
        // Feuillus : couleur de la masse (ses tons y sont déjà) sous la même
        // lumière que les glyphes du feuillage (normale vers le haut, sans
        // ombre portée), puis le brouillard.
        vec3 lit = softClip(c.rgb * sceneLighting(fragWorld, vec3(0.0, 1.0, 0.0), 0.6));
        finalColor = vec4(applyFog(lit, fragWorld), 1.0);
        return;
    }
    finalColor = vec4(c.rgb, 1.0);
}
