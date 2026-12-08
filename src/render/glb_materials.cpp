#include "render/glb_materials.h"

#include <raylib.h>

#include <cstdint>
#include <cstring>

namespace render {

namespace {

// Un .glb commence par un en-tête de 12 octets, puis un bloc JSON :
// longueur (4 octets), type « JSON » (4 octets), puis le texte.
std::string jsonChunk(const unsigned char* data, int size) {
    if (size < 20 || std::memcmp(data, "glTF", 4) != 0) return {};
    std::uint32_t length = 0;
    std::memcpy(&length, data + 12, 4);
    if (std::memcmp(data + 16, "JSON", 4) != 0 || 20 + length > static_cast<std::uint32_t>(size)) return {};
    return std::string(reinterpret_cast<const char*>(data + 20), length);
}

// Lit une chaîne JSON qui commence à json[i] (sur le guillemet ouvrant).
std::string readString(const std::string& json, size_t& i) {
    std::string out;
    for (++i; i < json.size() && json[i] != '"'; ++i) {
        if (json[i] == '\\' && i + 1 < json.size()) ++i;   // caractère échappé
        out += json[i];
    }
    return out;
}

// Position du tableau d'une clé de premier niveau de l'objet racine (sur
// son « [ »), ou npos. (Une clé de même nom peut exister plus bas : par
// exemple "nodes" dans chaque scène.)
size_t topLevelArray(const std::string& json, const char* key) {
    int depth = 0;
    for (size_t i = 0; i < json.size(); ++i) {
        const char c = json[i];
        if (c == '"') {
            const std::string token = readString(json, i);
            if (depth == 1 && token == key) {
                const size_t open = json.find_first_of("[{", i);
                return open != std::string::npos && json[open] == '[' ? open : std::string::npos;
            }
        } else if (c == '{' || c == '[') {
            ++depth;
        } else if (c == '}' || c == ']') {
            --depth;
        }
    }
    return std::string::npos;
}

}  // namespace

std::vector<std::string> readGlbMeshNames(const std::string& path) {
    std::vector<std::string> names;
    int size = 0;
    unsigned char* data = LoadFileData(path.c_str(), &size);
    if (data == nullptr) return names;
    const std::string json = jsonChunk(data, size);
    UnloadFileData(data);

    // Tableau "nodes" : pour chaque nœud (objet de premier niveau du
    // tableau), son "name" et s'il porte une clé "mesh".
    size_t i = topLevelArray(json, "nodes");
    if (i == std::string::npos) return names;
    int depth = 0;   // 1 = dans un objet nœud
    std::string current;
    bool expectName = false, hasMesh = false;
    for (++i; i < json.size(); ++i) {
        const char c = json[i];
        if (c == '"') {
            const std::string token = readString(json, i);
            if (expectName) {
                current = token;
                expectName = false;
            } else if (depth == 1 && token == "name") {
                expectName = true;
            } else if (depth == 1 && token == "mesh") {
                hasMesh = true;
            }
        } else if (c == '{' || c == '[') {
            ++depth;
        } else if (c == '}' || c == ']') {
            if (depth == 0) break;   // fin du tableau "nodes"
            if (depth == 1 && c == '}') {
                if (hasMesh) names.push_back(current);
                current.clear();
                hasMesh = false;
            }
            --depth;
        }
    }
    return names;
}

std::vector<std::string> readGlbMaterialNames(const std::string& path) {
    std::vector<std::string> names;
    int size = 0;
    unsigned char* data = LoadFileData(path.c_str(), &size);
    if (data == nullptr) return names;
    const std::string json = jsonChunk(data, size);
    UnloadFileData(data);

    // Parcours minimal du tableau "materials" : on compte les accolades pour
    // savoir dans quel matériau on est, et on garde la clé "name" de premier
    // niveau de chacun.
    const size_t start = json.find("\"materials\"");
    if (start == std::string::npos) return names;
    size_t i = json.find('[', start);
    if (i == std::string::npos) return names;

    int depth = 0;   // 1 = dans un objet matériau
    std::string current;
    bool expectName = false;
    for (++i; i < json.size(); ++i) {
        const char c = json[i];
        if (c == '"') {
            const std::string token = readString(json, i);
            if (expectName) {
                current = token;
                expectName = false;
            } else if (depth == 1 && token == "name") {
                expectName = true;   // la prochaine chaîne est le nom
            }
        } else if (c == '{' || c == '[') {
            ++depth;
        } else if (c == '}' || c == ']') {
            if (depth == 0) break;   // fin du tableau "materials"
            if (depth == 1 && c == '}') {
                names.push_back(current);
                current.clear();
            }
            --depth;
        }
    }
    return names;
}

}  // namespace render
