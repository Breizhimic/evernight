#pragma once

#include <raylib.h>

#include <string>

namespace render {

// Charge un shader comme LoadShader, en remplaçant d'abord chaque ligne
// `#include "fichier.glsl"` par le contenu du fichier (cherché dans le même
// dossier que le shader). Sert à partager le code d'éclairage et de
// brouillard (shaders/lighting.glsl) entre tous les shaders.
// Renvoie un Shader d'id 0 en cas d'échec.
Shader loadShaderWithIncludes(const std::string& vertexPath, const std::string& fragmentPath);

}  // namespace render
