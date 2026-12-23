#version 330

// Modèle animé : la déformation par les os est faite ici, sur le GPU
// (« skinning ») : chaque sommet suit jusqu'à 4 os, pondérés. raylib ne
// déforme plus les sommets sur le processeur pour les maillages dessinés avec
// ce shader (il voit les attributs vertexBoneIndices / vertexBoneWeights).
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexBoneIndices;   // numéros des os (octets 0..255, lus en flottants)
in vec4 vertexBoneWeights;   // poids de chaque os

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
// Pose courante : pour chaque os, de la pose de repos à la pose animée
// (Model.boneMatrices de raylib). 64 os au plus (les modèles en ont <= 51).
uniform mat4 boneMatrices[64];
// 1 : maillage déformé par les os ; 0 : objet tenu (épée, chope), sans os.
uniform float skinned;

out vec2 fragTexCoord;
out vec3 fragRest;            // place sur le corps au repos (unités du modèle)
out vec3 fragNormal;
out vec3 fragPosition;

void main() {
    vec4 position = vec4(vertexPosition, 1.0);
    vec3 normal = vertexNormal;
    if (skinned > 0.5) {
        // Même somme que le skinning de raylib sur le processeur (poids non
        // renormalisés).
        mat4 skin = boneMatrices[int(vertexBoneIndices.x)] * vertexBoneWeights.x +
                    boneMatrices[int(vertexBoneIndices.y)] * vertexBoneWeights.y +
                    boneMatrices[int(vertexBoneIndices.z)] * vertexBoneWeights.z +
                    boneMatrices[int(vertexBoneIndices.w)] * vertexBoneWeights.w;
        position = skin * position;
        normal = mat3(skin) * normal;   // os sans déformation : rotation x échelle uniforme
    }
    fragTexCoord = vertexTexCoord;
    fragRest = vertexPosition;
    fragNormal = normalize(vec3(matNormal * vec4(normal, 0.0)));
    fragPosition = vec3(matModel * position);
    gl_Position = mvp * position;
}
