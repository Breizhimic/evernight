// Point d'entrée : lit la ligne de commande, ouvre le journal, puis lance
// l'application.

#include "core/app.h"
#include "core/paths.h"

#include <raylib.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
// Portables à deux GPU (Intel intégré + NVIDIA/AMD dédié) : un .exe qui
// exporte ces deux variables demande au pilote d'utiliser la carte dédiée.
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace {

// Journal : chaque message de raylib et du jeu va dans la console (s'il y en
// a une) et dans evernight.log (dossier des parties), réécrit à chaque
// lancement. Le dossier jouable n'a pas de console : le journal est là.
std::FILE* gLog = nullptr;

void writeLog(int level, const char* text, va_list args) {
    // Bruit de raylib : une ligne par tampon de zone de sol envoyé ou libéré
    // (des dizaines de milliers par partie).
    if (level == LOG_INFO && std::strncmp(text, "VAO: [ID", 8) == 0) return;
    const char* tag = level == LOG_ERROR ? "ERROR: " : level == LOG_WARNING ? "WARNING: " : level == LOG_DEBUG ? "DEBUG: " : "INFO: ";
    va_list copy;
    va_copy(copy, args);
    std::fputs(tag, stdout);
    std::vfprintf(stdout, text, args);
    std::fputc('\n', stdout);
    if (gLog != nullptr) {
        std::fputs(tag, gLog);
        std::vfprintf(gLog, text, copy);
        std::fputc('\n', gLog);
        // Écrit sur le disque tout de suite seulement pour les alertes et les
        // erreurs (sinon tampon : pas d'à-coup) ; le reste part à la fermeture.
        if (level >= LOG_WARNING) std::fflush(gLog);
    }
    va_end(copy);
}

}  // namespace

int main(int argc, char** argv) {
    core::AppConfig config;
    switch (core::parseArgs(argc, argv, config)) {
        case core::ParseResult::ExitOk:    return 0;
        case core::ParseResult::ExitError: return 2;
        case core::ParseResult::Run:       break;
    }

#ifdef _WIN32
    if (fopen_s(&gLog, core::savePath("evernight.log").c_str(), "w") != 0) gLog = nullptr;
#else
    gLog = std::fopen(core::savePath("evernight.log").c_str(), "w");
#endif
    SetTraceLogCallback(writeLog);

    core::App app(config);
    const int code = app.run();
    if (gLog != nullptr) std::fclose(gLog);
    return code;
}