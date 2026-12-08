#include "core/paths.h"

#include <raylib.h>

#include <cstdlib>
#include <filesystem>

namespace core {

std::string dataPath(const std::string& relative) {
    // GetApplicationDirectory() se termine déjà par un séparateur.
    return std::string(GetApplicationDirectory()) + relative;
}

bool packagedBuild() {
    static const bool packaged = FileExists(dataPath("evernight.dist").c_str());
    return packaged;
}

std::string editableDataPath(const std::string& relative) {
#ifdef GLYPHS_SOURCE_DIR
    if (!packagedBuild()) {
        const std::string source = std::string(GLYPHS_SOURCE_DIR) + "/" + relative;
        if (FileExists(source.c_str()) || DirectoryExists(source.c_str())) return source;
    }
#endif
    return dataPath(relative);
}

namespace {

std::string userDirectory() {
    if (packagedBuild()) {
#ifdef _WIN32
        // %APPDATA% (C:\Users\<nom>\AppData\Roaming) : variable du système,
        // lue telle quelle (pas de chemin construit à la main).
        size_t size = 0;
        char* appData = nullptr;
        if (_dupenv_s(&appData, &size, "APPDATA") == 0 && appData != nullptr) {
            const std::string dir = std::string(appData) + "/Evernight/";
            std::free(appData);
            return dir;
        }
#endif
        return dataPath("saves/");
    }
#ifdef GLYPHS_SOURCE_DIR
    return std::string(GLYPHS_SOURCE_DIR) + "/saves/";
#else
    return dataPath("saves/");
#endif
}

}  // namespace

std::string savePath(const std::string& relative) {
    static const std::string dir = [] {
        const std::string d = userDirectory();
        std::error_code ignored;
        std::filesystem::create_directories(std::filesystem::path(d), ignored);   // chemin dans la page de code du système, comme %APPDATA%
        return d;
    }();
    return dir + relative;
}

}  // namespace core
