#include "render/shader_loader.h"

#include <rlgl.h>

#include <sstream>

namespace render {

namespace {

// Lit un fichier source et remplace les lignes #include "x" (un niveau).
std::string readWithIncludes(const std::string& path) {
    char* text = LoadFileText(path.c_str());
    if (text == nullptr) return {};
    const std::string source(text);
    UnloadFileText(text);

    const std::string folder = GetDirectoryPath(path.c_str());
    std::istringstream in(source);
    std::string out;
    std::string line;
    while (std::getline(in, line)) {
        const size_t pos = line.find("#include");
        if (pos != std::string::npos && line.find_first_not_of(" \t") == pos) {
            const size_t a = line.find('"', pos);
            const size_t b = line.find('"', a + 1);
            if (a != std::string::npos && b != std::string::npos) {
                const std::string name = line.substr(a + 1, b - a - 1);
                char* included = LoadFileText((folder + "/" + name).c_str());
                if (included == nullptr) {
                    TraceLog(LOG_ERROR, "SHADER: include [%s] not found (in %s)", name.c_str(), path.c_str());
                    return {};
                }
                out += included;
                out += '\n';
                UnloadFileText(included);
                continue;
            }
        }
        out += line;
        out += '\n';
    }
    return out;
}

}  // namespace

Shader loadShaderWithIncludes(const std::string& vertexPath, const std::string& fragmentPath) {
    const std::string vs = readWithIncludes(vertexPath);
    const std::string fs = readWithIncludes(fragmentPath);
    if (vs.empty() || fs.empty()) return Shader{};
    Shader shader = LoadShaderFromMemory(vs.c_str(), fs.c_str());
    // En cas d'erreur de compilation, raylib renvoie son shader par défaut.
    if (!IsShaderValid(shader) || shader.id == rlGetShaderIdDefault()) {
        TraceLog(LOG_ERROR, "SHADER: failed to build [%s, %s]", vertexPath.c_str(), fragmentPath.c_str());
        return Shader{};
    }
    return shader;
}

}  // namespace render
