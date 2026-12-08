#include "core/app.h"

#include "core/input.h"
#include "core/paths.h"
#include "render/gl_direct.h"
#include "render/ground_builder.h"
#include "render/shader_loader.h"
#include "world/island.h"
#include "world/noise.h"
#include "world/rivers.h"
#include "world/roads.h"

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <system_error>
#include <unordered_map>
#include <utility>

namespace core {

namespace {

constexpr float kFixedDt = 1.0f / 60.0f;   // pas de temps du mode capture

constexpr unsigned int kIslandSeed = 1;
constexpr float kBaseWind = 0.22f;   // force du vent dans l'herbe par temps « petit vent »
// Vue 2D : angle sous lequel on voit le personnage et la hauteur des choses
// (vue de trois quarts ; 90 = de dessus, 0 = de face).
constexpr float kSpritePitchDegrees = 40.0f;

// Symboles chargés dans l'atlas : ASCII imprimable + une sélection Unicode.
const char* const kAtlasSymbols =
    "!\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`"
    "abcdefghijklmnopqrstuvwxyz{|}~"
    "░▒▓█▀▄▌▐▖▗▘▝─│┌┐└┘├┤┬┴┼╱╲╳"
    "·•◦○●◆◇▲△▼▽■□▪▫◊"
    "˙¨´ʼˈˌ˘ˇ˚˜¸‚„‘’“”"
    "≈∼∽≋∴∵∷⋯∘∙√∫∂∇⌒ϟψλΩ♣♠♦♥";

// Portée pour monter dans une barque : m depuis le bord de la coque.
constexpr float kBoardReach = 2.5f;
// Portée pour monter sur un cheval (m depuis son centre, moins ~0,6).
constexpr float kMountReach = 2.0f;
// Apprivoiser : chaque appui sur Interagir ajoute kTameStep ; la jauge
// redescend de kTameDecay par seconde (~9 appuis en 2 à 3 s).
constexpr float kTameStep = 0.16f;
constexpr float kTameDecay = 0.25f;
constexpr float kAutosaveSeconds = 300.0f;   // sauvegarde automatique : toutes les 5 min de jeu
constexpr float kAttackStamina = 12.0f;      // endurance d'un coup d'arme (poing : moitié)
constexpr float kArmorScale = 30.0f;         // dégâts reçus x 30 / (30 + armure) : 20 d'armure -> 60 %
constexpr float kRespawnDelay = 4.5f;        // s entre la mort et le retour
constexpr float kPoisonTime = 4.0f;          // s de venin après une morsure d'araignée
constexpr float kPoisonDamage = 2.0f;        // vie perdue par seconde de venin
constexpr float kHerbsPerKm2 = 120.0f;       // touffes d'herbe de rive (densité de tirage, voir Pickups::placeHerbs)
constexpr float kPickupReach = 1.6f;         // m : on ramasse ce qui est à portée de main
constexpr float kTalkReach = 2.0f;           // m : on parle à un marchand ou à un habitant
constexpr float kSpeechTime = 5.0f;          // s : bulle de parole

void printUsage() {
    std::printf(
        "Usage : Evernight [options]\n"
        "  --screenshot <fichier.png>  rend %.0f s, enregistre l'image, quitte\n"
        "  --seconds <s>               temps de jeu rendu avant la capture\n"
        "  --radius <m>                rayon de l'ile (defaut : materials.ini)\n"
        "  --distance <m>              distance de la camera au depart\n"
        "  --target <x,z>              camera libre, point vise au depart (m)\n"
        "  --spawn <x,z>               point de depart du joueur (m)\n"
        "  --goto <lieu>               depart dans ce lieu de la carte (ex. Portster)\n"
        "  --reveal-all                toute la carte exploree (essais)\n"
        "  --map-zoom <m/px>           grande carte ouverte a ce zoom, centree sur le joueur\n"
        "  --map-darkness <0..1>       ambiance de la carte : 0 claire, 1 nuit\n"
        "  --menu <page>               menu ouvert au depart (main, settings, graphics, sound, controls, save, load)\n"
        "  --inventory                 inventaire ouvert au depart\n"
        "  --vitals <v,m,e>            vie, mana, endurance de depart (captures)\n"
        "  --swim-pose                 essai : animations de nage meme sur la terre\n"
        "  --boat                      depart assis dans la barque la plus proche\n"
        "  --horse                     depart sur le cheval le plus proche\n"
        "  --interact-at <s,s...>      essai : appuie sur Interagir a ces instants\n"
        "  --attack-at <s,s...>        essai : appuie sur Attaquer a ces instants\n"
        "  --new-game                  nouvelle partie, sans ecran titre\n"
        "  --title                     ecran titre au depart, meme en capture\n"
        "  --sound                     le son joue aussi en capture\n"
        "  --load <n>                  reprend la partie n (0 = automatique, 1 a 3), meme en capture\n"
        "  --save <n>                  capture : ecrit la partie n a la fin (essais)\n"
        "  --test-island               petite ile de test au lieu de la carte\n"
        "  --overview                  affiche la carte d'ensemble (touche M)\n"
        "  --3d                        ancien rendu 3D (comparaison)\n"
        "  --fov <deg>                 rendu 3D : angle de vue (18 ; 40 = perspective marquee)\n"
        "  --autopilot                 le personnage suit un trajet scripte\n"
        "  --autopilot-water           trajet dans l'eau (entree, longe la cote)\n"
        "  --weather <nom>             force un temps (calme, plat, vent, tempete,\n"
        "                              bruine, pluie, orage, brouillard)\n"
        "  --weather-speed <x>         cycle meteo x fois plus rapide (apercu)\n"
        "  --record <dossier>          enregistre 15 images/s pendant --seconds, quitte\n"
        "  --no-aa                     sans MSAA ni bords adoucis\n"
        "  --no-vsync                  images aussi vite que possible\n"
        "  --help                      affiche cette aide\n",
        static_cast<double>(AppConfig{}.screenshotSeconds));
}

// Nom de la carte graphique qui exécute le contexte OpenGL.
std::string queryGpuName() {
    if (const unsigned char* name = glGetString(render::gl::kRenderer)) {
        return reinterpret_cast<const char*>(name);
    }
    return "inconnu";
}

// Copie l'image en cours de dessin dans un fichier (PNG, BMP, TGA, JPG, QOI
// selon l'extension). À appeler entre BeginDrawing() et EndDrawing().
bool saveScreenshot(const std::string& path) {
    // raylib regroupe les dessins en lots ; on envoie le lot en attente au GPU
    // pour que le framebuffer contienne bien toute l'image avant lecture.
    rlDrawRenderBatchActive();

    const std::filesystem::path file(path);
    if (file.has_parent_path()) {
        std::error_code ignored;
        std::filesystem::create_directories(file.parent_path(), ignored);
    }

    Image image = LoadImageFromScreen();
    // Sans canal alpha : sinon les zones semi-transparentes (HUD, bords
    // adoucis) apparaîtraient transparentes dans le PNG.
    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
    const bool ok = ExportImage(image, path.c_str());
    UnloadImage(image);

    TraceLog(ok ? LOG_INFO : LOG_ERROR, "CAPTURE: %s [%s]",
             ok ? "image saved" : "failed to save", path.c_str());
    return ok;
}

}  // namespace

ParseResult parseArgs(int argc, char** argv, AppConfig& config) {
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        const bool hasValue = i + 1 < argc;
        if (std::strcmp(arg, "--help") == 0 || std::strcmp(arg, "-h") == 0) {
            printUsage();
            return ParseResult::ExitOk;
        }
        if (std::strcmp(arg, "--screenshot") == 0 && hasValue) {
            config.screenshotPath = argv[++i];
            continue;
        }
        if (std::strcmp(arg, "--radius") == 0 && hasValue) {
            const float r = std::strtof(argv[++i], nullptr);
            if (r < 8.0f || r > 2000.0f) {
                std::fprintf(stderr, "Erreur : --radius attend un rayon entre 8 et 2000 m.\n");
                return ParseResult::ExitError;
            }
            config.islandRadius = r;
            continue;
        }
        if (std::strcmp(arg, "--distance") == 0 && hasValue) {
            config.cameraDistance = std::strtof(argv[++i], nullptr);
            continue;
        }
        if (std::strcmp(arg, "--fov") == 0 && hasValue) {
            config.fov = std::clamp(std::strtof(argv[++i], nullptr), 5.0f, 90.0f);
            continue;
        }
        if (std::strcmp(arg, "--spawn") == 0 && hasValue) {
            char* end = nullptr;
            config.spawnX = std::strtof(argv[++i], &end);
            if (end == nullptr || *end != ',') {
                std::fprintf(stderr, "Erreur : --spawn attend x,z (ex. -1,-11).\n");
                return ParseResult::ExitError;
            }
            config.spawnZ = std::strtof(end + 1, nullptr);
            config.hasSpawn = true;
            continue;
        }
        if (std::strcmp(arg, "--goto") == 0 && hasValue) {
            config.gotoPlace = argv[++i];
            continue;
        }
        if (std::strcmp(arg, "--reveal-all") == 0) {
            config.revealAll = true;
            continue;
        }
        if (std::strcmp(arg, "--map-zoom") == 0 && hasValue) {
            config.mapZoom = std::clamp(std::strtof(argv[++i], nullptr), 0.2f, 60.0f);
            config.overview = true;
            continue;
        }
        if (std::strcmp(arg, "--vitals") == 0 && hasValue) {
            // v,m,e : vie, mana, endurance de départ
            char* p = argv[++i];
            for (int k = 0; k < 3 && *p != '\0'; ++k) {
                char* end = nullptr;
                config.vitals[k] = std::strtof(p, &end);
                if (end == p) break;
                p = *end == ',' ? end + 1 : end;
            }
            continue;
        }
        if (std::strcmp(arg, "--inventory") == 0) {
            config.openInventory = true;
            continue;
        }
        if (std::strcmp(arg, "--menu") == 0 && hasValue) {
            config.menuPage = argv[++i];
            continue;
        }
        if ((std::strcmp(arg, "--interact-at") == 0 || std::strcmp(arg, "--attack-at") == 0) && hasValue) {
            // Une ou plusieurs dates : 0.5,2
            std::vector<float>& dates = std::strcmp(arg, "--attack-at") == 0 ? config.attackAt : config.interactAt;
            for (char* p = argv[++i]; *p != '\0';) {
                char* end = nullptr;
                dates.push_back(std::strtof(p, &end));
                if (end == p) break;
                p = *end == ',' ? end + 1 : end;
            }
            continue;
        }
        if (std::strcmp(arg, "--horse") == 0) {
            config.startOnHorse = true;
            continue;
        }
        if (std::strcmp(arg, "--sound") == 0) {
            config.sound = true;
            continue;
        }
        if (std::strcmp(arg, "--title") == 0) {
            config.showTitle = true;
            continue;
        }
        if (std::strcmp(arg, "--new-game") == 0) {
            config.newGame = true;
            continue;
        }
        if ((std::strcmp(arg, "--load") == 0 || std::strcmp(arg, "--save") == 0) && hasValue) {
            const int slot = std::atoi(argv[++i]);
            if (slot < 0 || slot > SaveGame::kSlots) {
                std::fprintf(stderr, "Erreur : %s attend un emplacement de 0 (automatique) a %d.\n", arg, SaveGame::kSlots);
                return ParseResult::ExitError;
            }
            (std::strcmp(arg, "--load") == 0 ? config.loadSlot : config.saveSlot) = slot;
            continue;
        }
        if (std::strcmp(arg, "--boat") == 0) {
            config.startInBoat = true;
            continue;
        }
        if (std::strcmp(arg, "--swim-pose") == 0) {
            config.swimPose = true;
            continue;
        }
        if (std::strcmp(arg, "--map-darkness") == 0 && hasValue) {
            config.mapDarkness = std::clamp(std::strtof(argv[++i], nullptr), 0.0f, 1.0f);
            continue;
        }
        if (std::strcmp(arg, "--test-island") == 0) {
            config.testIsland = true;
            continue;
        }
        if (std::strcmp(arg, "--overview") == 0) {
            config.overview = true;
            continue;
        }
        if (std::strcmp(arg, "--3d") == 0) {
            config.view3d = true;
            continue;
        }
        if (std::strcmp(arg, "--target") == 0 && hasValue) {
            // Format "x,z", par exemple --target 0,45
            char* end = nullptr;
            config.cameraTargetX = std::strtof(argv[++i], &end);
            if (end == nullptr || *end != ',') {
                std::fprintf(stderr, "Erreur : --target attend x,z (ex. 0,45).\n");
                return ParseResult::ExitError;
            }
            config.cameraTargetZ = std::strtof(end + 1, nullptr);
            config.hasCameraTarget = true;
            continue;
        }
        if (std::strcmp(arg, "--seconds") == 0 && hasValue) {
            const float s = std::strtof(argv[++i], nullptr);
            if (s <= 0.0f || s > 600.0f) {
                std::fprintf(stderr, "Erreur : --seconds attend une duree entre 0 et 600.\n");
                return ParseResult::ExitError;
            }
            config.screenshotSeconds = s;
            continue;
        }
        if (std::strcmp(arg, "--record") == 0 && hasValue) {
            config.recordDir = argv[++i];
            continue;
        }
        if (std::strcmp(arg, "--autopilot-water") == 0) {
            config.autopilot = true;
            config.autopilotWater = true;
            continue;
        }
        if (std::strcmp(arg, "--weather") == 0 && hasValue) {
            world::WeatherKind kind{};
            if (!world::Weather::fromName(argv[++i], kind)) {
                std::fprintf(stderr, "Erreur : --weather attend calme, plat, vent, tempete, bruine, pluie, orage ou brouillard.\n");
                return ParseResult::ExitError;
            }
            config.weather = argv[i];
            continue;
        }
        if (std::strcmp(arg, "--weather-speed") == 0 && hasValue) {
            config.weatherSpeed = std::max(std::strtof(argv[++i], nullptr), 0.0f);
            continue;
        }
        if (std::strcmp(arg, "--async-chunks") == 0) {
            config.asyncChunks = true;   // test : en capture, ne pas attendre les zones
            continue;
        }
        if (std::strcmp(arg, "--autopilot") == 0) {
            config.autopilot = true;
            continue;
        }
        if (std::strcmp(arg, "--no-aa") == 0) {
            config.antialias = false;
            continue;
        }
        if (std::strcmp(arg, "--no-vsync") == 0) {
            config.vsync = false;
            continue;
        }
        std::fprintf(stderr, "Erreur : argument inconnu ou incomplet '%s'.\n", arg);
        printUsage();
        return ParseResult::ExitError;
    }
    return ParseResult::Run;
}

App::App(AppConfig config) : config_(std::move(config)) {}

int App::run() {
    const bool recordMode = !config_.recordDir.empty();
    const bool captureMode = !config_.screenshotPath.empty() || recordMode;
    captureMode_ = captureMode && !config_.asyncChunks;

    // Réglages du joueur (hors capture) ; --no-vsync et --no-aa passent devant.
    settingsFile_ = !captureMode;
    if (settingsFile_ && settings_.load(savePath("settings.ini"))) TraceLog(LOG_INFO, "SETTINGS: loaded");
    if (settingsFile_) {
        config_.width = settings_.windowWidth;
        config_.height = settings_.windowHeight;
        config_.vsync = config_.vsync && settings_.vsync;
        config_.antialias = config_.antialias && settings_.antialias;
    }
    msaaActive_ = config_.antialias;

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | (config_.vsync ? FLAG_VSYNC_HINT : 0U) |
                   (config_.antialias ? FLAG_MSAA_4X_HINT : 0U));
    glyphRenderer_.softEdges = config_.antialias;
    InitWindow(config_.width, config_.height, config_.title.c_str());
    if (!IsWindowReady()) {
        TraceLog(LOG_ERROR, "APP: window creation failed");
        return 1;
    }
    SetWindowMinSize(640, 360);
    // Icône de la fenêtre et de la barre des tâches (tools/app_icon.py).
    if (Image icon = LoadImage(dataPath("assets/icons/evernight.png").c_str()); icon.data != nullptr) {
        ImageFormat(&icon, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        SetWindowIcon(icon);
        UnloadImage(icon);
    }
    SetExitKey(KEY_NULL);   // Échap ouvre le menu ; on quitte par le menu
    appliedWindowSize_ = Vector2{static_cast<float>(config_.width), static_cast<float>(config_.height)};
    if (settings_.fullscreen) ToggleBorderlessWindowed();
    else if (settings_.maximized) MaximizeWindow();
    SetTargetFPS(settings_.fpsLimit);
    showMinimap_ = settings_.showMinimap;
    gpuName_ = queryGpuName();

    // Plans de coupe de la caméra : de 10 cm à 1 km. Un plan proche trop
    // petit gaspille la précision du tampon de profondeur.
    rlSetClipPlanes(0.1, 1000.0);

    if (!loadScene()) {
        unloadScene();
        CloseWindow();
        return 1;
    }
    // Lancement : écran titre (Continuer, Nouvelle partie, Charger...), sauf
    // départ imposé (--spawn, --goto, --horse, --boat, --new-game) ou capture ;
    // --title l'ouvre quand même. --load n reprend une partie (captures comprises).
    savesEnabled_ = !captureMode && island_->hasMap();
    const bool forced = config_.newGame || config_.hasSpawn || !config_.gotoPlace.empty() || config_.startOnHorse || config_.startInBoat;
    if (config_.loadSlot >= 0) {
        if (!loadGame(config_.loadSlot)) TraceLog(LOG_WARNING, "SAVE: [%s] cannot be loaded", saveSlotPath(config_.loadSlot).c_str());
    } else if (config_.showTitle || (!captureMode && island_->hasMap() && !forced)) {
        gameStarted_ = false;
    }

    // En mode capture, le temps avance d'un pas fixe par image : la capture
    // montre toujours le même instant, quelle que soit la vitesse du PC.
    const int captureFrame = static_cast<int>(config_.screenshotSeconds / kFixedDt);
    constexpr int kWarmupFrames = 30;   // premières images ignorées pour la mesure
    double perfStart = 0.0;
    double lastFrameTime = 0.0;
    double worstFrameMs = 0.0;   // pire image mesurée (à-coups)
    int frame = 0;
    int exitCode = 0;

    menu_.setMsaaActive(msaaActive_);
    menu_.setMap(island_->hasMap() ? mapName_ : std::string{});
    if (!gameStarted_) {
        // Écran titre : le jeu n'a pas encore tourné, le chevalier n'est pas
        // encore posé sur le sol (hauteur 0) : on l'y pose.
        player_.carry(player_.x(), std::max(island_->heightAt(player_.x(), player_.z()), island_->waterLevelAt(player_.x(), player_.z()) - player_.swimDepth),
                      player_.z(), player_.facing(), 0.0f, 0.0f);
        menu_.openTitle();
    }
    if (config_.openInventory) openInventory();
    if (!config_.menuPage.empty()) {
        const std::string& p = config_.menuPage;
        menu_.open(p == "settings" ? GameMenu::Page::Settings
                   : p == "graphics" ? GameMenu::Page::Graphics
                   : p == "sound"    ? GameMenu::Page::Sound
                   : p == "controls" ? GameMenu::Page::Controls
                   : p == "save"     ? GameMenu::Page::Save
                   : p == "load"     ? GameMenu::Page::Load
                                     : GameMenu::Page::Main);
    }

    while (!WindowShouldClose() && !quitRequested_) {
        if (frame == kWarmupFrames) perfStart = GetTime();
        const double now = GetTime();
        if (frame > kWarmupFrames) worstFrameMs = std::max(worstFrameMs, (now - lastFrameTime) * 1000.0);
        lastFrameTime = now;
        update(captureMode ? kFixedDt : GetFrameTime());

        BeginDrawing();
        draw();
        if (recordMode && frame % 4 == 0) {   // 60 images/s simulées -> 1 sur 4
            saveScreenshot(TextFormat("%s/frame_%03d.png", config_.recordDir.c_str(), frame / 4));
        }
        const bool captureNow = captureMode && frame >= captureFrame;
        if (captureNow) {
            const double elapsed = GetTime() - perfStart;
            const int measured = frame - kWarmupFrames;
            if (measured > 0 && elapsed > 0.0) {
                TraceLog(LOG_INFO, "PERF: %d glyphs, %d frames, %.3f ms/frame (%.0f FPS), worst %.1f ms, vsync %s",
                         chunks_.glyphCount() + chunks_.mossCount(), measured, 1000.0 * elapsed / measured, measured / elapsed,
                         worstFrameMs, config_.vsync ? "on" : "off");
            }
            if (!config_.screenshotPath.empty()) exitCode = saveScreenshot(config_.screenshotPath) ? 0 : 1;
        }
        EndDrawing();

        if (captureNow) {
            if (config_.saveSlot >= 0) saveGame(config_.saveSlot);
            break;
        }
        ++frame;
    }

    // En quittant : sauvegarde automatique (pas en plein combat, ni depuis
    // l'écran titre : aucune partie n'a commencé).
    if (savesEnabled_ && gameStarted_ && !inDanger()) saveGame(0);
    saveSettings();
    unloadScene();
    CloseWindow();
    return exitCode;
}

void App::setSoftEdges(bool soft) {
    glyphRenderer_.softEdges = soft;
    water_.softEdges = soft;
    ascii_.softEdges = soft;
    stoneText_.softEdges = soft;
    for (auto& pass : horsePasses_) pass->softEdges = soft;
    for (auto& pass : enemyPasses_) pass->softEdges = soft;
    for (auto& pass : merchantPasses_) pass->softEdges = soft;
    for (auto& pass : villagerPasses_) pass->softEdges = soft;
    inventoryPass_.softEdges = soft;
    atmosphere_.setSoftEdges(soft);
}

void App::applySettings() {
    // Plein écran sans bordure : la fenêtre couvre l'écran, sans changer de
    // mode vidéo (bascule rapide, pas d'écran noir).
    if (settings_.fullscreen != IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) ToggleBorderlessWindowed();
    // Taille de la fenêtre : seulement quand le réglage change (on ne
    // défait pas une fenêtre agrandie à la souris).
    const Vector2 wanted{static_cast<float>(settings_.windowWidth), static_cast<float>(settings_.windowHeight)};
    if (!settings_.fullscreen && (wanted.x != appliedWindowSize_.x || wanted.y != appliedWindowSize_.y)) {
        appliedWindowSize_ = wanted;
        SetWindowSize(settings_.windowWidth, settings_.windowHeight);
        const int m = GetCurrentMonitor();
        const Vector2 origin = GetMonitorPosition(m);
        SetWindowPosition(static_cast<int>(origin.x) + (GetMonitorWidth(m) - settings_.windowWidth) / 2,
                          static_cast<int>(origin.y) + (GetMonitorHeight(m) - settings_.windowHeight) / 2);
    }
    if (settings_.vsync != IsWindowState(FLAG_VSYNC_HINT)) {
        if (settings_.vsync) SetWindowState(FLAG_VSYNC_HINT);
        else ClearWindowState(FLAG_VSYNC_HINT);
    }
    SetTargetFPS(settings_.fpsLimit);
    // Bords adoucis : il leur faut le MSAA, choisi à l'ouverture de la fenêtre.
    setSoftEdges(settings_.antialias && msaaActive_);
    showMinimap_ = settings_.showMinimap;
    if (!villagerPasses_.empty() && static_cast<int>(villagerPasses_.size()) != settings_.villagersShown) resizeVillagerPasses(settings_.villagersShown);
    audio_.setVolumes(settings_.masterVolume / 100.0f, settings_.musicVolume / 100.0f, settings_.effectsVolume / 100.0f,
                      settings_.ambienceVolume / 100.0f);
}

void App::resizeVillagerPasses(int count) {
    // Une passe ASCII (une image cachée de la taille de l'écran) par habitant
    // dessiné : 8, 16 ou 24 (~0,4 ms chacun).
    for (auto& pass : villagerPasses_) pass->unload();
    villagerPasses_.clear();
    for (int i = 0; i < count; ++i) {
        auto pass = std::make_unique<render::AsciiPass>();
        if (!pass->load(dataPath("shaders/ascii.vs"), dataPath("shaders/ascii.fs"), atlas_)) break;
        pass->softEdges = settings_.antialias && msaaActive_;
        villagerPasses_.push_back(std::move(pass));
    }
}

void App::saveSettings() {
    if (!settingsFile_) return;
    settings_.showMinimap = showMinimap_;
    // Fenêtre agrandie à la main : gardée pour le prochain lancement (en
    // plein écran, l'état de la fenêtre dessous ne compte pas).
    if (!settings_.fullscreen) settings_.maximized = IsWindowMaximized();
    if (!settings_.save(savePath("settings.ini"))) TraceLog(LOG_WARNING, "SETTINGS: could not save");
}

bool App::loadScene() {
    // Son : carte son ouverte en jeu ; en capture, seulement avec --sound
    // (sinon silencieux, mais les pas et ambiances sont comptés).
    const bool capture = !config_.screenshotPath.empty() || !config_.recordDir.empty();
    audio_.load(dataPath("assets/sounds/"), !capture || config_.sound);
    audio_.setVolumes(settings_.masterVolume / 100.0f, settings_.musicVolume / 100.0f, settings_.effectsVolume / 100.0f,
                      settings_.ambienceVolume / 100.0f);
    const std::vector<render::GlyphSource> sources{
        {dataPath("assets/fonts/DejaVuSansMono.ttf"), kAtlasSymbols},
    };
    if (!atlas_.build(sources)) return false;
    if (!glyphRenderer_.load(dataPath("shaders/glyph.vs"), dataPath("shaders/glyph.fs"))) return false;
    treeFillShader_ = render::loadShaderWithIncludes(dataPath("shaders/tree_fill.vs"), dataPath("shaders/tree_fill.fs"));
    if (treeFillShader_.id == 0) TraceLog(LOG_WARNING, "TREES: tree_fill shader failed, plain silhouettes");
    if (!lightMap_.load(dataPath("shaders/light_splat.fs"))) TraceLog(LOG_WARNING, "LIGHTMAP: disabled");
    if (!worldMap_.load(dataPath("shaders/world_map.fs"))) TraceLog(LOG_WARNING, "WORLDMAP: disabled");
    if (!menu_.load(dataPath("assets/fonts/DejaVuSansMono.ttf"))) TraceLog(LOG_WARNING, "MENU: font failed to load");
    // Inventaire : objets, sac de départ, écran, passe ASCII du chevalier.
    if (!dialogue_.load(editableDataPath("assets/data/npcs.ini"))) TraceLog(LOG_WARNING, "VILLAGERS: npcs.ini missing");
    if (items_.load(editableDataPath("assets/data/items.ini"))) {
        TraceLog(LOG_INFO, "ITEMS: %d items", items_.size());
    } else {
        TraceLog(LOG_WARNING, "ITEMS: assets/data/items.ini not found, empty inventory");
    }
    inventory_.reset(items_);
    if (!inventoryScreen_.load(dataPath("assets/fonts/DejaVuSansMono.ttf"), dataPath("assets/icons/items"), items_)) {
        TraceLog(LOG_WARNING, "INVENTORY: font failed to load");
    }
    if (!inventoryPass_.load(dataPath("shaders/ascii.vs"), dataPath("shaders/ascii.fs"), atlas_)) TraceLog(LOG_WARNING, "INVENTORY: ascii pass failed");
    inventoryPass_.softEdges = config_.antialias;
    if (!hud_.load(dataPath("assets/fonts/DejaVuSansMono.ttf"))) TraceLog(LOG_WARNING, "HUD: font failed to load");
    if (config_.vitals[0] >= 0.0f) vitals_.health = config_.vitals[0];
    if (config_.vitals[1] >= 0.0f) vitals_.mana = config_.vitals[1];
    if (config_.vitals[2] >= 0.0f) vitals_.stamina = config_.vitals[2];
    if (!atmosphere_.load(dataPath("shaders/particles.vs"), dataPath("shaders/glyph.fs"))) return false;
    atmosphere_.setSoftEdges(config_.antialias);
    if (!stone_.load(dataPath("shaders/stone.vs"), dataPath("shaders/stone.fs"))) return false;
    if (!water_.load(dataPath("shaders/water.vs"), dataPath("shaders/water.fs"), atlas_)) return false;
    water_.softEdges = config_.antialias;

    // Personnage : modèle animé + conversion en ASCII.
    const std::string models = dataPath("assets/models/kaykit/");
    if (!hero_.load(models + "Knight.glb",
                    {models + "Rig_Medium_General.glb", models + "Rig_Medium_MovementBasic.glb",
                     models + "Rig_Medium_Simulation.glb", models + "Rig_Medium_CombatMelee.glb"},
                    dataPath("shaders/character.vs"), dataPath("shaders/character.fs"))) {
        return false;
    }
    // Équipement visible : pièces d'armure et objets en main (items.ini).
    loadEquipmentModels(models);
    applyEquipment();
    // Chevaux (Quaternius, CC0) : deux robes, shader du personnage ; une passe
    // ASCII par cheval visible (au plus 3), comme le personnage.
    {
        const std::string animals = dataPath("assets/models/animals/");
        if (!horseModels_[0].load(animals + "Horse.glb", hero_.shader(), 2.3f)) TraceLog(LOG_WARNING, "HORSES: brown horse missing");
        if (!horseModels_[1].load(animals + "White_Horse.glb", hero_.shader(), 2.3f)) TraceLog(LOG_WARNING, "HORSES: white horse missing");
        horsePasses_.clear();
        for (int i = 0; i < 3; ++i) {
            auto pass = std::make_unique<render::AsciiPass>();
            if (!pass->load(dataPath("shaders/ascii.vs"), dataPath("shaders/ascii.fs"), atlas_)) break;
            pass->softEdges = config_.antialias;
            horsePasses_.push_back(std::move(pass));
        }
    }
    // Squelettes (KayKit Skeletons, CC0) : même squelette et mêmes
    // animations que le chevalier ; armes en main. Une passe ASCII par
    // squelette visible (au plus 4).
    {
        const std::string skel = dataPath("assets/models/skeletons/");
        static const char* const kFiles[world::kSkeletonKinds] = {"Skeleton_Minion", "Skeleton_Warrior", "Skeleton_Rogue"};
        static const char* const kWeapons[world::kSkeletonKinds] = {"Skeleton_Blade", "Skeleton_Axe", "Skeleton_Blade"};
        static const char* const kShields[world::kSkeletonKinds] = {"", "Skeleton_Shield_Large_A", "Skeleton_Shield_Small_A"};
        for (int k = 0; k < world::kSkeletonKinds; ++k) {
            render::CharacterModel& m = enemyModels_[static_cast<size_t>(k)];
            if (!m.load(skel + kFiles[k] + ".glb",
                        {models + "Rig_Medium_General.glb", models + "Rig_Medium_MovementBasic.glb", models + "Rig_Medium_CombatMelee.glb"},
                        dataPath("shaders/character.vs"), dataPath("shaders/character.fs"))) {
                TraceLog(LOG_WARNING, "ENEMIES: [%s] not loaded", kFiles[k]);
                continue;
            }
            if (m.loadProp("weapon", skel + "items/" + kWeapons[k] + ".gltf")) m.hold(0, "weapon");
            if (kShields[k][0] != '\0' && m.loadProp("shield", skel + "items/" + kShields[k] + ".gltf")) m.hold(1, "shield");
            m.shareShader(hero_.shader());   // éclairé comme le chevalier
        }
        // Bêtes (Quaternius, CC0) : loup (comme les chevaux), araignée (ses
        // propres noms d'animations, pas de galop ni de coup reçu).
        const std::string beasts = dataPath("assets/models/beasts/");
        render::AnimalModel::Names wolf;
        wolf.headLow = "Idle_2_HeadLow";
        if (!beastModels_[0].load(beasts + "Wolf.glb", hero_.shader(), 1.35f, wolf)) TraceLog(LOG_WARNING, "ENEMIES: wolf missing");
        render::AnimalModel::Names spider;
        spider.idle = "Spider_Idle";
        spider.walk = "Spider_Walk";
        spider.gallop = spider.graze = spider.headLow = spider.hurt = "";
        spider.attack = "Spider_Attack";
        spider.death = "Spider_Death";
        spider.leap = "Spider_Jump";
        if (!beastModels_[1].load(beasts + "Spider.glb", hero_.shader(), 1.5f, spider)) TraceLog(LOG_WARNING, "ENEMIES: spider missing");
        enemyPasses_.clear();
        for (int i = 0; i < 4; ++i) {
            auto pass = std::make_unique<render::AsciiPass>();
            if (!pass->load(dataPath("shaders/ascii.vs"), dataPath("shaders/ascii.fs"), atlas_)) break;
            pass->softEdges = config_.antialias;
            enemyPasses_.push_back(std::move(pass));
        }
    }
    // Marchands (KayKit Adventurers, CC0) : le voyageur (Ranger, sans son
    // carquois) et le fourreur (Barbarian, chapeau d'ours), sans arme ; mêmes
    // animations que le chevalier. Une passe ASCII par marchand visible (au plus 2).
    {
        static const char* const kLooks[2] = {"Ranger", "Barbarian"};
        for (size_t k = 0; k < merchantModels_.size(); ++k) {
            render::CharacterModel& m = merchantModels_[k];
            if (!m.load(models + kLooks[k] + ".glb", {models + "Rig_Medium_General.glb", models + "Rig_Medium_MovementBasic.glb"},
                        dataPath("shaders/character.vs"), dataPath("shaders/character.fs"))) {
                TraceLog(LOG_WARNING, "MERCHANTS: [%s] not loaded", kLooks[k]);
                continue;
            }
            m.shareShader(hero_.shader());
        }
        if (const int quiver = merchantModels_[0].findMesh("Ranger_Quiver"); quiver >= 0) merchantModels_[0].setMeshVisible(quiver, false);
        merchantPasses_.clear();
        for (int i = 0; i < 2; ++i) {
            auto pass = std::make_unique<render::AsciiPass>();
            if (!pass->load(dataPath("shaders/ascii.vs"), dataPath("shaders/ascii.fs"), atlas_)) break;
            pass->softEdges = config_.antialias;
            merchantPasses_.push_back(std::move(pass));
        }
        if (!tradeScreen_.load(dataPath("assets/fonts/DejaVuSansMono.ttf"))) TraceLog(LOG_WARNING, "MERCHANTS: trade screen font missing");
    }
    // Habitants (KayKit Adventurers, CC0) : le garde (chevalier, épée et
    // bouclier), puis barbare, rôdeur (sans carquois), mage, voleur, voleur
    // encapuchonné (sans masque). Une passe ASCII pour chacun des 16 plus proches :
    // une capitale entière à l'écran (~0,4 ms chacun : pose et rendu).
    {
        static const char* const kLooks[6] = {"Knight", "Barbarian", "Ranger", "Mage", "Rogue", "Rogue_Hooded"};
        for (size_t k = 0; k < villagerModels_.size(); ++k) {
            render::CharacterModel& m = villagerModels_[k];
            if (!m.load(models + kLooks[k] + ".glb", {models + "Rig_Medium_General.glb", models + "Rig_Medium_MovementBasic.glb"},
                        dataPath("shaders/character.vs"), dataPath("shaders/character.fs"))) {
                TraceLog(LOG_WARNING, "VILLAGERS: [%s] not loaded", kLooks[k]);
                continue;
            }
            m.shareShader(hero_.shader());
        }
        if (villagerModels_[0].loadProp("sword", models + "items/sword_1handed.gltf")) villagerModels_[0].hold(0, "sword");
        if (villagerModels_[0].loadProp("shield", models + "items/shield_round.gltf")) villagerModels_[0].hold(1, "shield");
        if (const int quiver = villagerModels_[2].findMesh("Ranger_Quiver"); quiver >= 0) villagerModels_[2].setMeshVisible(quiver, false);
        if (const int mask = villagerModels_[5].findMesh("RogueHooded_Mask"); mask >= 0) villagerModels_[5].setMeshVisible(mask, false);
        // Chope (voyageurs) et bâton (mages), tenus selon le rôle au moment du dessin.
        for (size_t k = 1; k < villagerModels_.size(); ++k) villagerModels_[k].loadProp("mug", models + "items/mug_full.gltf");
        villagerModels_[3].loadProp("staff", models + "items/staff.gltf");
        resizeVillagerPasses(settings_.villagersShown);
    }
    menu_.setAudio(&audio_);
    inventoryScreen_.setAudio(&audio_);
    tradeScreen_.setAudio(&audio_);
    if (!ascii_.load(dataPath("shaders/ascii.vs"), dataPath("shaders/ascii.fs"), atlas_)) return false;
    ascii_.softEdges = config_.antialias;
    ascii_.backgroundScale = 0.16f;
    // Pierre en blocs de texte (vue orthographique) : même principe que le
    // personnage, grille accrochée au monde. Rampe : celle de [stone].
    if (!stoneText_.load(dataPath("shaders/ascii.vs"), dataPath("shaders/stone_text.fs"), atlas_)) return false;
    stoneText_.softEdges = config_.antialias;
    if (!shadows_.load(dataPath("shaders/shadow2d.vs"), dataPath("shaders/shadow2d.fs"))) return false;

    // Emplacements des uniformes d'éclairage de chaque shader éclairé.
    lightingUniforms_[0].fetch(glyphRenderer_.shader());
    lightingUniforms_[1].fetch(stone_.shader());
    lightingUniforms_[2].fetch(water_.shader());
    lightingUniforms_[3].fetch(hero_.shader());
    lightingUniforms_[4].fetch(atmosphere_.particleShader());
    if (treeFillShader_.id != 0) lightingUniforms_[5].fetch(treeFillShader_);

    // Monde : île, objets, sol (zones), eau. Le joueur part près de la côte sud.
    rebuildWorld();
    if (config_.hasSpawn) {
        spawnX_ = config_.spawnX;
        spawnZ_ = config_.spawnZ;
    }
    player_.spawn(spawnX_, spawnZ_);

    cameraRig_.setTarget(Vector3{player_.x(), island_->heightAt(player_.x(), player_.z()) + 0.8f, player_.z()});
    if (config_.fov > 0.0f) cameraRig_.fovDegrees = config_.fov;
    // Vue 2D : caméra loin par défaut (~14 m de carte en hauteur) : le texte
    // des objets forme une trame serrée et on voit beaucoup de décor.
    if (!config_.view3d) cameraRig_.setDistance(19.0f);
    if (config_.hasCameraTarget) {
        cameraRig_.follow = false;
        cameraRig_.setTarget(Vector3{config_.cameraTargetX, 0.0f, config_.cameraTargetZ});
    }
    if (config_.cameraDistance > 0.0f) cameraRig_.setDistance(config_.cameraDistance);

    // Premières zones de sol générées avant la première image.
    chunks_.update(detailCamera(), true);
    return true;
}

Camera3D App::detailCamera() const {
    if (!config_.view3d) {
        // Vue 2D : caméra au-dessus du centre de l'écran, à la distance de
        // zoom (niveaux de détail), qui voit le rectangle de carte affiché.
        render::View2D view;
        view.set(cameraRig_.target(), cameraRig_.viewHeight(), GetRenderWidth(), GetRenderHeight());
        return view.cullCamera(cameraRig_.distance());
    }
    // Caméra placée comme avec l'angle de référence : les niveaux de détail
    // et le choix des zones ne changent pas avec un téléobjectif.
    Camera3D c = cameraRig_.camera();
    c.position = cameraRig_.referenceEye();
    return c;
}

void App::rebuildWorld() {
    const double start = GetTime();
    const std::string path = editableDataPath("assets/data/materials.ini");
    if (!render::loadMaterials(path, materials_)) {
        TraceLog(LOG_WARNING, "MATERIALS: [%s] not found, using defaults", path.c_str());
    } else {
        TraceLog(LOG_INFO, "MATERIALS: loaded [%s]", path.c_str());
    }

    // Monde : la carte importée (tools/azgaar_import.py), sinon l'île de test
    // (rayon du fichier de réglages, ou de --radius).
    const float radius = config_.islandRadius > 0.0f ? config_.islandRadius : materials_.islandRadius;
    island_.emplace(radius, kIslandSeed);
    places_.clear();
    if (overviewTexture_.id != 0) UnloadTexture(overviewTexture_);
    overviewTexture_ = Texture2D{};
    const bool wantMap = materials_.map.enabled && !config_.testIsland && config_.islandRadius <= 0.0f;
    if (wantMap) {
        const std::string folder = editableDataPath(materials_.map.folder);
        if (island_->loadMap(folder + "/terrain.bin", materials_.map.settings)) {
            places_ = world::loadPlaces(folder + "/places.json");
            const std::string preview = folder + "/preview_overview.png";
            if (FileExists(preview.c_str())) {
                overviewTexture_ = LoadTexture(preview.c_str());
                SetTextureFilter(overviewTexture_, TEXTURE_FILTER_BILINEAR);
            }
            TraceLog(LOG_INFO, "MAP: [%s] loaded, %d places", folder.c_str(), static_cast<int>(places_.size()));
            const std::vector<world::WaterBody>& bodies = island_->waterBodies();
            for (size_t i = 1; i < bodies.size(); ++i) {
                const world::Bounds& r = bodies[i].bounds;
                TraceLog(LOG_INFO, "MAP: lake %d at %.1f m, around %.0f,%.0f (%.0f x %.0f m)", static_cast<int>(i),
                         static_cast<double>(bodies[i].level), static_cast<double>(0.5f * (r.x0 + r.x1)),
                         static_cast<double>(0.5f * (r.z0 + r.z1)), static_cast<double>(r.x1 - r.x0),
                         static_cast<double>(r.z1 - r.z0));
            }
            // Routes d'Azgaar (routes.bin) : remplacent les sentiers du bruit.
            auto roads = std::make_shared<world::RoadNetwork>();
            if (roads->load(folder + "/routes.bin", materials_.map.roads, kIslandSeed)) {
                island_->setRoads(roads);
                TraceLog(LOG_INFO, "MAP: %d roads and trails", roads->routeCount());
            } else {
                TraceLog(LOG_WARNING, "MAP: [%s/routes.bin] missing, no roads (rerun tools/azgaar_import.py)", folder.c_str());
            }
            // Rivières (rivers.bin) : eau, lit creusé, niveau propre.
            if (island_->loadRivers(folder + "/rivers.bin", materials_.map.rivers)) {
                TraceLog(LOG_INFO, "MAP: %d rivers", island_->rivers()->count());
                // Repères pour les captures : milieu des rivières les plus larges.
                std::vector<const world::RiverNetwork::Polyline*> widest;
                for (const world::RiverNetwork::Polyline& line : island_->rivers()->rivers()) widest.push_back(&line);
                std::sort(widest.begin(), widest.end(), [](auto* a, auto* b) { return a->halfWidth.back() > b->halfWidth.back(); });
                for (size_t i = 0; i < widest.size() && i < 3; ++i) {
                    const world::RiverNetwork::Polyline& line = *widest[i];
                    const size_t m = line.x.size() / 2;
                    TraceLog(LOG_INFO, "MAP: river %.0f m wide at %.0f,%.0f (water at %.1f m)",
                             static_cast<double>(2.0f * line.halfWidth[m]), static_cast<double>(line.x[m]),
                             static_cast<double>(line.z[m]), static_cast<double>(line.level[m]));
                }
                // Et la source sur la terre de la plus large.
                const world::RiverNetwork::Polyline* spring = nullptr;
                for (const world::RiverNetwork::Polyline* line : widest) {
                    if (line->spring && line->x.size() > 20) {
                        spring = line;
                        break;
                    }
                }
                if (spring) {
                    TraceLog(LOG_INFO, "MAP: river spring at %.0f,%.0f", static_cast<double>(spring->x[0]),
                             static_cast<double>(spring->z[0]));
                }
            } else if (materials_.map.rivers.enabled) {
                TraceLog(LOG_WARNING, "MAP: [%s/rivers.bin] missing, no rivers (rerun tools/azgaar_import.py)", folder.c_str());
            }
            // Lieux : clairière, sol aplani, place en terre battue, pierre
            // levée, selon leur sorte ([places]).
            std::vector<world::PlaceArea> areas;
            for (const world::Place& p : places_) {
                const render::MapStyle::PlaceKind& k = p.kind == "capital" ? materials_.map.capital
                                                       : p.kind == "city" || p.kind == "town" ? materials_.map.city
                                                       : p.kind == "fort"                   ? materials_.map.fort
                                                                                            : materials_.map.other;
                world::PlaceArea area{p.x, p.z, k.radius, k.plaza, k.marker};
                area.houses = k.houses;
                area.kind = static_cast<std::uint8_t>(&k == &materials_.map.capital ? 1
                                                      : &k == &materials_.map.city ? 2
                                                      : &k == &materials_.map.fort ? 3
                                                                                   : 0);
                areas.push_back(area);
            }
            island_->setPlaces(std::move(areas));
            // Ponts : là où les routes traversent les rivières.
            island_->buildBridges();
            const std::vector<world::Bridge>& bridges = island_->bridges();
            TraceLog(LOG_INFO, "MAP: %d bridges", static_cast<int>(bridges.size()));
            for (size_t i = 0; i < bridges.size() && i < 3; ++i) {
                TraceLog(LOG_INFO, "MAP: bridge at %.0f,%.0f (%.0f m)", static_cast<double>(0.5f * (bridges[i].ax + bridges[i].bx)),
                         static_cast<double>(0.5f * (bridges[i].az + bridges[i].bz)), static_cast<double>(bridges[i].length()));
            }
        } else {
            TraceLog(LOG_WARNING, "MAP: [%s/terrain.bin] missing or invalid, using the test island. Run: "
                                  "python tools/azgaar_import.py \"map/<export>.json\" %s",
                     folder.c_str(), materials_.map.folder.c_str());
        }
    }
    const world::Island& island = *island_;

    float spawnZ = 0.0f;
    if (island.hasMap()) {
        // Départ : le lieu de --goto, sinon celui de [map] spawn, sinon la
        // première capitale, sinon le centre de la carte. 6 m au sud du
        // centre du lieu (la pierre levée est au centre).
        const world::Place* place = nullptr;
        if (!config_.gotoPlace.empty()) {
            place = world::findPlace(places_, config_.gotoPlace);
            if (!place) TraceLog(LOG_WARNING, "MAP: --goto: no place named '%s'", config_.gotoPlace.c_str());
        }
        if (!place) place = world::findPlace(places_, materials_.map.spawn);
        for (const world::Place& p : places_) {
            if (place == nullptr && p.kind == "capital") place = &p;
        }
        spawnX_ = place ? place->x : 0.0f;
        spawnZ_ = place ? place->z + 6.0f : 0.0f;
        spawnZ = spawnZ_;
        if (place) TraceLog(LOG_INFO, "MAP: spawn at %s (%.0f, %.0f)", place->name.c_str(), static_cast<double>(spawnX_), static_cast<double>(spawnZ_));
    } else {
        // Île de test : départ dans l'herbe, près de la côte sud (on remonte
        // vers le centre jusqu'à trouver de l'herbe).
        spawnZ = radius * 0.6f;
        while (spawnZ > 0.0f && island.groundAt(0.0f, spawnZ) != world::Ground::Grass) spawnZ -= 0.5f;
        spawnX_ = 0.0f;
        spawnZ_ = spawnZ;
    }
    if (config_.hasSpawn) {
        spawnX_ = config_.spawnX;
        spawnZ_ = config_.spawnZ;
    }
    // Île de test : colline placée par rapport au départ habituel (même place
    // avec --spawn, pour pouvoir s'y poser).
    if (!island.hasMap()) island_->setHill(materials_.terrain.hill, 0.0f, spawnZ);
    island_->setPaths(materials_.path.paths);
    // Biomes de la carte : réglages du monde ([biome.N] de materials.ini).
    if (island.hasMap()) {
        std::vector<world::BiomeSettings> biomes;
        for (const render::BiomeStyle& b : materials_.biomes) biomes.push_back(b.world);
        world::BiomeSettings fallback;
        fallback.forest = materials_.props.forestCover;
        island_->setBiomes(std::move(biomes), fallback);
    }
    terrainMap_.build(*island_);
    glyphRenderer_.heightMap = terrainMap_.texture();
    glyphRenderer_.heightRect = terrainMap_.rect();
    atmosphere_.setHeightMap(terrainMap_.texture(), terrainMap_.rect());
    shadows_.heightMap = terrainMap_.texture();
    shadows_.heightRect = terrainMap_.rect();

    // Rochers modélisés dans Blender (tools/make_rock.py) : leur emprise au
    // sol est transmise au monde, qui place les copies.
    propModels_ = render::loadPropModels(editableDataPath("assets/models/rocks"));
    materials_.props.modelFootprints.clear();
    for (const render::PropModel& m : propModels_) materials_.props.modelFootprints.push_back(m.footprint);

    // Rochers, colonnes, arbres : placés case par case, à la demande (grille
    // spatiale) ; leurs formes 3D et leur mousse sont faites par zone (rendu).
    auto grid = std::make_shared<world::PropGrid>();
    grid->build(island, materials_.props, spawnX_, spawnZ_);
    grid_ = grid;
    if (island.hasMap()) {
        const world::BiomeSettings b = island.biomeSettingsAt(spawnX_, spawnZ_);
        TraceLog(LOG_INFO, "MAP: biome %d at the start (forest %.2f, trees %.2f, rocks %.2f, forest here %.2f)",
                 island.biomeAt(spawnX_, spawnZ_), static_cast<double>(b.forest), static_cast<double>(b.trees),
                 static_cast<double>(b.rocks), static_cast<double>(grid_->forestAt(spawnX_, spawnZ_)));
    }
    stone_.setStyle(materials_.stone, atlas_);
    stone_.cliffSlope = materials_.terrain.cliffSlope;
    stoneText_.setRamp(materials_.stone.textRamp, atlas_);
    stoneText_.backgroundScale = materials_.stone.textBackground;
    stoneText_.bold = materials_.stone.textBold;
    stoneText_.glyphBox = materials_.stone.textGlyphBox;

    // Sol, pierre et mousse : générés par zones, à la demande (GroundChunks).
    auto context = std::make_shared<render::GroundContext>(render::GroundContext{
        island, materials_, grid_, render::glyphIndices(materials_.sand.symbols, atlas_),
        render::glyphIndices(materials_.grass.symbols, atlas_), render::glyphIndices(materials_.blades.symbols, atlas_),
        render::glyphIndices(materials_.moss.symbols, atlas_),
        std::make_shared<const std::vector<render::PropModel>>(propModels_)});
    for (const render::TreeStyle& t : materials_.trees) {
        context->leafGlyphs.push_back(render::glyphIndices(t.needleSymbols, atlas_));
        context->trunkGlyphs.push_back(render::glyphIndices(t.trunkSymbols, atlas_));
    }
    context->lineGlyphs = render::glyphIndices("|/-\\", atlas_);
    context->pathGlyphs = render::glyphIndices(materials_.path.ground.symbols, atlas_);
    context->snowGlyphs = render::glyphIndices(materials_.snow.symbols, atlas_);
    context->bridgeGlyphs = render::glyphIndices("█=", atlas_);
    context->houseGlyphs = render::glyphIndices(render::houseSymbols(), atlas_);
    context->viewHeightScale = std::cos(kSpritePitchDegrees * DEG2RAD);
    context->barkGlyphs = render::glyphIndices(materials_.wood.barkSymbols, atlas_);
    context->ringGlyphs = render::glyphIndices(materials_.wood.ringSymbols, atlas_);
    context->logGlyphs = render::glyphIndices(materials_.wood.logSymbols, atlas_);
    for (const render::DecorRecipe& d : materials_.decor) {
        context->decorGlyphs.push_back(render::glyphIndices(d.symbols, atlas_));
        context->decorAccents.push_back(render::glyphIndices(d.accentSymbols, atlas_));
    }
    chunks_.reset(context);

    // Eau : masque de la côte, style.
    water_.build(island);
    water_.setStyle(materials_.water, atlas_);

    // Carte du jeu : textures, zones explorées. Elles sont gardées avec chaque
    // partie (saveGame) ; au départ, l'ancien fichier de la carte
    // (<carte>_explored.bin, d'avant les parties) est relu, et remplacé si une
    // partie est reprise. En capture, on part de zéro (images reproductibles).
    mapName_ = materials_.map.folder.substr(materials_.map.folder.find_last_of("/\\") + 1);
    if (island.hasMap()) {
        if (explorationPath_.empty() || exploration_.empty()) {
            exploration_.init(island.bounds());
            explorationPath_ = core::savePath(mapName_ + "_explored.bin");
            if (!captureMode_ && exploration_.load(explorationPath_)) TraceLog(LOG_INFO, "MAP: exploration loaded [%s]", explorationPath_.c_str());
        }
        if (config_.revealAll) exploration_.revealAll();
        worldMap_.build(island, editableDataPath(materials_.map.folder) + "/map.json", grid_.get());
        mapCenter_ = Vector2{spawnX_, spawnZ_};
        worldMap_.setDarkness(config_.mapDarkness >= 0.0f ? config_.mapDarkness : materials_.map.mapDarkness);
    }

    // Ambiance : feux, pluie.
    // Barques : au hasard le long des rives (mer, lacs), plus près des ports.
    boardedBoat_ = -1;
    boats_.place(island, places_, materials_.boats);
    boatRenderer_.setup(atlas_, materials_.wood.dark, materials_.wood.light);
    // Herbe de rive au bord des rivières et des lacs (à cueillir) ; pas de butin au départ.
    pickupRenderer_.setup(atlas_);
    pickups_.clearLoot();
    pickups_.placeHerbs(island, kHerbsPerKm2, items_.herbItem);
    TraceLog(LOG_INFO, "PICKUPS: %d tufts of %s", static_cast<int>(pickups_.all().size()), items_.herbItem.c_str());
    if (const int n = pickups_.nearest(spawnX_, spawnZ_, 1e6f); n >= 0) {
        TraceLog(LOG_INFO, "PICKUPS: nearest tuft at %.1f,%.1f", pickups_.all()[static_cast<size_t>(n)].x, pickups_.all()[static_cast<size_t>(n)].z);
    }
    TraceLog(LOG_INFO, "BOATS: %d on the shores", static_cast<int>(boats_.boats().size()));
    if (!boats_.boats().empty()) {
        const int n = boats_.nearest(spawnX_, spawnZ_, 1e6f);
        const world::Boat& b = boats_.boats()[static_cast<size_t>(n)];
        TraceLog(LOG_INFO, "BOATS: nearest to spawn at %.1f,%.1f", static_cast<double>(b.x), static_cast<double>(b.z));
        if (config_.startInBoat) boardedBoat_ = n;   // --boat : départ assis dedans
    }
    // Chevaux : troupeaux au hasard dans les prairies et les savanes.
    riddenHorse_ = myHorse_ = -1;
    herds_.place(island, grid_.get(), materials_.horses);
    {
        int near = 0;
        for (const world::Horse& h : herds_.horses()) near += std::hypot(h.x - spawnX_, h.z - spawnZ_) < 1500.0f ? 1 : 0;
        TraceLog(LOG_INFO, "HORSES: %d in the meadows, %d within 1.5 km of the spawn", static_cast<int>(herds_.horses().size()), near);
    }
    if (!herds_.horses().empty()) {
        const int n = herds_.nearest(spawnX_, spawnZ_, 1e6f);
        world::Horse& h = herds_.horses()[static_cast<size_t>(n)];
        TraceLog(LOG_INFO, "HORSES: nearest to spawn at %.1f,%.1f", static_cast<double>(h.x), static_cast<double>(h.z));
        if (config_.startOnHorse) {   // --horse : départ dessus (apprivoisé)
            riddenHorse_ = myHorse_ = n;
            h.tamed = true;
        }
    }
    // Squelettes : camps au hasard, loin des lieux ; coffres dans certains.
    enemies_.place(island, grid_.get(), places_, materials_.enemies);
    placeChests();
    placeMerchants();
    villagers_.place(island, grid_.get(), places_, static_cast<int>(villagerModels_.size()));
    talks_.assign(villagers_.all().size(), 0);
    speaker_ = -1;
    TraceLog(LOG_INFO, "VILLAGERS: %d in the places", static_cast<int>(villagers_.all().size()));
    {
        const world::Villager* closest = nullptr;   // repère pour les captures
        float best = 1e9f;
        for (const world::Villager& v : villagers_.all()) {
            const float d = std::hypot(v.x - spawnX_, v.z - spawnZ_);
            if (d < best) {
                best = d;
                closest = &v;
            }
        }
        if (closest != nullptr) TraceLog(LOG_INFO, "VILLAGERS: nearest to spawn at %.1f,%.1f", static_cast<double>(closest->x), static_cast<double>(closest->z));
    }
    {
        int near = 0;
        for (const world::Enemy& e : enemies_.enemies()) near += std::hypot(e.x - spawnX_, e.z - spawnZ_) < 1500.0f ? 1 : 0;
        int perKind[world::kEnemyKinds] = {};
        float nearestKind[world::kEnemyKinds];
        world::Enemy closest[world::kEnemyKinds];
        for (float& d : nearestKind) d = 1e9f;
        for (const world::Enemy& e : enemies_.enemies()) {
            const int k = static_cast<int>(e.kind);
            ++perKind[k];
            const float d = std::hypot(e.x - spawnX_, e.z - spawnZ_);
            if (d < nearestKind[k]) {
                nearestKind[k] = d;
                closest[k] = e;
            }
        }
        TraceLog(LOG_INFO, "ENEMIES: %d in all (%d skeletons, %d wolves, %d spiders), %d within 1.5 km of the spawn",
                 static_cast<int>(enemies_.enemies().size()), perKind[0] + perKind[1] + perKind[2], perKind[3], perKind[4], near);
        for (int k = world::kSkeletonKinds; k < world::kEnemyKinds; ++k) {
            if (nearestKind[k] < 1e8f) {
                TraceLog(LOG_INFO, "ENEMIES: nearest %s at %.1f,%.1f", world::EnemyCamps::info(static_cast<world::EnemyKind>(k)).name,
                         static_cast<double>(closest[k].x), static_cast<double>(closest[k].z));
            }
        }
        float best = 1e9f;
        const world::Enemy* nearest = nullptr;
        for (const world::Enemy& e : enemies_.enemies()) {
            const float d = std::hypot(e.x - spawnX_, e.z - spawnZ_);
            if (d < best) {
                best = d;
                nearest = &e;
            }
        }
        if (nearest) TraceLog(LOG_INFO, "ENEMIES: nearest to spawn at %.1f,%.1f", static_cast<double>(nearest->x), static_cast<double>(nearest->z));
        // Repère pour les captures : le plus proche hors forêt (à découvert).
        best = 1e9f;
        nearest = nullptr;
        for (const world::Enemy& e : enemies_.enemies()) {
            const float d = std::hypot(e.x - spawnX_, e.z - spawnZ_);
            if (d < best && grid_->forestAt(e.x, e.z) < 0.05f) {
                best = d;
                nearest = &e;
            }
        }
        if (nearest) TraceLog(LOG_INFO, "ENEMIES: nearest in the open at %.1f,%.1f", static_cast<double>(nearest->x), static_cast<double>(nearest->z));
    }
    lights_ = render::placeLights(*grid_, materials_.fire, spawnX_, spawnZ_);
    // Carte : pas de petits feux de démonstration au pied des rochers (ceux de
    // l'île de test) : sans foyer ni bûches, ils flottaient au-dessus du sol.
    if (island.hasMap()) {
        lights_.erase(std::remove_if(lights_.begin(), lights_.end(),
                                     [](const render::LightSource& l) { return l.kind == render::LightSource::Kind::Candle; }),
                      lights_.end());
    }
    atmosphere_.build(materials_.fire, materials_.rain, atlas_);
    rainOn_ = materials_.rain.enabled;

    // Météo : tirage fixe en capture (images reproductibles), sinon au hasard.
    unsigned int weatherSeed = materials_.weather.seed;
    if (weatherSeed == 0) weatherSeed = captureMode_ ? 1U : static_cast<unsigned int>(std::time(nullptr));
    weather_.reset(materials_.weather, weatherSeed);
    world::WeatherKind forced{};
    if (!config_.weather.empty() && world::Weather::fromName(config_.weather, forced)) weather_.force(forced);
    TraceLog(LOG_INFO, "LIGHT: %d fires, rain %s", static_cast<int>(lights_.size()), rainOn_ ? "on" : "off");
    for (const render::LightSource& l : lights_) {
        if (l.kind == render::LightSource::Kind::Brazier) {
            TraceLog(LOG_INFO, "LIGHT: brazier at %.1f,%.1f", static_cast<double>(l.position.x), static_cast<double>(l.position.z));
        }
    }

    player_.wadeDistance = materials_.water.wadeDistance;
    water_.wadeDistance = materials_.water.wadeDistance;
    player_.sinkMax = materials_.water.sinkMax;
    // Repères pour cadrer les captures (--target x,z) : plus gros rocher et
    // arbre le plus proche, à moins de 40 m du départ.
    world::Prop biggest, tree, wood;
    float treeDistance = 1e9f, woodDistance = 1e9f;
    grid_->forEachNear(spawnX_, spawnZ_, 40.0f, [&](const world::Prop& p) {
        if (p.kind == world::PropKind::Rock && p.radius > biggest.radius) biggest = p;
        const float d = std::hypot(p.x - spawnX_, p.z - spawnZ_);
        if (p.kind == world::PropKind::Tree && d < treeDistance) {
            treeDistance = d;
            tree = p;
        }
        if ((p.kind == world::PropKind::Stump || p.kind == world::PropKind::Log) && d < woodDistance) {
            woodDistance = d;
            wood = p;
        }
    });
    if (woodDistance < 1e8f) {
        TraceLog(LOG_INFO, "WORLD: nearest %s at %.1f,%.1f", wood.kind == world::PropKind::Stump ? "stump" : "log",
                 static_cast<double>(wood.x), static_cast<double>(wood.z));
    }
    TraceLog(LOG_INFO, "WORLD: largest rock near spawn at %.1f,%.1f (radius %.2f m)", static_cast<double>(biggest.x),
             static_cast<double>(biggest.z), static_cast<double>(biggest.radius));
    if (treeDistance < 1e8f) {
        const size_t sp = static_cast<size_t>(tree.species);
        TraceLog(LOG_INFO, "WORLD: nearest tree at %.1f,%.1f (%.1f m high, %s)", static_cast<double>(tree.x),
                 static_cast<double>(tree.z), static_cast<double>(tree.height),
                 sp < materials_.trees.size() ? materials_.trees[sp].name.c_str() : "?");
    }
    // Lumières fixes : fenêtres, lanternes (dont un exemple loin des lieux).
    {
        int windows = 0, lanterns = 0;
        const world::LightPoint* wild = nullptr;
        for (const world::LightPoint& l : grid_->lights()) {
            if (l.kind == world::LightPoint::Kind::Window) {
                ++windows;
                continue;
            }
            ++lanterns;
            if (wild) continue;
            bool far = true;
            for (const world::Place& p : places_) far = far && std::hypot(p.x - l.x, p.z - l.z) > 400.0f;
            if (far) wild = &l;
        }
        TraceLog(LOG_INFO, "WORLD: %d lit windows, %d lanterns", windows, lanterns);
        if (wild) TraceLog(LOG_INFO, "WORLD: lantern in the wild at %.0f,%.0f", static_cast<double>(wild->x), static_cast<double>(wild->z));
    }
    // Lampadaires à moins de 80 m : le plus proche de chaque style (captures).
    {
        static const char* const kStyles[] = {"gallows", "pillar", "double", "torch", "brazier"};
        float best[5] = {1e9f, 1e9f, 1e9f, 1e9f, 1e9f};
        world::Prop found[5];
        grid_->forEachNear(spawnX_, spawnZ_, 80.0f, [&](const world::Prop& p) {
            if (p.kind != world::PropKind::Lamp || p.species > 4) return;
            const float d = std::hypot(p.x - spawnX_, p.z - spawnZ_);
            if (d < best[p.species]) {
                best[p.species] = d;
                found[p.species] = p;
            }
        });
        for (int i = 0; i < 5; ++i) {
            if (best[i] < 1e8f) {
                TraceLog(LOG_INFO, "WORLD: %s lamp at %.1f,%.1f", kStyles[i], static_cast<double>(found[i].x),
                         static_cast<double>(found[i].z));
            }
        }
    }
    // Maisons à moins de 60 m (cadrage des captures).
    int houses = 0;
    grid_->forEachNear(spawnX_, spawnZ_, 60.0f, [&](const world::Prop& p) {
        if (p.kind != world::PropKind::Building || std::hypot(p.x - spawnX_, p.z - spawnZ_) > 60.0f) return;
        if (++houses <= 12) {
            static const char* const kTypes[] = {"cottage", "townhouse", "longhouse", "tower"};
            TraceLog(LOG_INFO, "WORLD: %s at %.1f,%.1f (%.1f x %.1f m)", kTypes[static_cast<int>(p.building)],
                     static_cast<double>(p.x), static_cast<double>(p.z), static_cast<double>(2.0f * p.halfX),
                     static_cast<double>(2.0f * p.halfZ));
        }
    });
    // Forêt la plus dense à moins de 60 m (case de 8 m qui a le plus d'arbres).
    std::unordered_map<std::uint64_t, int> treesPerCell;
    std::uint64_t bestCell = 0;
    int bestCount = 0;
    grid_->forEachNear(spawnX_, spawnZ_, 60.0f, [&](const world::Prop& p) {
        if (p.kind != world::PropKind::Tree) return;
        const auto cx = static_cast<std::uint32_t>(static_cast<int>(std::floor(p.x / 8.0f)));
        const auto cz = static_cast<std::uint32_t>(static_cast<int>(std::floor(p.z / 8.0f)));
        const std::uint64_t k = (static_cast<std::uint64_t>(cx) << 32) | cz;
        if (++treesPerCell[k] > bestCount) {
            bestCount = treesPerCell[k];
            bestCell = k;
        }
    });
    if (bestCount > 0) {
        const float fx = (static_cast<float>(static_cast<std::int32_t>(bestCell >> 32)) + 0.5f) * 8.0f;
        const float fz = (static_cast<float>(static_cast<std::int32_t>(bestCell & 0xffffffffU)) + 0.5f) * 8.0f;
        TraceLog(LOG_INFO, "WORLD: forest at %.1f,%.1f (%d trees in 8 m)", static_cast<double>(fx),
                 static_cast<double>(fz), bestCount);
    }
    const world::Bounds worldBounds = island.bounds();
    TraceLog(LOG_INFO, "WORLD: %s %.1f x %.1f km, %d landmarks, %.0f ms", island.hasMap() ? "map" : "test island",
             static_cast<double>((worldBounds.x1 - worldBounds.x0) / 1000.0f),
             static_cast<double>((worldBounds.z1 - worldBounds.z0) / 1000.0f),
             static_cast<int>(grid_->landmarks().size()), (GetTime() - start) * 1000.0);
}
void App::unloadScene() {
    menu_.unload();
    inventoryScreen_.unload();
    hud_.unload();
    inventoryPass_.unload();
    for (render::AnimalModel& m : horseModels_) m.unload();
    for (auto& pass : horsePasses_) pass->unload();
    horsePasses_.clear();
    for (render::CharacterModel& m : enemyModels_) m.unload();
    for (render::AnimalModel& m : beastModels_) m.unload();
    for (auto& pass : enemyPasses_) pass->unload();
    enemyPasses_.clear();
    for (render::CharacterModel& m : merchantModels_) m.unload();
    for (auto& pass : merchantPasses_) pass->unload();
    merchantPasses_.clear();
    for (render::CharacterModel& m : villagerModels_) m.unload();
    for (auto& pass : villagerPasses_) pass->unload();
    villagerPasses_.clear();
    tradeScreen_.unload();
    {
        std::string counts;
        for (int i = 0; i < static_cast<int>(Sfx::Count); ++i) {
            counts += std::string(" ") + Audio::name(static_cast<Sfx>(i)) + " " + std::to_string(audio_.plays(static_cast<Sfx>(i)));
        }
        std::string levels;
        for (int i = 0; i < static_cast<int>(Ambience::Count); ++i) {
            levels += std::string(" ") + Audio::name(static_cast<Ambience>(i)) + " " + TextFormat("%.2f", audio_.ambienceLevel(static_cast<Ambience>(i)));
        }
        TraceLog(LOG_INFO, "AUDIO: played%s ; ambience%s", counts.c_str(), levels.c_str());
    }
    audio_.unload();
    worldMap_.unload();
    if (overviewTexture_.id != 0) UnloadTexture(overviewTexture_);
    overviewTexture_ = Texture2D{};
    atmosphere_.unload();
    stone_.unload();
    ascii_.unload();
    stoneText_.unload();
    shadows_.unload();
    terrainMap_.unload();
    hero_.unload();
    water_.unload();
    chunks_.unload();
    if (treeFillShader_.id != 0) UnloadShader(treeFillShader_);
    treeFillShader_ = Shader{};
    lightMap_.unload();
    pickupRenderer_.unload();
    glyphRenderer_.unload();
    atlas_.unload();
}

void App::update(float dt) {
    audio_.update(dt);   // fondus et boucles d'ambiance, même en pause ou sur l'écran titre
    // Durée d'image lissée (moyenne glissante). Les images de plus de 250 ms
    // (chargement, fenêtre déplacée) sont ignorées.
    const float ms = GetFrameTime() * 1000.0f;
    if (ms < 250.0f) frameMs_ = (frameMs_ == 0.0f) ? ms : frameMs_ + (ms - frameMs_) * 0.05f;

    // F11 ou Alt+Entrée : plein écran (sans bordure) ou fenêtre, partout
    // (écran titre, menus, jeu) ; gardé dans les réglages.
    const bool alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
    if (IsKeyPressed(KEY_F11) || (alt && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)))) {
        settings_.fullscreen = !settings_.fullscreen;
        applySettings();
        saveSettings();
    }

    // Menu (Échap) : le jeu est en pause, le temps ne passe pas. Échap sur la
    // grande carte la ferme d'abord.
    if (menu_.isOpen()) {
        // Écran titre : le monde vit derrière (vent, eau, chevalier au repos)
        // et la caméra glisse lentement autour de lui.
        if (menu_.onTitle()) {
            audio_.setMood(Mood::Title);
            time_ += dt;
            titleTime_ += dt;
            hero_.update(dt, 0.0f, world::Player::kWalkSpeed, world::Player::kRunSpeed, false, 0.0f, 10.0f);
            const float ground = island_->heightAt(player_.x(), player_.z()) + 0.8f;
            // Le chevalier en bas à gauche, hors du cadre du menu.
            cameraRig_.setTarget(Vector3{player_.x() + 8.6f + 0.6f * std::sin(0.05f * titleTime_), ground,
                                         player_.z() - 3.4f + 0.5f * std::sin(0.037f * titleTime_ + 1.0f)});
        }
        const bool fromTitle = !gameStarted_;
        switch (menu_.update(settings_)) {
            case GameMenu::Command::OpenMap: openBigMap(); break;
            case GameMenu::Command::OpenInventory: openInventory(); break;
            case GameMenu::Command::Quit: quitRequested_ = true; break;
            case GameMenu::Command::SaveGame: menu_.saveDone(saveGame(menu_.commandSlot())); break;
            case GameMenu::Command::NewGame:
                // La carte est telle qu'au lancement : on y entre.
                gameStarted_ = true;
                lastAutosave_ = time_;
                TraceLog(LOG_INFO, "TITLE: new game");
                break;
            case GameMenu::Command::Continue:
            case GameMenu::Command::LoadGame:
                if (loadGame(menu_.commandSlot())) {
                    gameStarted_ = true;
                    lastAutosave_ = time_;
                } else {
                    if (fromTitle) menu_.openTitle();
                    else menu_.open(GameMenu::Page::Load);
                    menu_.notice("Cette partie n'a pas pu être chargée.");
                }
                break;
            case GameMenu::Command::SettingsChanged:
                applySettings();
                saveSettings();
                break;
            default: break;
        }
        return;
    }
    // Commerce : le jeu est en pause.
    if (tradeScreen_.isOpen()) {
        if (trading_ < 0 || static_cast<size_t>(trading_) >= merchants_.all().size()) {
            tradeScreen_.close();
            trading_ = -1;
            return;
        }
        if (tradeScreen_.update(inventory_, items_, merchants_.all()[static_cast<size_t>(trading_)], items_.merchant.sellRate, settings_.controls,
                                dt) == TradeScreen::Command::Close) {
            trading_ = -1;
            audio_.play(Sfx::UiClose, 0.55f);
        }
        return;
    }
    // Inventaire : le jeu est en pause, le chevalier reste animé (aperçu).
    if (inventoryScreen_.isOpen()) {
        const InventoryScreen::Command command = inventoryScreen_.update(inventory_, items_, settings_.controls, dt);
        if (command == InventoryScreen::Command::Changed) applyEquipment();
        if (command == InventoryScreen::Command::Close) audio_.play(Sfx::UiClose, 0.55f);
        hero_.update(dt, 0.0f, world::Player::kWalkSpeed, world::Player::kRunSpeed, false, 0.0f, 10.0f);
        return;
    }
    if (settings_.controls.pressed(Action::Inventory) && !showOverview_ && !playerDead_) {
        openInventory();
        return;
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (showOverview_) showOverview_ = false;
        else menu_.open();
        audio_.play(Sfx::UiOpen, 0.45f);
        return;
    }
    time_ += dt;

    if (IsKeyPressed(KEY_V)) {
        // La VSync cale les images sur le rafraîchissement de l'écran ;
        // sans elle, on voit le vrai coût d'une image.
        if (IsWindowState(FLAG_VSYNC_HINT)) ClearWindowState(FLAG_VSYNC_HINT);
        else SetWindowState(FLAG_VSYNC_HINT);
        settings_.vsync = IsWindowState(FLAG_VSYNC_HINT);
    }
    if (IsKeyPressed(KEY_F2)) showAtlas_ = !showAtlas_;
    // Bascule bords nets / adoucis (seulement si la fenêtre a le MSAA).
    if (IsKeyPressed(KEY_F3) && msaaActive_) setSoftEdges(!glyphRenderer_.softEdges);
    if (IsKeyPressed(KEY_F4)) cameraRig_.follow = !cameraRig_.follow;
    if (IsKeyPressed(KEY_R)) rainOn_ = !rainOn_;
    if (IsKeyPressed(KEY_T)) weather_.skip();
    // Carte (touche M en AZERTY par défaut), mini-carte : touches assignables.
    const Controls& keys = settings_.controls;
    if (keys.pressed(Action::Map)) {
        if (showOverview_) showOverview_ = false;
        else openBigMap();
    }
    if (keys.pressed(Action::Minimap)) showMinimap_ = !showMinimap_;
    const bool mapOpen = showOverview_ || config_.overview;
    if (mapOpen) updateMapInput();

    // Météo : vent dans l'herbe, chute et dérive de la pluie (cumulées).
    weather_.update(dt * config_.weatherSpeed);
    const world::WeatherParams& w = weather_.params();
    const Vector2 windDir = Vector2Normalize(glyphRenderer_.windDirection);
    glyphRenderer_.windStrength = kBaseWind * w.wind;
    glyphRenderer_.windOffset = Vector2Add(glyphRenderer_.windOffset, Vector2Scale(windDir, 3.5f * w.gust * dt));
    const float fall = materials_.rain.speed * w.rainSpeed * dt;
    rainSlant_ = Vector2Scale(windDir, materials_.rain.wind * w.wind);
    rainTravel_ += fall;
    rainDrift_ = Vector2Add(rainDrift_, Vector2Scale(rainSlant_, fall));
    // Nappes de brouillard : dérivent lentement avec le vent.
    fogDrift_ = Vector2Add(fogDrift_, Vector2Scale(windDir, 0.35f * w.wind * dt));
    if (keys.pressed(Action::Lantern)) lanternOn_ = !lanternOn_;
    if (IsKeyPressed(KEY_F5)) rebuildWorld();   // relit assets/data/materials.ini

    // Joueur : le clavier ne le pilote qu'en mode suivi (en mode libre, les
    // mêmes touches déplacent la caméra).
    world::MoveIntent intent;
    if (config_.autopilot) intent = config_.autopilotWater ? autopilotWaterIntent(time_, dt) : autopilotIntent(time_, dt);
    else if (cameraRig_.follow && !mapOpen) intent = readMoveIntent(keys);   // carte ouverte : on ne bouge pas
    if (vitals_.exhausted) intent.run = false;   // essoufflé : plus de course
    if (playerDead_) intent = world::MoveIntent{};   // mort : plus rien ne bouge
    if (!mapOpen && !playerDead_) useQuickSlots();
    // Barque : Interagir pour monter (à côté d'une barque) ou descendre ;
    // dans la barque, les touches de déplacement la mènent.
    bool scriptedPress = false;
    for (const float at : config_.interactAt) scriptedPress = scriptedPress || (time_ >= at && time_ - dt < at);
    if ((keys.pressed(Action::Interact) || scriptedPress) && !mapOpen && !playerDead_) interact();
    // Attaquer : un coup d'arme (ou de poing) ; pendant le coup, on avance à
    // peine et on ne court ni ne saute.
    bool scriptedAttack = false;
    for (const float at : config_.attackAt) scriptedAttack = scriptedAttack || (time_ >= at && time_ - dt < at);
    if ((keys.pressed(Action::Attack) || scriptedAttack) && !mapOpen && !playerDead_) startAttack();
    if (hero_.attacking()) {
        intent.x *= 0.3f;
        intent.z *= 0.3f;
        intent.run = intent.jump = false;
    }
    // Appeler son cheval : il vient (de loin, il arrive hors de vue).
    if (keys.pressed(Action::CallHorse) && myHorse_ >= 0 && riddenHorse_ < 0 && !mapOpen && !playerDead_) {
        herds_.call(myHorse_, player_.x(), player_.z(), *island_);
    }
    if (boardedBoat_ >= 0) {
        updateBoating(intent, dt);
    } else if (riddenHorse_ >= 0) {
        updateRiding(intent, dt);
    } else {
        player_.update(intent, dt, *island_, *grid_);
        hero_.update(dt, player_.speed(), world::Player::kWalkSpeed, world::Player::kRunSpeed, player_.airborne(),
                     player_.airTime(), player_.timeSinceLanding(), player_.swimming() || config_.swimPose);
        if (hero_.hitNow()) meleeHit();
    }
    boats_.drift(dt, boardedBoat_, *island_);
    // Apprivoisement en cours : la jauge redescend ; trop loin, on abandonne.
    if (tamingHorse_ >= 0) {
        world::Horse& h = herds_.horses()[static_cast<size_t>(tamingHorse_)];
        tameProgress_ -= kTameDecay * dt;
        if (tameProgress_ <= 0.0f || std::hypot(h.x - player_.x(), h.z - player_.z()) > kMountReach + 2.0f || riddenHorse_ >= 0) {
            tameProgress_ = 0.0f;
            tamingHorse_ = -1;
        }
    }
    for (size_t i = 0; i < herds_.horses().size(); ++i) herds_.horses()[i].beingTamed = static_cast<int>(i) == tamingHorse_;
    herds_.update(dt, *island_, grid_.get(), player_.x(), player_.z(), player_.speed(), riddenHorse_, 150.0f);
    // Squelettes : ils poursuivent le joueur à pied ou à cheval (pas dans
    // l'eau, ni en barque, ni mort) ; leurs coups le blessent.
    strikes_.clear();
    const bool targetable = !playerDead_ && boardedBoat_ < 0 && !player_.swimming();
    enemies_.update(dt, time_, *island_, grid_.get(), player_.x(), player_.z(), targetable, 120.0f, strikes_);
    // Habitants : ennemis debout près du joueur (les gardes les combattent,
    // les autres s'enfuient) ; les coups des gardes blessent l'ennemi.
    threats_.clear();
    {
        const auto& list = enemies_.enemies();
        for (size_t i = 0; i < list.size(); ++i) {
            const world::Enemy& e = list[i];
            if (e.alive() && std::fabs(e.x - player_.x()) < 140.0f && std::fabs(e.z - player_.z()) < 140.0f) threats_.push_back(world::Threat{e.x, e.z, static_cast<int>(i)});
        }
    }
    guardStrikes_.clear();
    villagers_.update(dt, *island_, grid_.get(), player_.x(), player_.z(), 120.0f, threats_, guardStrikes_);
    for (const world::GuardStrike& g : guardStrikes_) {
        const world::Enemy& e = enemies_.enemies()[static_cast<size_t>(g.enemy)];
        if (!e.alive()) continue;
        audio_.playAt(world::isBeast(e.kind) ? Sfx::HitFlesh : Sfx::HitBone, e.x, e.z, 0.8f);
        const bool killed = enemies_.hurt(g.enemy, g.damage, g.fromX, g.fromZ, time_);
        if (killed) dropLoot(e);   // le butin est pour le joueur
        TraceLog(LOG_INFO, "GUARD: %s hit for %d (%d left)%s", world::EnemyCamps::info(e.kind).name, g.damage, e.health, killed ? ", killed" : "");
    }
    for (const world::EnemyStrike& s : strikes_) {
        if (playerDead_) continue;
        // Le coup : morsure (loup, araignée) ou lame (squelette).
        const world::EnemyKind kind = enemies_.enemies()[static_cast<size_t>(s.enemy)].kind;
        audio_.playAt(kind == world::EnemyKind::Wolf ? Sfx::WolfBite : kind == world::EnemyKind::Spider ? Sfx::SpiderBite : Sfx::HitFlesh,
                      s.fromX, s.fromZ, 0.9f);
        takeHit(s);
    }
    updatePoison(dt);
    // Ramassage : sacs qui disparaissent, herbe qui repousse ; ce qui est à portée.
    pickups_.update(time_);
    pickupHere_ = (boardedBoat_ < 0 && riddenHorse_ < 0 && !playerDead_) ? pickups_.nearest(player_.x(), player_.z(), kPickupReach) : -1;
    merchantHere_ = (boardedBoat_ < 0 && riddenHorse_ < 0 && !playerDead_) ? merchants_.nearest(player_.x(), player_.z(), kTalkReach) : -1;
    // Habitant à portée de voix ; la bulle s'efface (ou dès qu'on s'éloigne de 8 m).
    villagerHere_ = -1;
    if (boardedBoat_ < 0 && riddenHorse_ < 0 && !playerDead_) {
        float best = kTalkReach;
        for (size_t i = 0; i < villagers_.all().size(); ++i) {
            const world::Villager& v = villagers_.all()[i];
            const float d = std::hypot(v.x - player_.x(), v.z - player_.z());
            if (d < best) {
                best = d;
                villagerHere_ = static_cast<int>(i);
            }
        }
    }
    if (speaker_ >= 0) {
        speechTime_ -= dt;
        const world::Villager& v = villagers_.all()[static_cast<size_t>(speaker_)];
        if (speechTime_ <= 0.0f || std::hypot(v.x - player_.x(), v.z - player_.z()) > 8.0f) speaker_ = -1;
    }
    if (playerDead_) {
        deathTime_ += dt;
        if (deathTime_ >= kRespawnDelay) respawnPlayer();
    }
    // Le joueur à pied ne traverse pas un squelette debout.
    if (boardedBoat_ < 0 && riddenHorse_ < 0) {
        for (const world::Enemy& e : enemies_.enemies()) {
            if (!e.alive()) continue;
            const float dx = player_.x() - e.x, dz = player_.z() - e.z, d = std::hypot(dx, dz);
            const float minD = world::EnemyCamps::info(e.kind).radius + world::Player::kRadius;
            if (d < minD && d > 1e-4f) player_.nudge(dx / d * (minD - d), dz / d * (minD - d));
        }
        for (const world::Villager& v : villagers_.all()) {   // ni un habitant
            if (std::fabs(v.x - player_.x()) > 2.0f || std::fabs(v.z - player_.z()) > 2.0f) continue;
            const float dx = player_.x() - v.x, dz = player_.z() - v.z, d = std::hypot(dx, dz);
            const float minD = world::Villagers::kRadius + world::Player::kRadius;
            if (d < minD && d > 1e-4f) player_.nudge(dx / d * (minD - d), dz / d * (minD - d));
        }
        for (const world::Merchant& m : merchants_.all()) {   // ni un marchand
            const float dx = player_.x() - m.x, dz = player_.z() - m.z, d = std::hypot(dx, dz);
            const float minD = world::Merchants::kRadius + world::Player::kRadius;
            if (d < minD && d > 1e-4f) player_.nudge(dx / d * (minD - d), dz / d * (minD - d));
        }
    }
    updateVitals(intent, dt);
    updateSound(dt);
    updatePlace();
    updateGrassPushers(dt);
    updateWaterRings(dt);

    // Exploration : un disque autour du joueur ([map] reveal_radius) ;
    // sauvegardée avec la partie.
    if (!exploration_.empty()) {
        exploration_.reveal(player_.x(), player_.z(), materials_.map.revealRadius);
        worldMap_.updateExploration(exploration_, time_);
    }
    // Sauvegarde automatique toutes les 5 min de jeu (et en quittant), pas en
    // plein combat ni la vie basse (on ne reprendrait pas au bord de la mort).
    playTime_ += dt;
    if (savesEnabled_ && time_ - lastAutosave_ >= kAutosaveSeconds && !inDanger()) saveGame(0);

    if (!mapOpen) {   // carte ouverte : la molette zoome la carte
        const Vector2 move{(keys.down(Action::Right) ? 1.0f : 0.0f) - (keys.down(Action::Left) ? 1.0f : 0.0f),
                           (keys.down(Action::Back) ? 1.0f : 0.0f) - (keys.down(Action::Forward) ? 1.0f : 0.0f)};
        cameraRig_.update(dt, keys.wheel(), move);
    }
    if (cameraRig_.follow) {
        // La caméra vise le buste (0,8 m) et non les pieds : personnage centré.
        // Hauteur visée : le sol sous le joueur (relief), + 0,8 m (le buste),
        // + 40 % de la hauteur d'un saut (la caméra suit un peu le saut).
        // À la nage : la surface de l'eau (le fond peut être bien plus bas).
        const float level = island_->waterLevelAt(player_.x(), player_.z());
        const float ground = player_.swimming() ? level - player_.swimDepth
                             : boardedBoat_ >= 0 ? level
                                                 : island_->heightAt(player_.x(), player_.z());
        const float jump = std::max(player_.y() - ground, 0.0f);
        cameraRig_.followTarget(Vector3{player_.x(), ground + 0.8f + 0.4f * jump, player_.z()},
                                Vector3{player_.velocityX(), 0.0f, player_.velocityZ()}, dt);
    }
}

void App::updateGrassPushers(float dt) {
    constexpr float kTrailInterval = 0.12f;   // s entre deux points de traînée
    constexpr float kRecovery = 0.7f;         // s : temps caractéristique de redressement
    constexpr float kRadius = 0.55f;          // m : rayon d'écartement autour des pieds
    constexpr float kStrength = 1.6f;         // force au centre (fraction de la taille d'un brin)

    // En l'air, les pieds ne touchent plus l'herbe (au-delà de 15 cm au-dessus
    // du sol : hauteur mesurée depuis le sol, pas depuis 0 : sur le relief de
    // la carte, l'herbe ne bougeait plus). À la nage et en barque : rien. À
    // cheval : le cheval écarte l'herbe, plus largement.
    float above = 0.0f;
    if (player_.airborne()) above = player_.y() - (island_->heightAt(player_.x(), player_.z()) - player_.sink(*island_));
    float contact = 1.0f - std::clamp((above - 0.05f) / 0.1f, 0.0f, 1.0f);
    if (boardedBoat_ >= 0 || player_.swimming()) contact = 0.0f;
    const float radius = riddenHorse_ >= 0 ? 1.0f : kRadius;

    // Atterrissage : l'herbe est aplatie plus fort et plus large, d'autant
    // plus qu'on tombe vite.
    if (player_.events().landed) {
        const float impact = std::clamp(player_.events().landingSpeed / world::Player::kJumpSpeed, 0.3f, 1.5f);
        trail_[static_cast<size_t>(trailHead_)] =
            TrailPoint{player_.x(), player_.z(), time_, kStrength * (1.0f + 0.8f * impact), radius * (1.4f + 0.6f * impact)};
        trailHead_ = (trailHead_ + 1) % static_cast<int>(trail_.size());
        trailTimer_ = 0.0f;
    }

    trailTimer_ += dt;
    if (trailTimer_ >= kTrailInterval && contact > 0.5f) {
        trailTimer_ = 0.0f;
        trail_[static_cast<size_t>(trailHead_)] = TrailPoint{player_.x(), player_.z(), time_, kStrength, radius * 0.9f};
        trailHead_ = (trailHead_ + 1) % static_cast<int>(trail_.size());
    }

    // Pousseur 0 : le joueur. Les suivants : sa traînée, dont la force
    // décroît avec l'âge (exp(-âge / kRecovery)) : l'herbe se redresse.
    auto& pushers = glyphRenderer_.pushers;
    pushers[0] = Vector4{player_.x(), player_.z(), radius, kStrength * contact};
    for (size_t i = 0; i < trail_.size(); ++i) {
        const float age = time_ - trail_[i].time;
        const float strength = trail_[i].strength * std::exp(-age / kRecovery);
        pushers[i + 1] = Vector4{trail_[i].x, trail_[i].z, trail_[i].radius, strength > 0.02f ? strength : 0.0f};
    }
}


void App::toggleBoat() {
    if (boardedBoat_ >= 0) {
        // Descendre : sur la rive la plus proche, sinon à l'eau à côté.
        const world::Boat& b = boats_.boats()[static_cast<size_t>(boardedBoat_)];
        float x = b.x, z = b.z;
        boats_.landingSpot(b, *island_, player_.wadeDistance, x, z);
        boardedBoat_ = -1;
        player_.carry(x, std::max(island_->heightAt(x, z), island_->waterLevelAt(x, z) - player_.swimDepth), z,
                      player_.facing(), 0.0f, 0.0f);
        return;
    }
    if (player_.airborne()) return;
    const int n = boats_.nearest(player_.x(), player_.z(), kBoardReach);
    if (n < 0) return;
    boardedBoat_ = n;
    lastStroke_ = boats_.boats()[static_cast<size_t>(n)].strokePhase;
}

void App::updateBoating(const world::MoveIntent& intent, float dt) {
    boats_.steer(boardedBoat_, intent, dt, *island_);
    const world::Boat& b = boats_.boats()[static_cast<size_t>(boardedBoat_)];
    // Assis sur le banc du milieu, face à la poupe (on rame dos à la route).
    const float fx = std::sin(b.heading), fz = std::cos(b.heading);
    const float level = island_->waterLevelAt(b.x, b.z);
    player_.carry(b.x + fx * render::BoatRenderer::kSeatZ, level - 0.1f + render::BoatRenderer::kFloorY,
                  b.z + fz * render::BoatRenderer::kSeatZ, b.heading + PI, fx * b.speed, fz * b.speed);
    hero_.updateSeated(dt, b.strokePhase, b.effort);

    // Remous : sillage à la poupe, et les pales qui entrent dans l'eau au
    // début de chaque coup de rame.
    wakeTimer_ += dt;
    if (std::fabs(b.speed) > 0.4f && wakeTimer_ > 0.35f) {
        wakeTimer_ = 0.0f;
        addWaterRing(b.x - fx * 1.9f, b.z - fz * 1.9f, time_, 0.6f + 0.25f * std::fabs(b.speed));
    }
    if (std::floor(b.strokePhase) > std::floor(lastStroke_)) {
        for (float side : {-1.0f, 1.0f}) {
            addWaterRing(b.x + fz * side * 2.1f + fx * 0.6f, b.z - fx * side * 2.1f + fz * 0.6f, time_, 1.0f);
        }
    }
    lastStroke_ = b.strokePhase;
}

// Hauteur du bassin du personnage assis au-dessus de ses pieds (pose
// Sit_Chair) : posé sur le dos du cheval, ses pieds sont d'autant plus bas.
constexpr float kRiderSeat = 0.42f;
constexpr float kSaddleForward = 0.3f;

void App::interact() {
    // À pied, à portée de main : ramasser passe avant le reste.
    if (pickupHere_ >= 0 && boardedBoat_ < 0 && riddenHorse_ < 0) {
        pickUp(pickupHere_);
        pickupHere_ = -1;
        return;
    }
    if (merchantHere_ >= 0 && boardedBoat_ < 0 && riddenHorse_ < 0) {
        openTrade(merchantHere_);
        return;
    }
    if (villagerHere_ >= 0 && boardedBoat_ < 0 && riddenHorse_ < 0) {
        talkTo(villagerHere_);
        return;
    }
    if (boardedBoat_ >= 0) {
        toggleBoat();
        return;
    }
    if (riddenHorse_ >= 0) {
        // Descendre : à gauche du cheval, sinon à droite, sinon derrière.
        world::Horse& h = herds_.horses()[static_cast<size_t>(riddenHorse_)];
        const float fx = std::sin(h.heading), fz = std::cos(h.heading);
        const float spots[3][2] = {{fz * 1.1f, -fx * 1.1f}, {-fz * 1.1f, fx * 1.1f}, {-fx * 1.8f, -fz * 1.8f}};
        float x = h.x + spots[0][0], z = h.z + spots[0][1];
        for (const auto& s : spots) {
            const float sx = h.x + s[0], sz = h.z + s[1];
            if (island_->coastDistance(sx, sz) <= player_.wadeDistance && island_->slopeAt(sx, sz) <= world::kMaxWalkSlope) {
                x = sx;
                z = sz;
                break;
            }
        }
        h.mode = world::Horse::Mode::Rest;
        h.timer = 8.0f;
        h.speed = 0.0f;
        riddenHorse_ = -1;
        player_.carry(x, island_->heightAt(x, z), z, h.heading, 0.0f, 0.0f);
        return;
    }
    if (player_.airborne() || player_.swimming()) return;
    // Un cheval calme à portée : apprivoisé, on monte ; sauvage, chaque appui
    // l'apprivoise un peu (il faut marteler la touche : la jauge redescend
    // si l'on s'arrête) ; sinon une barque.
    const int horse = herds_.nearest(player_.x(), player_.z(), kMountReach);
    if (horse >= 0 && herds_.horses()[static_cast<size_t>(horse)].mode != world::Horse::Mode::Flee) {
        world::Horse& h = herds_.horses()[static_cast<size_t>(horse)];
        if (!h.tamed) {
            if (tamingHorse_ != horse) tameProgress_ = 0.0f;
            tamingHorse_ = horse;
            tameProgress_ += kTameStep;
            if (tameProgress_ < 1.0f) return;
            h.tamed = true;
            tamingHorse_ = -1;
            tameProgress_ = 0.0f;
        }
        h.speed = 0.0f;
        riddenHorse_ = myHorse_ = horse;
        return;
    }
    toggleBoat();
}

Vector3 App::horseFeet(const world::Horse& h) const {
    // Sur la terre : le sol ; dans l'eau où il a pied : un peu sous la surface.
    float y = island_->heightAt(h.x, h.z);
    if (island_->coastDistance(h.x, h.z) > 0.0f) y = std::max(y, island_->waterLevelAt(h.x, h.z) - 0.45f);
    return Vector3{h.x, y, h.z};
}

void App::poseHorse(const world::Horse& h) {
    render::AnimalModel& model = horseModels_[static_cast<size_t>(h.coat) % horseModels_.size()];
    const world::HorseSettings& s = herds_.settings();
    const float stride = h.stride / std::max(model.strideLength(h.speed, s.walkSpeed, s.gallopSpeed), 0.1f);
    const render::AnimalModel::Rest rest = h.mode == world::Horse::Mode::Graze ? render::AnimalModel::Rest::Graze
                                           : (h.seed & 1U) != 0U                ? render::AnimalModel::Rest::HeadLow
                                                                                : render::AnimalModel::Rest::Stand;
    model.pose(h.speed, s.walkSpeed, s.gallopSpeed, rest, h.restTime, stride);
}

void App::updateRiding(const world::MoveIntent& intent, float dt) {
    herds_.ride(riddenHorse_, intent, dt, *island_, grid_.get(), player_.wadeDistance);
    const world::Horse& h = herds_.horses()[static_cast<size_t>(riddenHorse_)];
    const render::AnimalModel& model = horseModels_[static_cast<size_t>(h.coat) % horseModels_.size()];
    const world::HorseSettings& s = herds_.settings();
    // Le cavalier suit le dos : il monte et descend avec les foulées.
    const float cycle = h.stride / std::max(model.strideLength(h.speed, s.walkSpeed, s.gallopSpeed), 0.1f);
    const float bounce = 0.05f * std::sin(cycle * 4.0f * PI) * std::clamp(h.speed / s.trotSpeed, 0.0f, 1.0f);
    const Vector3 feet = horseFeet(h);
    // La selle est un peu en avant du milieu (la boîte du modèle va de la
    // queue au museau) : kSaddleForward m vers l'encolure.
    const float fx = std::sin(h.heading), fz = std::cos(h.heading);
    player_.carry(h.x + fx * kSaddleForward, feet.y + model.saddleHeight() - kRiderSeat + bounce, h.z + fz * kSaddleForward, h.heading,
                  fx * h.speed, fz * h.speed);
    hero_.updateRiding(dt);
}

// --- Inventaire ----------------------------------------------------------------

void App::openInventory() {
    menu_.close();
    showOverview_ = false;
    inventoryScreen_.open();
    audio_.play(Sfx::UiOpen, 0.55f);
}

void App::loadEquipmentModels(const std::string& folder) {
    // Pièces prêtées par d'autres personnages KayKit (même squelette), puis
    // objets tenus en main.
    for (const std::string& file : items_.lookFiles) hero_.addPieces(folder + file + ".glb");
    for (int i = 0; i < items_.size(); ++i) {
        const core::ItemDef& it = items_[i];
        if (!it.model.empty()) hero_.loadProp(it.id, folder + "items/" + it.model + ".gltf");
    }
}

void App::applyEquipment() {
    if (items_.size() == 0) return;   // pas d'objets : le chevalier reste tel quel
    // Toutes les pièces que l'équipement gère sont cachées, puis on montre
    // celles de chaque objet porté, ou celles de la case vide (torse nu...).
    // Les autres maillages (la tête) restent toujours visibles.
    auto show = [&](const std::vector<std::string>& pieces, bool visible) {
        for (const std::string& name : pieces) hero_.setMeshVisible(hero_.findMesh(name), visible);
    };
    for (int i = 0; i < items_.size(); ++i) show(items_[i].look, false);
    for (const auto& bare : items_.bareLook) show(bare.second, false);
    for (int s = 0; s < core::Inventory::kSlotCount; ++s) {
        const core::ItemStack& st = inventory_.slots[static_cast<size_t>(s)];
        if (!st.empty()) {
            show(items_[st.item].look, true);
            continue;
        }
        for (const auto& bare : items_.bareLook) {
            if (static_cast<int>(bare.first) == s) show(bare.second, true);
        }
    }
    // En main : arme (droite), bouclier (gauche).
    auto held = [&](core::Slot slot) {
        const core::ItemStack& st = inventory_.slots[static_cast<size_t>(slot)];
        return st.empty() ? std::string{} : items_[st.item].id;
    };
    hero_.hold(0, held(core::Slot::MainHand));
    hero_.hold(1, held(core::Slot::OffHand));
}

// --- Parties sauvegardées -------------------------------------------------------

bool App::saveGame(int slot) {
    if (!island_ || !island_->hasMap() || playerDead_) return false;
    SaveGame s;
    s.map = mapName_;
    s.date = static_cast<long long>(std::time(nullptr));
    s.playTime = playTime_;
    if (currentPlace_ >= 0 && static_cast<size_t>(currentPlace_) < places_.size()) s.place = places_[static_cast<size_t>(currentPlace_)].name;
    s.x = player_.x();
    s.z = player_.z();
    s.facing = player_.facing();
    s.health = vitals_.health;
    s.mana = vitals_.mana;
    s.stamina = vitals_.stamina;
    auto entry = [&](const ItemStack& st) {
        return st.empty() ? std::pair<std::string, int>{} : std::pair<std::string, int>{items_[st.item].id, st.count};
    };
    s.gold = inventory_.gold;
    for (const ItemStack& st : inventory_.bag) s.bag.push_back(entry(st));
    for (const ItemStack& st : inventory_.slots) s.slots.push_back(entry(st));
    if (myHorse_ >= 0 && static_cast<size_t>(myHorse_) < herds_.horses().size()) {
        const world::Horse& h = herds_.horses()[static_cast<size_t>(myHorse_)];
        s.horse = myHorse_;
        s.horseX = h.x;
        s.horseZ = h.z;
        s.horseHeading = h.heading;
        s.riding = riddenHorse_ == myHorse_;
    }
    if (boardedBoat_ >= 0) {
        const world::Boat& b = boats_.boats()[static_cast<size_t>(boardedBoat_)];
        s.boat = boardedBoat_;
        s.boatX = b.x;
        s.boatZ = b.z;
        s.boatHeading = b.heading;
    }
    s.weather = world::Weather::name(weather_.inTransition() ? weather_.target() : weather_.current());
    // Monde : sacs au sol, touffes cueillies, coffres ouverts, marchands
    // avec qui on a commercé.
    for (const world::Pickup& p : pickups_.all()) {
        const SaveGame::Contents what{p.gold, p.items};
        if (p.kind == world::Pickup::Kind::Loot) s.loot.push_back(SaveGame::Loot{p.x, p.z, std::max(p.until - time_, 0.0f), what});
        else if (p.kind == world::Pickup::Kind::Herb && p.taken) s.herbs.emplace_back(p.seed, std::max(p.until - time_, 0.0f));
        else if (p.kind == world::Pickup::Kind::Chest && p.opened) s.chests.push_back(SaveGame::Chest{p.id, what});
    }
    for (const world::Merchant& m : merchants_.all()) {
        if (m.traded) s.merchants.push_back(SaveGame::Stock{m.seed, SaveGame::Contents{m.gold, m.stock}});
    }

    bool ok = s.write(saveSlotPath(slot));
    if (ok && !exploration_.empty()) ok = exploration_.save(saveExplorationPath(slot));
    if (slot == 0) lastAutosave_ = time_;
    TraceLog(ok ? LOG_INFO : LOG_WARNING, "SAVE: %s %s [%s]", saveSlotName(slot).c_str(), ok ? "written" : "NOT written",
             saveSlotPath(slot).c_str());
    return ok;
}

bool App::loadGame(int slot) {
    SaveGame s;
    if (!island_ || !island_->hasMap() || !s.read(saveSlotPath(slot))) return false;
    if (s.map != mapName_) {
        TraceLog(LOG_WARNING, "SAVE: [%s] is for map %s, not %s", saveSlotPath(slot).c_str(), s.map.c_str(), mapName_.c_str());
        return false;
    }
    // Barques et chevaux : remis à leur tirage (le même à chaque chargement),
    // puis ce que la partie a changé.
    boardedBoat_ = riddenHorse_ = myHorse_ = tamingHorse_ = -1;
    tameProgress_ = 0.0f;
    boats_.place(*island_, places_, materials_.boats);
    herds_.place(*island_, grid_.get(), materials_.horses);
    enemies_.place(*island_, grid_.get(), places_, materials_.enemies);
    // Ce que la partie a changé : sacs au sol, herbe cueillie, coffres
    // ouverts (ce qui y reste), marchands (leur or, leur stock).
    pickups_.clearLoot();
    pickups_.placeHerbs(*island_, kHerbsPerKm2, items_.herbItem);
    placeChests();
    for (const SaveGame::Loot& l : s.loot) pickups_.addLoot(l.x, l.z, l.what.gold, l.what.items, time_, l.left);
    for (const auto& [seed, left] : s.herbs) pickups_.regrowLater(seed, time_, left);
    for (const SaveGame::Chest& c : s.chests) pickups_.restoreChest(c.id, c.what.gold, c.what.items);
    villagers_.place(*island_, grid_.get(), places_, static_cast<int>(villagerModels_.size()));
    talks_.assign(villagers_.all().size(), 0);
    speaker_ = -1;
    placeMerchants();
    for (const SaveGame::Stock& st : s.merchants) {
        for (world::Merchant& m : merchants_.all()) {
            if (m.seed != st.seed) continue;
            m.gold = st.what.gold;
            m.stock = st.what.items;
            m.traded = true;
        }
    }
    tradeScreen_.close();
    trading_ = -1;

    // Joueur : posé au sol (ou dans l'eau où il était), tourné comme avant.
    player_.spawn(s.x, s.z);
    player_.carry(s.x, std::max(island_->heightAt(s.x, s.z), island_->waterLevelAt(s.x, s.z) - player_.swimDepth), s.z, s.facing, 0.0f,
                  0.0f);
    vitals_.health = std::clamp(s.health, 0.0f, vitals_.healthMax);
    vitals_.mana = std::clamp(s.mana, 0.0f, vitals_.manaMax);
    vitals_.stamina = std::clamp(s.stamina, 0.0f, vitals_.staminaMax);
    vitals_.exhausted = false;

    // Inventaire : objets retrouvés par leur id (un objet retiré d'items.ini
    // est perdu, avec un message).
    auto stackOf = [&](const std::pair<std::string, int>& e) {
        ItemStack st;
        if (e.first.empty()) return st;
        const int item = items_.find(e.first);
        if (item < 0) {
            TraceLog(LOG_WARNING, "SAVE: unknown item %s dropped", e.first.c_str());
            return st;
        }
        st.item = item;
        st.count = std::clamp(e.second, 1, items_[item].stack);
        return st;
    };
    inventory_.gold = std::max(s.gold, 0);
    inventory_.bag.assign(static_cast<size_t>(items_.capacity), ItemStack{});
    inventory_.slots.fill(ItemStack{});
    std::vector<ItemStack> overflow;
    for (size_t i = 0; i < s.bag.size(); ++i) {
        const ItemStack st = stackOf(s.bag[i]);
        if (st.empty()) continue;
        if (i < inventory_.bag.size()) inventory_.bag[i] = st;
        else overflow.push_back(st);   // sac plus petit qu'avant : à la suite
    }
    for (const ItemStack& st : overflow) inventory_.add(items_, st.item, st.count);
    for (size_t i = 0; i < s.slots.size() && i < inventory_.slots.size(); ++i) inventory_.slots[i] = stackOf(s.slots[i]);
    applyEquipment();

    // Son cheval, sa barque : à leur place.
    if (s.horse >= 0 && static_cast<size_t>(s.horse) < herds_.horses().size()) {
        world::Horse& h = herds_.horses()[static_cast<size_t>(s.horse)];
        h.tamed = true;
        h.x = s.horseX;
        h.z = s.horseZ;
        h.heading = s.horseHeading;
        h.speed = 0.0f;
        h.mode = world::Horse::Mode::Rest;
        h.timer = 4.0f;
        myHorse_ = s.horse;
        if (s.riding) riddenHorse_ = s.horse;
    } else if (s.horse >= 0) {
        TraceLog(LOG_WARNING, "SAVE: horse %d not found (horses changed), lost", s.horse);
    }
    if (s.boat >= 0 && static_cast<size_t>(s.boat) < boats_.boats().size() && riddenHorse_ < 0) {
        world::Boat& b = boats_.boats()[static_cast<size_t>(s.boat)];
        b.x = s.boatX;
        b.z = s.boatZ;
        b.heading = s.boatHeading;
        b.speed = 0.0f;
        boardedBoat_ = s.boat;
        lastStroke_ = b.strokePhase;
    }
    world::WeatherKind kind{};
    if (world::Weather::fromName(s.weather, kind) && config_.weather.empty()) weather_.resume(kind);

    // Carte : l'exploration de cette partie (sinon on garde celle en cours).
    world::Exploration explored;
    explored.init(island_->bounds());
    if (explored.load(saveExplorationPath(slot))) exploration_ = std::move(explored);

    playTime_ = s.playTime;
    lastAutosave_ = time_;
    currentPlace_ = -1;   // le nom du lieu s'affiche en arrivant
    for (TrailPoint& t : trail_) t = TrailPoint{};
    // Caméra et premières zones de sol autour de la nouvelle place.
    cameraRig_.setTarget(Vector3{player_.x(), island_->heightAt(player_.x(), player_.z()) + 0.8f, player_.z()});
    mapCenter_ = Vector2{player_.x(), player_.z()};
    chunks_.update(detailCamera(), true);
    TraceLog(LOG_INFO, "SAVE: %s loaded (%.0f,%.0f, %s, %.0f min played)", saveSlotName(slot).c_str(), static_cast<double>(s.x),
             static_cast<double>(s.z), s.place.empty() ? "-" : s.place.c_str(), static_cast<double>(s.playTime / 60.0f));
    return true;
}

int App::latestSave() const {
    int best = -1;
    long long newest = -1;
    for (int slot = 0; slot <= SaveGame::kSlots; ++slot) {
        SaveGame s;
        if (!s.read(saveSlotPath(slot)) || s.map != mapName_) continue;
        if (s.date > newest) {
            newest = s.date;
            best = slot;
        }
    }
    return best;
}

void App::drawInventoryCharacter() {
    // Le chevalier, de face, un peu plongeant, en symboles comme dans le jeu,
    // dans la zone que lui laisse l'écran d'inventaire. Il est dessiné à sa
    // place dans le monde : la lumière de sa lanterne l'éclaire.
    const Rectangle r = inventoryScreen_.previewRect();
    if (r.width < 10.0f || r.height < 10.0f) return;
    const int width = GetRenderWidth(), height = GetRenderHeight();
    const float px = static_cast<float>(width) / static_cast<float>(std::max(GetScreenWidth(), 1));   // pixels de rendu par point d'écran
    const Rectangle area{r.x * px, r.y * px, r.width * px, r.height * px};
    const float sw = static_cast<float>(width), sh = static_cast<float>(height);
    const float ppm = 0.9f * area.height / 1.85f;   // pixels par mètre : le chevalier remplit la zone
    const float pitch = 12.0f * DEG2RAD;
    const Vector3 feet{player_.x(), player_.y(), player_.z()};
    const Vector3 chest{feet.x, feet.y + 0.88f, feet.z};
    const Vector3 back{0.0f, std::sin(pitch), std::cos(pitch)};   // de la cible vers la caméra
    const Vector3 right{1.0f, 0.0f, 0.0f}, up{0.0f, std::cos(pitch), -std::sin(pitch)};
    // Caméra décalée pour que le buste tombe au milieu de la zone.
    const float dx = (area.x + 0.5f * area.width - 0.5f * sw) / ppm, dy = (0.5f * sh - (area.y + 0.5f * area.height)) / ppm;
    Camera3D cam{};
    cam.target = Vector3Subtract(chest, Vector3Add(Vector3Scale(right, dx), Vector3Scale(up, dy)));
    cam.position = Vector3Add(cam.target, Vector3Scale(back, 20.0f));
    cam.up = Vector3{0.0f, 1.0f, 0.0f};
    cam.fovy = sh / ppm;
    cam.projection = CAMERA_ORTHOGRAPHIC;
    inventoryPass_.begin(width, height);
    BeginMode3D(cam);
    hero_.draw(feet, inventoryScreen_.previewYaw(), cam.position);
    EndMode3D();
    inventoryPass_.end();
    // ~60 lignes de symboles sur la hauteur du chevalier.
    const float cellH = std::clamp(1.8f * ppm / 60.0f, 3.0f, 10.0f);
    inventoryPass_.exposure = 1.0f;
    inventoryPass_.drawCells(atlas_, Vector2{std::floor(area.x + 0.5f * area.width + 0.5f), std::floor(area.y + 0.5f * area.height + 0.5f)},
                             Vector2{cellH * inventoryPass_.cellPixels.x / inventoryPass_.cellPixels.y, cellH});
}

// --- Interface de jeu -----------------------------------------------------------

void App::updateVitals(const world::MoveIntent& intent, float dt) {
    // Endurance dépensée par seconde selon l'effort en cours.
    float effort = 0.0f;
    if (boardedBoat_ >= 0) {
        const world::Boat& b = boats_.boats()[static_cast<size_t>(boardedBoat_)];
        if (intent.run && b.effort > 0.3f) effort = 6.0f;
    } else if (riddenHorse_ >= 0) {
        const world::Horse& h = herds_.horses()[static_cast<size_t>(riddenHorse_)];
        if (h.speed > herds_.settings().trotSpeed + 0.5f) effort = 7.0f;   // galop
    } else if (player_.swimming()) {
        if (intent.run && player_.speed() > world::Player::kSwimSpeed + 0.2f) effort = 10.0f;
    } else if (intent.run && !player_.airborne() && player_.speed() > world::Player::kWalkSpeed * 1.3f) {
        effort = 16.0f;
    }
    if (player_.events().jumped) vitals_.stamina = std::max(vitals_.stamina - 5.0f, 0.0f);
    vitals_.update(dt, effort);
    hud_.update(dt, vitals_);
}

// --- Combat ---------------------------------------------------------------------

void App::startAttack() {
    // À pied seulement (ni à cheval, ni en barque, ni en l'air, ni à la nage),
    // et pas essoufflé.
    if (boardedBoat_ >= 0 || riddenHorse_ >= 0 || player_.airborne() || player_.swimming() || vitals_.exhausted) return;
    const bool armed = !inventory_.slots[static_cast<size_t>(Slot::MainHand)].empty();
    if (!hero_.attack(armed)) return;
    vitals_.spend(armed ? kAttackStamina : 0.5f * kAttackStamina);
    audio_.play(Sfx::Swing, armed ? 0.7f : 0.45f, 0.0f, armed ? 1.0f : 1.35f);   // l'arme (ou le poing) fend l'air
    // Le coup se tourne vers l'ennemi debout le plus proche (à moins de
    // 2,8 m) : on frappe à la souris sans avoir à se placer au degré près.
    float best = 2.8f;
    const world::Enemy* target = nullptr;
    for (const world::Enemy& e : enemies_.enemies()) {
        const float d = std::hypot(e.x - player_.x(), e.z - player_.z()) - world::EnemyCamps::info(e.kind).radius;
        if (e.alive() && d < best) {
            best = d;
            target = &e;
        }
    }
    if (target != nullptr) player_.face(std::atan2(target->x - player_.x(), target->z - player_.z()));
}

App::MeleeReach App::meleeReach() const {
    // Portée : arme en main ou poing ; arc devant le joueur.
    const bool armed = !inventory_.slots[static_cast<size_t>(Slot::MainHand)].empty();
    MeleeReach r;
    r.x = player_.x();
    r.z = player_.z();
    r.facing = player_.facing();
    r.radius = armed ? 1.9f : 1.1f;
    r.halfAngle = 60.0f * DEG2RAD;
    r.damage = std::max(inventory_.stats(items_).attack, 2);   // poing : 2
    return r;
}

bool App::MeleeReach::touches(float px, float pz, float bodyRadius) const {
    const float dx = px - x, dz = pz - z, d = std::hypot(dx, dz);
    if (d > radius + bodyRadius) return false;
    if (d < 0.5f) return true;   // collé au joueur
    // Angle entre le regard (0 = vers +z) et la cible, élargi par sa taille.
    const float diff = std::fabs(std::remainder(std::atan2(dx, dz) - facing, 2.0f * PI));
    return diff <= halfAngle + std::atan2(bodyRadius, d);
}

void App::meleeHit() {
    // Le coup porte : tous les squelettes debout dans l'arc devant le joueur
    // sont touchés (un coup large peut en toucher plusieurs).
    const MeleeReach r = meleeReach();
    auto& list = enemies_.enemies();
    for (size_t i = 0; i < list.size(); ++i) {
        const world::Enemy& e = list[i];
        if (!e.alive() || !r.touches(e.x, e.z, world::EnemyCamps::info(e.kind).radius)) continue;
        const bool killed = enemies_.hurt(static_cast<int>(i), r.damage, r.x, r.z, time_);
        if (killed) dropLoot(e);
        audio_.playAt(world::isBeast(e.kind) ? Sfx::HitFlesh : Sfx::HitBone, e.x, e.z, 0.9f);   // le cri ou la chute : enemySounds
        TraceLog(LOG_INFO, "COMBAT: %s hit for %d (%d left)%s", world::EnemyCamps::info(e.kind).name, r.damage, e.health,
                 killed ? ", killed" : "");
    }
}

void App::rollLoot(const ItemCatalog::LootTable& t, std::uint32_t seed, int& gold, std::vector<std::pair<std::string, int>>& items) {
    std::uint32_t h = seed;
    auto roll = [&]() {
        h = world::hash32(h + 0x9e3779b9U);
        return world::unitFloat(h);
    };
    gold = std::min(t.goldMin + static_cast<int>(roll() * static_cast<float>(t.goldMax - t.goldMin + 1)), t.goldMax);
    items.clear();
    for (const ItemCatalog::Drop& d : t.drops) {
        if (roll() < d.chance) items.emplace_back(d.item, d.count);
    }
}

void App::placeChests() {
    // Un coffre dans une part des camps de squelettes ([loot] chest_camps),
    // près du centre ; rempli par la table « chest », tirée avec la graine du
    // camp : le même contenu à chaque chargement.
    pickups_.clearChests();
    const ItemCatalog::LootTable* t = items_.loot("chest");
    if (t == nullptr || items_.chestCamps <= 0.0f) return;
    int count = 0;
    for (const world::EnemyCamp& c : enemies_.camps()) {
        if (c.group != 0 || world::unitFloat(world::hash32(c.seed ^ 0xc4e57U)) >= items_.chestCamps) continue;
        int gold = 0;
        std::vector<std::pair<std::string, int>> found;
        rollLoot(*t, world::hash32(c.seed ^ 0x7e450U), gold, found);
        pickups_.addChest(c.chestX, c.chestZ, gold, std::move(found), c.seed);
        ++count;
    }
    TraceLog(LOG_INFO, "CHESTS: %d in the skeleton camps", count);
    const world::Pickup* closest = nullptr;   // repère pour les captures
    float best = 1e9f;
    for (const world::Pickup& p : pickups_.all()) {
        const float d = std::hypot(p.x - spawnX_, p.z - spawnZ_);
        if (p.kind == world::Pickup::Kind::Chest && d < best) {
            best = d;
            closest = &p;
        }
    }
    if (closest != nullptr) TraceLog(LOG_INFO, "CHESTS: nearest to spawn at %.1f,%.1f", static_cast<double>(closest->x), static_cast<double>(closest->z));
}

void App::placeMerchants() {
    // Un marchand par capitale, ville, maison de marchands. Stock : ce que
    // tous vendent ([merchant] always), plus quelques objets tirés avec sa
    // graine (sometimes) ; le même à chaque chargement.
    merchants_.place(*island_, grid_.get(), places_, static_cast<int>(merchantModels_.size()));
    const ItemCatalog::MerchantStock& st = items_.merchant;
    for (world::Merchant& m : merchants_.all()) {
        m.gold = st.gold;
        m.stock = st.always;
        std::vector<std::string> pool = st.sometimes;
        std::uint32_t h = m.seed;
        for (int i = 0; i < st.sometimesCount && !pool.empty(); ++i) {
            h = world::hash32(h + 0x9e3779b9U);
            const size_t pick = h % pool.size();
            m.stock.emplace_back(pool[pick], 1);
            pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(pick));
        }
    }
    TraceLog(LOG_INFO, "MERCHANTS: %d in the towns", static_cast<int>(merchants_.all().size()));
    if (const int n = merchants_.nearest(spawnX_, spawnZ_, 1e9f); n >= 0) {
        const world::Merchant& m = merchants_.all()[static_cast<size_t>(n)];
        TraceLog(LOG_INFO, "MERCHANTS: nearest to spawn at %.1f,%.1f (%s)", static_cast<double>(m.x), static_cast<double>(m.z), m.place.c_str());
    }
}

std::string App::rumor(const world::Villager& v, int count) const {
    // Trois sortes de rumeurs, essayées à tour de rôle (à partir de la
    // graine de l'habitant) : le camp ennemi le plus proche, un coffre pas
    // encore ouvert, la ville voisine et son marchand. Vide : rien à dire.
    const float px = player_.x(), pz = player_.z(), range = dialogue_.rumorRange;
    auto where = [&](float x, float z) {
        return std::vector<std::pair<std::string, std::string>>{{"direction", Dialogue::direction(x - px, z - pz)},
                                                                {"distance", Dialogue::distance(std::hypot(x - px, z - pz))}};
    };
    for (int k = 0; k < 3; ++k) {
        const int kind = static_cast<int>((v.seed + static_cast<std::uint32_t>(count + k)) % 3U);
        if (kind == 0) {
            const world::EnemyCamp* best = nullptr;
            float bestD = range;
            for (const world::EnemyCamp& c : enemies_.camps()) {
                const float d = std::hypot(c.x - px, c.z - pz);
                if (d < bestD && d > 60.0f) {
                    bestD = d;
                    best = &c;
                }
            }
            if (best == nullptr) continue;
            const std::string& t = best->group == 1 ? dialogue_.campWolf : best->group == 2 ? dialogue_.campSpider : dialogue_.campSkeleton;
            if (!t.empty()) return Dialogue::fill(t, where(best->x, best->z));
        } else if (kind == 1) {
            const world::Pickup* best = nullptr;
            float bestD = range;
            for (const world::Pickup& p : pickups_.all()) {
                const float d = std::hypot(p.x - px, p.z - pz);
                if (p.kind == world::Pickup::Kind::Chest && !p.opened && d < bestD && d > 60.0f) {
                    bestD = d;
                    best = &p;
                }
            }
            if (best != nullptr && !dialogue_.chest.empty()) return Dialogue::fill(dialogue_.chest, where(best->x, best->z));
        } else {
            const world::Place* best = nullptr;
            float bestD = 1e9f;
            for (size_t i = 0; i < places_.size(); ++i) {
                const world::Place& p = places_[i];
                if ((p.kind != "capital" && p.kind != "city") || static_cast<int>(i) == v.place) continue;
                const float d = std::hypot(p.x - px, p.z - pz);
                if (d < bestD) {
                    bestD = d;
                    best = &p;
                }
            }
            if (best == nullptr || dialogue_.town.empty()) continue;
            // Un objet de son marchand (de ceux que tous n'ont pas, si possible).
            std::string item = "des potions";
            for (const world::Merchant& m : merchants_.all()) {
                if (m.place != best->name || m.stock.empty()) continue;
                const size_t pick = std::min(items_.merchant.always.size() + v.seed % 3U, m.stock.size() - 1);
                const int id = items_.find(m.stock[pick].first);
                if (id >= 0) item = items_[id].name;
                break;
            }
            auto words = where(best->x, best->z);
            words.emplace_back("ville", best->name);
            words.emplace_back("objet", item);
            return Dialogue::fill(dialogue_.town, words);
        }
    }
    return {};
}

void App::talkTo(int villager) {
    // Une phrase de son rôle (à tour de rôle), ou de temps en temps une
    // rumeur ; dans une bulle au-dessus de sa tête.
    const world::Villager& v = villagers_.all()[static_cast<size_t>(villager)];
    const int count = talks_[static_cast<size_t>(villager)]++;
    std::string text;
    if (world::unitFloat(world::hash32(v.seed + 7919U * static_cast<std::uint32_t>(count + 1))) < dialogue_.rumorChance) text = rumor(v, count);
    const std::vector<std::string>& lines = dialogue_.lines[static_cast<size_t>(v.role)];
    if (text.empty() && !lines.empty()) {
        const size_t pick = (v.seed + static_cast<std::uint32_t>(count)) % lines.size();
        const std::string place = v.place >= 0 && static_cast<size_t>(v.place) < places_.size() ? places_[static_cast<size_t>(v.place)].name : "";
        text = Dialogue::fill(lines[pick], {{"lieu", place}});
    }
    if (text.empty()) return;
    speaker_ = villager;
    speech_ = text;
    speechTime_ = kSpeechTime;
    audio_.play(Sfx::UiSelect, 0.35f);
    TraceLog(LOG_INFO, "TALK: \"%s\"", text.c_str());
}

void App::openTrade(int merchant) {
    if (merchant < 0 || static_cast<size_t>(merchant) >= merchants_.all().size()) return;
    trading_ = merchant;
    tradeScreen_.open();
    audio_.play(Sfx::UiOpen, 0.55f);
    TraceLog(LOG_INFO, "TRADE: with the merchant of %s", merchants_.all()[static_cast<size_t>(merchant)].place.c_str());
}

void App::playStep(float volume) {
    float pitch = 1.0f;
    const Sfx sfx = stepSound(player_.x(), player_.z(), player_.y(), volume, pitch);
    audio_.play(sfx, volume, 0.0f, pitch);
}

Sfx App::stepSound(float x, float z, float y, float& volume, float& pitch) const {
    // Sol sous les pieds : pont (bois), eau (on y marche), chemin (terre
    // battue), neige, sable (terre battue plus sourde et plus grave), herbe.
    // (Pierre : pour des sols pavés à venir.)
    Sfx sfx = Sfx::StepGrass;
    float deck = 0.0f;
    if (island_->bridgeAt(x, z, &deck) && y > deck - 0.3f) {
        sfx = Sfx::StepWood;
    } else if (y < island_->waterLevelAt(x, z) - 0.05f) {
        sfx = Sfx::StepWater;
        volume *= 0.8f;
    } else if (island_->pathAt(x, z) > 0.4f) {
        sfx = Sfx::StepDirt;
        volume *= 0.85f;
    } else {
        switch (island_->groundAt(x, z)) {
            case world::Ground::Snow: sfx = Sfx::StepSnow; break;
            case world::Ground::Sand:
                sfx = Sfx::StepDirt;
                pitch = 0.85f;
                volume *= 0.7f;
                break;
            default: break;
        }
    }
    return sfx;
}

void App::enemySounds(float dt) {
    // Ennemis à moins de 35 m : un son quand leur état change, des os qui
    // cliquettent quand un squelette marche ; de temps en temps, une meute
    // proche (à moins de 90 m, qui ne chasse pas) hurle.
    using Mode = world::Enemy::Mode;
    using Kind = world::EnemyKind;
    const auto& list = enemies_.enemies();
    if (enemyModes_.size() != list.size()) {   // ennemis replacés (chargement) : on repart de leur état
        enemyModes_.resize(list.size());
        enemyStrides_.resize(list.size());
        for (size_t i = 0; i < list.size(); ++i) {
            enemyModes_[i] = list[i].mode;
            enemyStrides_[i] = list[i].stride;
        }
        return;
    }
    const float px = player_.x(), pz = player_.z();
    const world::Enemy* packWolf = nullptr;
    for (size_t i = 0; i < list.size(); ++i) {
        const world::Enemy& e = list[i];
        const Mode before = enemyModes_[i];
        const float strode = e.stride - enemyStrides_[i];
        enemyModes_[i] = e.mode;
        if (std::fabs(e.x - px) > 90.0f || std::fabs(e.z - pz) > 90.0f) {
            enemyStrides_[i] = e.stride;
            continue;
        }
        const float d = std::hypot(e.x - px, e.z - pz);
        if (e.kind == Kind::Wolf && e.alive() && e.mode != Mode::Chase && e.mode != Mode::Attack && d > 25.0f) packWolf = &e;
        if (d > 35.0f) {
            enemyStrides_[i] = e.stride;
            continue;
        }
        if (e.kind != Kind::Wolf && e.kind != Kind::Spider && strode >= 1.2f) {   // squelette qui marche
            audio_.playAt(Sfx::SkeletonRattle, e.x, e.z, 0.35f, 20.0f);
            enemyStrides_[i] = e.stride;
        } else if (strode < 0.0f || e.kind == Kind::Wolf || e.kind == Kind::Spider) {
            enemyStrides_[i] = e.stride;
        }
        if (e.mode == before) continue;
        const bool wolf = e.kind == Kind::Wolf, spider = e.kind == Kind::Spider;
        switch (e.mode) {
            case Mode::Chase:
                if (before == Mode::Idle || before == Mode::Wander || before == Mode::Return) {   // il a vu le joueur
                    audio_.playAt(wolf ? Sfx::WolfGrowl : spider ? Sfx::SpiderHiss : Sfx::SkeletonRattle, e.x, e.z, 0.8f);
                }
                break;
            case Mode::Attack:
                if (wolf) audio_.playAt(Sfx::WolfGrowl, e.x, e.z, 0.55f);
                else if (spider) audio_.playAt(Sfx::SpiderHiss, e.x, e.z, 0.6f);
                else {
                    audio_.playAt(Sfx::Swing, e.x, e.z, 0.55f, 30.0f, 0.85f);
                    audio_.playAt(Sfx::SkeletonRattle, e.x, e.z, 0.5f);
                }
                break;
            case Mode::Hurt: audio_.playAt(wolf ? Sfx::WolfHurt : spider ? Sfx::SpiderHurt : Sfx::SkeletonRattle, e.x, e.z, 0.8f); break;
            case Mode::Leap: audio_.playAt(Sfx::SpiderLeap, e.x, e.z, 0.8f); break;
            case Mode::Flee: audio_.playAt(Sfx::WolfHurt, e.x, e.z, 0.6f, 30.0f, 1.15f); break;   // jappement en fuyant
            case Mode::Dead:
                if (wolf) audio_.playAt(Sfx::WolfDie, e.x, e.z, 0.9f);
                else if (spider) audio_.playAt(Sfx::SpiderDie, e.x, e.z, 0.9f);
                else {
                    audio_.playAt(Sfx::SkeletonCollapse, e.x, e.z, 0.9f);
                    audio_.playAt(Sfx::SkeletonRattle, e.x, e.z, 0.7f);
                }
                break;
            default: break;
        }
    }
    // Hurlement : toutes les 25 à 60 s, si une meute est là (entendu jusqu'à 120 m).
    howlTimer_ -= dt;
    if (howlTimer_ <= 0.0f) {
        howlTimer_ = 25.0f + 35.0f * world::unitFloat(world::hash32(static_cast<std::uint32_t>(time_ * 1000.0f)));
        if (packWolf != nullptr) audio_.playAt(Sfx::WolfHowl, packWolf->x, packWolf->z, 0.8f, 120.0f);
    }
}

void App::updateSound(float dt) {
    audio_.setListener(player_.x(), player_.z());
    enemySounds(dt);
    // Musique : combat (et encore 6 s après), ville (capitale, ville), sinon exploration.
    combatMusic_ = enemyFighting() && !playerDead_ ? 6.0f : std::max(combatMusic_ - dt, 0.0f);
    bool town = false;
    if (currentPlace_ >= 0 && static_cast<size_t>(currentPlace_) < places_.size()) {
        const std::string& kind = places_[static_cast<size_t>(currentPlace_)].kind;
        town = kind == "capital" || kind == "city";
    }
    audio_.setMood(combatMusic_ > 0.0f ? Mood::Combat : town ? Mood::Town : Mood::Explore);
    // Sabots : en selle, une boucle de trot plus forte et plus rapide avec l'allure.
    float hooves = 0.0f, hoovesPitch = 1.0f;
    if (riddenHorse_ >= 0 && static_cast<size_t>(riddenHorse_) < herds_.horses().size()) {
        const float speed = std::fabs(herds_.horses()[static_cast<size_t>(riddenHorse_)].speed);
        if (speed > 0.3f) {
            hooves = std::clamp(0.35f + speed / 8.0f, 0.0f, 1.0f);
            hoovesPitch = std::clamp(0.75f + speed / 10.0f, 0.75f, 1.6f);
        }
    }
    audio_.setAmbience(Ambience::Hooves, hooves);
    audio_.setAmbiencePitch(Ambience::Hooves, hoovesPitch);
    // Habitants : leurs pas à moins de 15 m (un tous les 0,75 m, selon le
    // sol), et le brouhaha selon combien sont à moins de 25 m.
    const auto& folk = villagers_.all();
    if (villagerStrides_.size() != folk.size()) {
        villagerStrides_.resize(folk.size());
        for (size_t i = 0; i < folk.size(); ++i) villagerStrides_[i] = folk[i].stride;
    }
    int crowd = 0;
    for (size_t i = 0; i < folk.size(); ++i) {
        const world::Villager& v = folk[i];
        if (std::fabs(v.x - player_.x()) > 25.0f || std::fabs(v.z - player_.z()) > 25.0f) {
            villagerStrides_[i] = v.stride;
            continue;
        }
        const float d = std::hypot(v.x - player_.x(), v.z - player_.z());
        if (d < 25.0f) ++crowd;
        if (v.stride - villagerStrides_[i] >= 0.75f || v.stride < villagerStrides_[i]) {
            if (d < 15.0f && v.stride > villagerStrides_[i]) {
                float volume = v.speed > 2.0f ? 0.4f : 0.28f, pitch = 1.05f;
                const Sfx sfx = stepSound(v.x, v.z, island_->heightAt(v.x, v.z), volume, pitch);
                audio_.playAt(sfx, v.x, v.z, volume, 15.0f, pitch);
            }
            villagerStrides_[i] = v.stride;
        }
    }
    audio_.setAmbience(Ambience::Crowd, std::clamp(static_cast<float>(crowd) / 12.0f, 0.0f, 1.0f) * 0.7f);
    // Ambiances : grillons sur la terre (moins sous la pluie et le vent fort),
    // vent selon la météo, eau à moins de 25 m d'une rive (mer, lac, rivière),
    // pluie selon sa force.
    const world::WeatherParams& w = weather_.params();
    const float wind = std::clamp((w.wind - 0.3f) / 3.0f, 0.0f, 1.0f);
    const float coast = island_->coastDistance(player_.x(), player_.z());   // < 0 : sur la terre
    const float nearWater = std::clamp(1.0f - (-coast) / 25.0f, 0.0f, 1.0f);
    audio_.setAmbience(Ambience::Crickets, 0.6f * (1.0f - 0.7f * w.rain) * (1.0f - 0.6f * wind) * (coast < 0.0f ? 1.0f - 0.5f * nearWater : 0.3f));
    audio_.setAmbience(Ambience::Wind, 0.12f + 0.88f * wind);
    audio_.setAmbience(Ambience::Water, 0.85f * nearWater);
    audio_.setAmbience(Ambience::Rain, w.rain);

    // Pas : un tous les 0,72 m en marchant, 1,05 m en courant (à pied, au
    // sol, pas à la nage ; ni à cheval, ni en barque) ; un plus fort en
    // retombant d'un saut.
    const float x = player_.x(), z = player_.z();
    const float moved = std::hypot(x - lastStepX_, z - lastStepZ_);
    lastStepX_ = x;
    lastStepZ_ = z;
    const bool onFoot = boardedBoat_ < 0 && riddenHorse_ < 0 && !playerDead_ && !player_.swimming();
    if (!onFoot || moved > 3.0f) {   // > 3 m d'un coup : téléporté (chargement, retour)
        stepDistance_ = 0.0f;
        wasAirborne_ = player_.airborne();
        return;
    }
    if (wasAirborne_ && !player_.airborne()) playStep(1.0f);   // retombée
    wasAirborne_ = player_.airborne();
    if (player_.airborne()) return;
    const bool running = player_.speed() > 0.5f * (world::Player::kWalkSpeed + world::Player::kRunSpeed);
    const float stride = running ? 1.05f : 0.72f;
    stepDistance_ += moved;
    if (moved < 1e-4f) stepDistance_ = std::min(stepDistance_, 0.5f * stride);   // à l'arrêt : le premier pas vient vite
    if (stepDistance_ >= stride) {
        stepDistance_ -= stride;
        playStep(running ? 0.75f : 0.55f);
    }
}

void App::dropLoot(const world::Enemy& e) {
    // Table de butin de sa sorte ([loot] d'items.ini).
    const char* table = e.kind == world::EnemyKind::Wolf ? "wolf" : (e.kind == world::EnemyKind::Spider ? "spider" : "skeleton");
    const ItemCatalog::LootTable* t = items_.loot(table);
    if (t == nullptr) return;
    int gold = 0;
    std::vector<std::pair<std::string, int>> found;
    rollLoot(*t, world::hash32(e.seed ^ static_cast<std::uint32_t>(time_ * 1000.0f)), gold, found);
    // Posé à côté du corps, du côté du joueur : pas caché sous lui, et à portée.
    float x = e.x, z = e.z;
    const float dx = player_.x() - e.x, dz = player_.z() - e.z, d = std::hypot(dx, dz);
    if (d > 0.9f) {
        x += dx / d * 0.7f;
        z += dz / d * 0.7f;
    }
    TraceLog(LOG_INFO, "LOOT: bag at %.1f,%.1f: %d gold, %d items", x, z, gold, static_cast<int>(found.size()));
    pickups_.addLoot(x, z, gold, std::move(found), time_);
}

void App::pickUp(int index) {
    // Sac plein (plus de case libre, ou poids porté au maximum) : rien n'est
    // ramassé, pas même l'or, sauf un objet qui complète une pile du sac sans
    // dépasser le poids. Sinon : l'or, puis les objets un à un tant qu'ils
    // tiennent (place et poids) ; ce qui ne tient pas reste là.
    using Carry = Inventory::Carry;
    world::Pickup& p = pickups_.at(index);
    if (inventory_.full(items_)) {
        bool fits = false;
        for (const auto& [id, count] : p.items) fits = fits || inventory_.canCarry(items_, items_.find(id)) == Carry::Ok;
        if (!fits) {
            const bool heavy = inventory_.stats(items_).weight >= inventory_.maxWeight - 1e-3f;
            hud_.notify(heavy ? "Trop lourd : rien n'est ramassé" : "Sac plein : rien n'est ramassé");
            audio_.play(Sfx::UiError, 0.45f);
            return;
        }
    }
    // Sons : le coffre qu'on ouvre (serrure, grincement), les pièces, l'objet
    // (feuilles pour l'herbe, cuir pour le reste).
    if (p.kind == world::Pickup::Kind::Chest && !p.opened) {
        audio_.play(Sfx::ChestLock, 0.7f);
        audio_.play(Sfx::ChestOpen, 0.6f);
    }
    if (p.gold > 0) audio_.play(Sfx::Coins, 0.7f);
    if (!p.items.empty()) audio_.play(p.kind == world::Pickup::Kind::Herb ? Sfx::Herb : Sfx::Pickup, 0.6f);
    if (p.gold > 0) {
        inventory_.gold += p.gold;
        hud_.notify("+ " + std::to_string(p.gold) + " or");
        p.gold = 0;
    }
    Carry stopped = Carry::Ok;
    bool any = false;
    std::vector<std::pair<std::string, int>> left;
    for (const auto& [id, count] : p.items) {
        const int item = items_.find(id);
        if (item < 0) continue;
        int got = 0;
        while (got < count) {
            const Carry c = inventory_.canCarry(items_, item);
            if (c != Carry::Ok || inventory_.add(items_, item, 1) > 0) {
                if (stopped == Carry::Ok) stopped = c == Carry::Ok ? Carry::NoRoom : c;
                break;
            }
            ++got;
        }
        if (got > 0) {
            any = true;
            hud_.notify("+ " + std::to_string(got) + " " + items_[item].name);
        }
        if (got < count) left.emplace_back(id, count - got);
    }
    // Le reste attend dans le sac de butin ou le coffre.
    if (stopped == Carry::TooHeavy) hud_.notify("Trop lourd : le reste est laissé");
    else if (stopped == Carry::NoRoom) hud_.notify("Sac plein : le reste est laissé");
    if (p.kind == world::Pickup::Kind::Herb) {
        if (any) pickups_.taken(index, time_);   // la touffe repoussera (même nombre de brins)
        return;
    }
    p.items = std::move(left);
    pickups_.taken(index, time_);   // sac vide : il disparaît ; coffre : il s'ouvre
}
void App::takeHit(const world::EnemyStrike& s) {
    // L'armure portée (casque, cotte, bouclier...) réduit les dégâts : 20
    // d'armure en laissent passer 60 %, sans jamais descendre sous 1.
    const float armor = static_cast<float>(std::max(inventory_.stats(items_).armor, 0));
    const float damage = std::max(1.0f, std::round(static_cast<float>(s.damage) * kArmorScale / (kArmorScale + armor)));
    vitals_.health = std::max(vitals_.health - damage, 0.0f);
    hud_.flashHurt(damage / 8.0f);
    // Cri, et l'armure qui encaisse (plus fort avec plus d'armure).
    audio_.play(Sfx::Hurt, 0.65f);
    if (armor > 0.0f) audio_.play(Sfx::Armor, std::clamp(armor / 20.0f, 0.25f, 0.8f));
    if (riddenHorse_ < 0) {
        // Sursaut : pas pendant un coup (on finit son geste), et au plus une
        // fois par seconde (une meute ne cloue pas le joueur sur place).
        if (!hero_.attacking() && time_ - lastFlinch_ > 1.0f) {
            hero_.flinch();
            lastFlinch_ = time_;
        }
        // Repoussé d'un pas, loin de celui qui frappe.
        const float dx = player_.x() - s.fromX, dz = player_.z() - s.fromZ, d = std::hypot(dx, dz);
        if (d > 1e-3f) player_.nudge(dx / d * 0.25f, dz / d * 0.25f);
    }
    // Morsure venimeuse (araignée) : le venin ronge la vie quelques secondes
    // (sans que l'armure n'y fasse rien), à moins d'une herbe de rive.
    if (s.venom) poison_ = kPoisonTime;
    TraceLog(LOG_INFO, "COMBAT: player hit for %.0f (%.0f left)%s", static_cast<double>(damage), static_cast<double>(vitals_.health),
             s.venom ? ", poisoned" : "");
    if (vitals_.health <= 0.0f) killPlayer();
}

void App::updatePoison(float dt) {
    hud_.setPoisoned(poison_ > 0.0f);
    if (poison_ <= 0.0f || playerDead_) return;
    const float before = poison_;
    poison_ = std::max(poison_ - dt, 0.0f);
    // Une perte par seconde de venin.
    if (std::floor(before) != std::floor(poison_) || poison_ <= 0.0f) {
        vitals_.health = std::max(vitals_.health - kPoisonDamage, 0.0f);
        hud_.flashHurt(0.3f);
        if (vitals_.health <= 0.0f) killPlayer();
    }
}

void App::killPlayer() {
    if (riddenHorse_ >= 0) interact();   // tombe de cheval : à côté de lui
    playerDead_ = true;
    deathTime_ = 0.0f;
    tamingHorse_ = -1;
    tameProgress_ = 0.0f;
    hero_.die();
    audio_.play(Sfx::Death, 0.9f);
    poison_ = 0.0f;
    const int slot = savesEnabled_ ? latestSave() : -1;
    deathNote_ = slot >= 0 ? "Retour à la dernière sauvegarde (" + saveSlotName(slot) + ")" : "Retour au point de départ";
    TraceLog(LOG_INFO, "COMBAT: player killed");
}

void App::respawnPlayer() {
    playerDead_ = false;
    deathTime_ = 0.0f;
    hero_.revive();
    // La dernière partie sauvegardée (jamais à moins de la moitié de la vie).
    const int slot = savesEnabled_ ? latestSave() : -1;
    if (slot >= 0 && loadGame(slot)) {
        vitals_.health = std::max(vitals_.health, 0.5f * vitals_.healthMax);
        return;
    }
    // Sans partie (ou en capture) : au point de départ, remis sur pied.
    player_.spawn(spawnX_, spawnZ_);
    vitals_.health = vitals_.healthMax;
    vitals_.stamina = vitals_.staminaMax;
    vitals_.exhausted = false;
    currentPlace_ = -1;
    for (TrailPoint& t : trail_) t = TrailPoint{};
    cameraRig_.setTarget(Vector3{player_.x(), island_->heightAt(player_.x(), player_.z()) + 0.8f, player_.z()});
    chunks_.update(detailCamera(), true);
}

bool App::inDanger() const {
    if (playerDead_ || poison_ > 0.0f || vitals_.health < 0.25f * vitals_.healthMax) return true;
    return enemyFighting();
}

bool App::enemyFighting() const {
    for (const world::Enemy& e : enemies_.enemies()) {
        const bool fighting = e.mode == world::Enemy::Mode::Chase || e.mode == world::Enemy::Mode::Attack ||
                              e.mode == world::Enemy::Mode::Hurt || e.mode == world::Enemy::Mode::Leap;
        if (fighting && std::hypot(e.x - player_.x(), e.z - player_.z()) < 30.0f) return true;
    }
    return false;
}

void App::poseEnemy(const world::Enemy& e) {
    using Act = render::CharacterModel::Act;
    Act act = Act::None;
    float progress = 0.0f;
    if (e.mode == world::Enemy::Mode::Attack) {
        act = Act::Attack;
        progress = e.stateTime / world::EnemyCamps::info(e.kind).attackTime;
    } else if (e.mode == world::Enemy::Mode::Hurt) {
        act = Act::Hurt;
        progress = e.stateTime / world::EnemyCamps::kHurtTime;
    } else if (e.mode == world::Enemy::Mode::Dead) {
        act = Act::Death;
        progress = e.stateTime / world::EnemyCamps::kDeathTime;
    }
    const world::EnemySettings& s = enemies_.settings();
    const float run = s.runSpeed * world::EnemyCamps::info(e.kind).speed;
    if (world::isBeast(e.kind)) {
        // Bête : allure pas / galop ; la foulée en cycles (m parcourus / longueur d'un cycle).
        render::AnimalModel& m = beastModels_[static_cast<size_t>(e.kind) - world::kSkeletonKinds];
        const float speed = std::fabs(e.speed);
        const float cycles = e.stride / std::max(m.strideLength(speed, s.walkSpeed, run), 0.1f);
        if (e.mode == world::Enemy::Mode::Leap) {
            m.poseAction(render::AnimalModel::Act::Leap, e.stateTime / world::EnemyCamps::kLeapTime, 0.0f, s.walkSpeed, run, e.idleTime, cycles);
            return;
        }
        m.poseAction(static_cast<render::AnimalModel::Act>(act), progress, speed, s.walkSpeed, run, e.idleTime, cycles);
        return;
    }
    enemyModels_[static_cast<size_t>(e.kind)].pose(std::fabs(e.speed), s.walkSpeed, s.runSpeed, e.idleTime, e.stride, act, progress);
}

void App::drawEnemyBars() {
    // Barre de vie au-dessus d'un squelette blessé ces 5 dernières secondes
    // (ou qui poursuit le joueur sans être à pleine vie).
    const float k = static_cast<float>(GetScreenHeight()) / 720.0f;
    const float sx = static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(GetRenderWidth(), 1));
    const float sy = static_cast<float>(GetScreenHeight()) / static_cast<float>(std::max(GetRenderHeight(), 1));
    for (int i : enemiesShown_) {
        const world::Enemy& e = enemies_.enemies()[static_cast<size_t>(i)];
        if (!e.alive() || e.health >= e.healthMax || time_ - e.lastHit > 5.0f) continue;
        const Vector2 head = view2d_.toScreen(Vector3{e.x, island_->heightAt(e.x, e.z) + world::EnemyCamps::info(e.kind).height, e.z});
        const float w = 44.0f * k, h = 5.0f * k;
        const Rectangle back{head.x * sx - 0.5f * w, head.y * sy - h, w, h};
        DrawRectangleRec(back, Color{10, 8, 8, 200});
        const float f = static_cast<float>(e.health) / static_cast<float>(std::max(e.healthMax, 1));
        DrawRectangleRec(Rectangle{back.x + 1.0f, back.y + 1.0f, (w - 2.0f) * f, h - 2.0f}, Color{168, 44, 38, 235});
        DrawRectangleLinesEx(back, 1.0f, Color{200, 176, 120, 160});
    }
}

void App::useQuickSlots() {
    const Controls& keys = settings_.controls;
    for (int i = 0; i < 4; ++i) {
        if (!keys.pressed(static_cast<Action>(static_cast<int>(Action::Quick1) + i))) continue;
        const int item = inventory_.use(items_, static_cast<Slot>(static_cast<int>(Slot::Quick1) + i));
        if (item < 0) continue;
        const ItemDef& d = items_[item];
        audio_.play(d.useSound == "drink" ? Sfx::Drink : d.useSound == "herb" ? Sfx::Herb : Sfx::Eat, 0.7f);
        vitals_.health = std::min(vitals_.health + static_cast<float>(d.heal), vitals_.healthMax);
        vitals_.mana = std::min(vitals_.mana + static_cast<float>(d.mana), vitals_.manaMax);
        vitals_.stamina = std::min(vitals_.stamina + static_cast<float>(d.stamina), vitals_.staminaMax);
        if (d.cureVenom) poison_ = 0.0f;   // herbe de rive : le venin s'arrête
        hud_.flashQuick(i);
    }
}

void App::updatePlace() {
    // Lieu où l'on entre : à moins de ~2,5 fois le rayon de sa place ; on en
    // sort à 1,4 fois cette distance (pas de clignotement à la limite).
    const render::MapStyle& ms = materials_.map;
    auto reach = [&](const world::Place& p) {
        float r = ms.other.radius;
        if (p.kind == "capital") r = ms.capital.radius;
        else if (p.kind == "city" || p.kind == "town") r = ms.city.radius;
        else if (p.kind == "fort") r = ms.fort.radius;
        return std::max(2.5f * r, 25.0f);
    };
    if (currentPlace_ >= 0 && static_cast<size_t>(currentPlace_) < places_.size()) {
        const world::Place& p = places_[static_cast<size_t>(currentPlace_)];
        if (std::hypot(p.x - player_.x(), p.z - player_.z()) < 1.4f * reach(p)) return;
        currentPlace_ = -1;
    }
    for (size_t i = 0; i < places_.size(); ++i) {
        const world::Place& p = places_[i];
        if (std::hypot(p.x - player_.x(), p.z - player_.z()) >= reach(p)) continue;
        currentPlace_ = static_cast<int>(i);
        static const std::pair<const char*, const char*> kKinds[] = {
            {"capital", "Capitale"}, {"city", "Ville"},   {"town", "Bourg"},       {"village", "Village"}, {"fort", "Fort"},
            {"inns", "Auberge"},     {"brigands", "Repaire de brigands"}, {"lighthouses", "Phare"}, {"ruins", "Ruines"},
        };
        std::string kind;
        for (const auto& [id, label] : kKinds) {
            if (p.kind == id) kind = label;
        }
        hud_.showPlace(p.name, kind);
        return;
    }
}

std::string App::interactHint() const {
    const char* what = nullptr;
    const int horse = herds_.nearest(player_.x(), player_.z(), kMountReach);
    if (pickupHere_ >= 0) {
        const world::Pickup& p = pickups_.all()[static_cast<size_t>(pickupHere_)];
        what = p.kind == world::Pickup::Kind::Herb    ? "cueillir l'herbe de rive"
               : p.kind == world::Pickup::Kind::Chest ? (p.opened ? "fouiller le coffre" : "ouvrir le coffre")
                                                      : "ramasser le butin";
    } else if (merchantHere_ >= 0) what = "parler au marchand";
    else if (villagerHere_ >= 0) {
        const world::VillagerRole role = villagers_.all()[static_cast<size_t>(villagerHere_)].role;
        what = role == world::VillagerRole::Guard ? "parler au garde" : role == world::VillagerRole::Traveler ? "parler au voyageur" : "parler à l'habitant";
    }
    else if (boardedBoat_ >= 0) what = "descendre de la barque";
    else if (riddenHorse_ >= 0) what = "descendre de cheval";
    else if (!player_.airborne() && !player_.swimming() && horse >= 0 &&
             herds_.horses()[static_cast<size_t>(horse)].mode != world::Horse::Mode::Flee) {
        what = herds_.horses()[static_cast<size_t>(horse)].tamed ? "monter sur le cheval" : "apprivoiser le cheval (appuyer plusieurs fois)";
    } else if (!player_.airborne() && boats_.nearest(player_.x(), player_.z(), kBoardReach) >= 0) {
        what = "monter dans la barque";
    }
    if (what == nullptr) return {};
    return Controls::keyName(settings_.controls.keys[static_cast<size_t>(Action::Interact)][0]) + " : " + what;
}

void App::drawGameHud() {
    Hud::Frame f;
    f.vitals = &vitals_;
    f.inventory = &inventory_;
    f.catalog = &items_;
    f.icons = &inventoryScreen_;
    f.controls = &settings_.controls;
    f.hint = interactHint();
    f.progress = tamingHorse_ >= 0 ? tameProgress_ : -1.0f;
    // Temps qu'il fait (en transition : celui qui vient). Le jeu est toujours de nuit.
    std::string weather = world::Weather::name(weather_.inTransition() ? weather_.target() : weather_.current());
    if (weather == "tempete") weather = "tempête";
    f.weather = "Nuit  ·  " + weather;
    if (showMinimap_ && island_ && island_->hasMap() && worldMap_.ready()) {
        const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
        const float diameter = std::round(0.34f * sh);
        f.minimap = Rectangle{sw - diameter - 24.0f, 24.0f, diameter, diameter + 6.0f};
    }
    hud_.draw(f);
}

void App::addWaterRing(float x, float z, float birth, float strength) {
    // Nouvel anneau à la place du plus ancien (tableau circulaire).
    water_.rings[static_cast<size_t>(ringHead_)] = Vector4{x, z, birth, strength};
    ringHead_ = (ringHead_ + 1) % render::WaterSurface::kMaxRings;
}

void App::updateWaterRings(float dt) {
    if (boardedBoat_ >= 0) return;   // dans la barque : ses propres remous (updateBoating)
    const render::WaterStyle& style = materials_.water;
    // Dans l'eau = les pieds dans l'eau : en l'air (saut), on n'y est plus.
    const bool overWater = player_.distanceIntoWater(*island_) > 0.05f;
    const bool inWater = overWater && !player_.airborne();
    const float speed = player_.speed();

    // Saut depuis l'eau : un anneau au décollage.
    if (overWater && player_.events().jumped) addWaterRing(player_.x(), player_.z(), time_, 1.4f);

    // Entrée dans l'eau (en marchant, ou en retombant d'un saut) :
    // éclaboussure, deux anneaux forts décalés dans le temps (le second
    // « né » un peu avant, donc déjà plus large). Plus forte en tombant.
    if (inWater && !wasInWater_) {
        const float run = std::min(speed / world::Player::kWalkSpeed, 2.0f);
        const float fall = player_.events().landed ? player_.events().landingSpeed / world::Player::kJumpSpeed : 0.0f;
        const float splash = style.splashStrength * (0.6f + 0.4f * run + 0.6f * fall);
        addWaterRing(player_.x(), player_.z(), time_, splash);
        addWaterRing(player_.x(), player_.z(), time_ - 0.3f, splash * 0.6f);
        ringTimer_ = 0.0f;
    }
    wasInWater_ = inWater;
    if (!inWater) return;

    // À la nage : un remous à chaque mouvement de bras, là où la main entre
    // dans l'eau (devant, d'un côté puis de l'autre), et un petit au centre.
    if (player_.swimming()) {
        const bool stroking = speed > 0.3f;
        ringTimer_ += dt;
        if (ringTimer_ < (stroking ? 0.45f : 0.9f)) return;
        ringTimer_ = 0.0f;
        strokeSide_ = -strokeSide_;
        const float f = player_.facing();
        const float reach = stroking ? 0.5f : 0.0f, side = stroking ? 0.3f * strokeSide_ : 0.0f;
        addWaterRing(player_.x() + std::sin(f) * reach + std::cos(f) * side,
                     player_.z() + std::cos(f) * reach - std::sin(f) * side, time_, stroking ? 1.1f : 0.7f);
        return;
    }

    // Dans l'eau : anneaux réguliers sous les pieds. En marchant, ils se
    // suivent et forment un sillage ; plus forts quand on va vite.
    const bool moving = speed > 0.3f;
    ringTimer_ += dt;
    if (ringTimer_ < (moving ? style.ringIntervalMoving : style.ringIntervalIdle)) return;
    ringTimer_ = 0.0f;
    const float strength = moving ? 0.9f + 0.5f * std::min(speed / world::Player::kWalkSpeed, 2.0f) : 0.8f;
    addWaterRing(player_.x(), player_.z(), time_, strength);
}

int App::shadowLightAt(Vector3 point) const {
    // Lumière ponctuelle la plus forte en ce point (couleur x atténuation).
    int best = -1;
    float bestScore = 0.05f;
    for (int i = 0; i < frame_.lightCount; ++i) {
        const Vector4& p = frame_.lightPos[static_cast<size_t>(i)];
        const Vector4& c = frame_.lightColor[static_cast<size_t>(i)];
        const float d = Vector2Distance(Vector2{p.x, p.z}, Vector2{point.x, point.z});
        if (d >= p.w) continue;
        const float x = d / p.w;
        const float edge = std::clamp(1.0f - x * x, 0.0f, 1.0f);
        const float score = std::max(c.x, std::max(c.y, c.z)) * edge * edge / (1.0f + 8.0f * x * x);
        if (score > bestScore) {
            bestScore = score;
            best = i;
        }
    }
    return best;
}

void App::prepareLighting(Vector3 eye, bool propBlobs) {
    // Éclairage de l'image : lune, feux (qui vacillent), lanterne portée à
    // droite du personnage, fausses ombres. Envoyé à tous les shaders éclairés.
    const Vector3 feet{player_.x(), player_.y(), player_.z()};
    const float f = player_.facing();
    const Vector3 lanternPos{feet.x + std::cos(f) * 0.35f, feet.y + 1.15f, feet.z - std::sin(f) * 0.35f};
    // Ombres : seulement les objets proches (grille spatiale).
    std::vector<render::ShadowCaster> casters;
    if (propBlobs) {
        grid_->forEachNear(player_.x(), player_.z(), 25.0f, [&](const world::Prop& p) {
            casters.push_back({p.x, p.z, world::collisionRadius(p)});
        });
    }
    casters.push_back({player_.x(), player_.z(), 0.35f * (1.0f - 0.4f * std::clamp(player_.y(), 0.0f, 1.0f))});
    // Météo : nuages (lune plus faible), brouillard plus ou moins épais,
    // éclairs (la scène s'illumine d'un coup en blanc bleuté).
    const world::WeatherParams& weather = weather_.params();
    render::LightStyle light = materials_.light;
    light.moonIntensity *= weather.moon;
    light.fogDensity *= weather.fog;
    frame_ = render::buildFrameLighting(light, materials_.fire, lights_, lanternOn_, lanternPos, casters,
                                        Vector3{player_.x(), 0.0f, player_.z()}, eye, time_);
    frame_.fogDrift = fogDrift_;
    // Carte de lumière : fenêtres et lanternes du monde, autour du point
    // regardé (vue 2D : le centre de l'écran, carré qui couvre l'écran).
    {
        const Vector3 c = config_.view3d ? cameraRig_.target() : view2d_.center();
        const float size = config_.view3d ? 160.0f : std::clamp(view2d_.viewHeight() * 2.4f, 64.0f, 400.0f);
        lightMap_.render(grid_->lights(), Vector2{c.x, c.z}, size, materials_.fire, time_);
        frame_.lightMapRect = lightMap_.rect();
    }
    const float flash = weather_.flash();
    frame_.ambient = Vector3Add(frame_.ambient, Vector3{0.55f * flash, 0.6f * flash, 0.75f * flash});
    frame_.moonColor = Vector3Add(frame_.moonColor, Vector3{1.2f * flash, 1.3f * flash, 1.6f * flash});
    for (const render::LightingUniforms& u : lightingUniforms_) u.apply(frame_);
    water_.rainSplash = rainOn_ ? materials_.rain.splash * weather.rain : 0.0f;
    water_.waveScale = weather.waves;
}

render::Atmosphere::RainFrame App::rainFrame() const {
    const world::WeatherParams& weather = weather_.params();
    render::Atmosphere::RainFrame rain;
    rain.travel = rainTravel_;
    rain.drift = rainDrift_;
    rain.density = weather.rain;
    rain.sizeScale = weather.rainSize;
    rain.slant = rainSlant_;
    return rain;
}

Color App::backgroundColor() const {
    // Fond = couleur du brouillard (le lointain s'y fond sans couture),
    // éclairci pendant un éclair.
    const float flash = weather_.flash();
    const Color fog = materials_.light.fogColor;
    const auto lit = [flash](unsigned char v, float extra) {
        return static_cast<unsigned char>(std::min(255.0f, static_cast<float>(v) + extra * flash));
    };
    return Color{lit(fog.r, 40.0f), lit(fog.g, 45.0f), lit(fog.b, 60.0f), 255};
}

void App::draw() {
    const int width = GetRenderWidth();
    const int height = GetRenderHeight();
    if (config_.view3d) draw3D(width, height);
    else draw2D(width, height);
    const bool titleScreen = menu_.onTitle();
    if (!config_.view3d && !showOverview_ && !inventoryScreen_.isOpen() && !tradeScreen_.isOpen() && !titleScreen) {
        drawEnemyBars();
        // Bulle de parole au-dessus de la tête de l'habitant (fondu en fin de bulle).
        if (speaker_ >= 0 && static_cast<size_t>(speaker_) < villagers_.all().size()) {
            const world::Villager& v = villagers_.all()[static_cast<size_t>(speaker_)];
            const Vector2 head = view2d_.toScreen(Vector3{v.x, island_->heightAt(v.x, v.z) + 2.0f, v.z});
            hud_.drawBubble(speech_, head, std::clamp(speechTime_ / 0.6f, 0.0f, 1.0f));
        }
    }

    if (showAtlas_) {
        const float scale = 0.5f;
        const float side = static_cast<float>(render::GlyphAtlas::kTextureSize) * scale;
        const float x = static_cast<float>(GetScreenWidth()) - side - 10.0f;
        DrawRectangle(static_cast<int>(x), 10, static_cast<int>(side), static_cast<int>(side), BLACK);
        DrawTextureEx(atlas_.texture(), Vector2{x, 10.0f}, 0.0f, scale, WHITE);
    }
    if (!titleScreen) {
        drawHud();
        drawMaps();
    }
    if (!showOverview_ && !config_.overview && !inventoryScreen_.isOpen() && !tradeScreen_.isOpen() && !titleScreen) drawGameHud();
    hud_.drawHurt();
    if (playerDead_) hud_.drawCurtain(std::clamp((deathTime_ - 0.8f) / 2.2f, 0.0f, 1.0f), "Vous êtes mort", deathNote_);
    if (inventoryScreen_.isOpen()) {
        inventoryScreen_.draw(inventory_, items_, vitals_);
        drawInventoryCharacter();
    }
    if (tradeScreen_.isOpen() && trading_ >= 0) {
        tradeScreen_.draw(inventory_, items_, merchants_.all()[static_cast<size_t>(trading_)], items_.merchant.sellRate, inventoryScreen_);
    }
    menu_.draw(settings_);
}

void App::updateMapInput() {
    // Grande carte : molette = zoom autour du curseur, clic gauche glissé =
    // déplacement.
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    const Vector2 mouse = GetMousePosition();
    const float wheel = settings_.controls.wheel();
    if (wheel != 0.0f) {
        const Vector2 before{mapCenter_.x + (mouse.x - 0.5f * sw) * mapMpp_, mapCenter_.y + (mouse.y - 0.5f * sh) * mapMpp_};
        mapMpp_ = std::clamp(mapMpp_ * std::pow(0.8f, wheel), 0.3f, 40.0f);
        mapCenter_ = Vector2{before.x - (mouse.x - 0.5f * sw) * mapMpp_, before.y - (mouse.y - 0.5f * sh) * mapMpp_};
    }
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        const Vector2 d = GetMouseDelta();
        mapCenter_ = Vector2{mapCenter_.x - d.x * mapMpp_, mapCenter_.y - d.y * mapMpp_};
    }
    if (settings_.controls.pressed(Action::MapCenter)) mapCenter_ = Vector2{player_.x(), player_.z()};   // recentrer sur soi
}

void App::openBigMap() {
    // À l'ouverture : toute la carte visible.
    showOverview_ = true;
    if (!island_) return;
    const world::Bounds b = island_->bounds();
    mapMpp_ = std::max((b.x1 - b.x0) / (static_cast<float>(GetScreenWidth()) - 80.0f),
                       (b.z1 - b.z0) / (static_cast<float>(GetScreenHeight()) - 120.0f));
    mapCenter_ = Vector2{0.5f * (b.x0 + b.x1), 0.5f * (b.z0 + b.z1)};
}

void App::drawMaps() {
    if (!island_ || !island_->hasMap() || !worldMap_.ready()) {
        if (showOverview_ || config_.overview) drawOverview();
        return;
    }
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    render::WorldMap::Scene scene;
    scene.island = &*island_;
    scene.places = &places_;
    scene.props = grid_.get();
    scene.explored = &exploration_;
    scene.player = Vector2{player_.x(), player_.z()};
    scene.facing = player_.facing();
    for (const world::Horse& h : herds_.horses()) {
        if (h.tamed) scene.tamed.push_back(Vector2{h.x, h.z});
        else if (std::hypot(h.x - player_.x(), h.z - player_.z()) < 300.0f) scene.wild.push_back(Vector2{h.x, h.z});
    }
    if (showOverview_ || config_.overview) {
        // Grande carte : tout l'écran (marges), zone vue à l'écran.
        if (config_.overview && !showOverview_) {
            // --overview / --map-zoom : ouverte dès le départ.
            showOverview_ = true;
            const world::Bounds b = island_->bounds();
            if (config_.mapZoom > 0.0f) {
                mapMpp_ = config_.mapZoom;
                mapCenter_ = Vector2{player_.x(), player_.z()};
            } else {
                mapMpp_ = std::max((b.x1 - b.x0) / (sw - 80.0f), (b.z1 - b.z0) / (sh - 120.0f));
                mapCenter_ = Vector2{0.5f * (b.x0 + b.x1), 0.5f * (b.z0 + b.z1)};
            }
        }
        DrawRectangle(0, 0, static_cast<int>(sw), static_cast<int>(sh), Color{6, 8, 12, 235});
        const float viewH = cameraRig_.viewHeight(), viewW = viewH * sw / sh;
        scene.cameraView = Rectangle{cameraRig_.target().x - 0.5f * viewW, cameraRig_.target().z - 0.5f * viewH, viewW, viewH};
        render::WorldMap::View view;
        view.screen = Rectangle{40.0f, 60.0f, sw - 80.0f, sh - 120.0f};
        view.center = mapCenter_;
        view.metersPerPixel = mapMpp_;
        worldMap_.draw(view, scene, time_);
        DrawRectangleLinesEx(view.screen, 2.0f, Color{200, 176, 120, 255});
        DrawText("Carte de Tivia", 44, 22, 26, Color{240, 220, 170, 255});
        DrawText("molette : zoom   |   clic glisser : deplacer   |   espace : sur moi   |   M : fermer", 44,
                 static_cast<int>(sh) - 48, 18, Color{200, 190, 170, 255});
        // Échelle.
        const float barMeters = mapMpp_ > 8.0f ? 1000.0f : (mapMpp_ > 2.0f ? 200.0f : 50.0f);
        const float barPx = barMeters / mapMpp_;
        const float bx = sw - 60.0f - barPx, by = sh - 80.0f;
        DrawRectangle(static_cast<int>(bx), static_cast<int>(by), static_cast<int>(barPx), 4, Color{240, 220, 170, 255});
        DrawText(TextFormat("%.0f m", static_cast<double>(barMeters)), static_cast<int>(bx), static_cast<int>(by) - 18, 16,
                 Color{240, 220, 170, 255});
        return;
    }
    if (!showMinimap_) return;
    // Mini-carte : ronde, en haut à droite, centrée sur le joueur, nord en
    // haut, 100 m de rayon.
    const float diameter = std::round(0.34f * sh);
    render::WorldMap::View view;
    view.screen = Rectangle{sw - diameter - 24.0f, 24.0f, diameter, diameter};
    view.center = scene.player;
    view.metersPerPixel = 100.0f / (0.5f * diameter);
    view.circle = true;
    worldMap_.draw(view, scene, time_);
}

void App::drawOverview() const {
    if (overviewTexture_.id == 0 || !island_) return;
    // L'aperçu couvre exactement la grille de la carte (bounds).
    const world::Bounds b = island_->bounds();
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight());
    const float scale = std::min((sw - 60.0f) / static_cast<float>(overviewTexture_.width),
                                 (sh - 60.0f) / static_cast<float>(overviewTexture_.height));
    const float w = overviewTexture_.width * scale, h = overviewTexture_.height * scale;
    const float ox = (sw - w) * 0.5f, oy = (sh - h) * 0.5f;
    DrawRectangle(0, 0, static_cast<int>(sw), static_cast<int>(sh), Color{0, 0, 0, 170});
    DrawTextureEx(overviewTexture_, Vector2{ox, oy}, 0.0f, scale, WHITE);
    auto toScreen = [&](float x, float z) {
        return Vector2{ox + (x - b.x0) / (b.x1 - b.x0) * w, oy + (z - b.z0) / (b.z1 - b.z0) * h};
    };
    // Noms des capitales.
    for (const world::Place& p : places_) {
        if (p.kind != "capital") continue;
        const Vector2 s = toScreen(p.x, p.z);
        DrawText(p.name.c_str(), static_cast<int>(s.x) + 6, static_cast<int>(s.y) - 6, 12, Color{30, 20, 20, 255});
    }
    // Joueur : point blanc cerclé et zone vue à l'écran.
    const Vector2 me = toScreen(player_.x(), player_.z());
    const float viewH = cameraRig_.viewHeight();
    const float viewW = viewH * sw / sh;
    const Vector2 c = toScreen(cameraRig_.target().x, cameraRig_.target().z);
    const float rw = viewW / (b.x1 - b.x0) * w, rh = viewH / (b.z1 - b.z0) * h;
    DrawRectangleLinesEx(Rectangle{c.x - rw * 0.5f, c.y - rh * 0.5f, std::max(rw, 2.0f), std::max(rh, 2.0f)}, 1.0f, WHITE);
    DrawCircleV(me, 6.0f, BLACK);
    DrawCircleV(me, 4.0f, Color{255, 240, 120, 255});
    DrawText("M : fermer la carte", static_cast<int>(ox) + 10, static_cast<int>(oy + h) - 24, 18, WHITE);
}

Vector4 App::seeThrough() const {
    // Centre : à mi-hauteur du joueur ; rayon : 2 m au-dessus (à l'écran,
    // ~1,5 m en vue 2D : tout le personnage).
    const Matrix mvp = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    auto ndc = [&](Vector3 p) {
        const float x = mvp.m0 * p.x + mvp.m4 * p.y + mvp.m8 * p.z + mvp.m12;
        const float y = mvp.m1 * p.x + mvp.m5 * p.y + mvp.m9 * p.z + mvp.m13;
        const float z = mvp.m2 * p.x + mvp.m6 * p.y + mvp.m10 * p.z + mvp.m14;
        const float w = mvp.m3 * p.x + mvp.m7 * p.y + mvp.m11 * p.z + mvp.m15;
        return std::fabs(w) > 1e-6f ? Vector3{x / w, y / w, z / w} : Vector3{0.0f, 0.0f, 1.0f};
    };
    const Vector3 center{player_.x(), player_.y() + 0.9f, player_.z()};
    const Vector3 c = ndc(center);
    const Vector3 top = ndc(Vector3{center.x, center.y + 2.0f, center.z});
    return Vector4{c.x, c.y, c.z, std::fabs(top.y - c.y)};
}

void App::drawTrees(const Camera3D& camera, bool reflection) {
    const Vector2 fade = glyphRenderer_.bladeFade;
    glyphRenderer_.bladeFade = Vector2{0.0f, 0.0f};
    glyphRenderer_.treeSway = materials_.treeSway;
    // Arbres devant le joueur : trou tramé autour de lui (pas dans le reflet).
    glyphRenderer_.seeThrough = reflection ? Vector4{} : seeThrough();
    glyphRenderer_.viewAspect = static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(GetScreenHeight(), 1));
    chunks_.drawTrees(glyphRenderer_, atlas_, camera, time_, reflection);
    glyphRenderer_.seeThrough = Vector4{};
    glyphRenderer_.treeSway = 0.0f;
    glyphRenderer_.bladeFade = fade;
}

void App::draw2D(int width, int height) {
    // Vue « carte » centrée sur la cible de la caméra (qui suit le joueur) ;
    // la molette règle la hauteur de carte visible.
    view2d_.heightScale = std::cos(kSpritePitchDegrees * DEG2RAD);
    view2d_.set(cameraRig_.target(), cameraRig_.viewHeight(), width, height);
    const Camera3D cull = view2d_.cullCamera(cameraRig_.distance());
    const Camera3D board = view2d_.billboardCamera();
    const float ppm = view2d_.pixelsPerMeter();
    // Zones visibles : le relief monte ou descend à l'écran.
    chunks_.settings.heightScale = view2d_.heightScale;
    chunks_.settings.viewCenterY = view2d_.center().y;
    chunks_.update(cull, captureMode_);
    const Vector3 feet{player_.x(), player_.y(), player_.z()};
    // Brouillard : mesuré depuis un point à 6 m au-dessus du centre de
    // l'écran (le bord de l'écran est un peu plus voilé que le centre).
    const Vector3 center = view2d_.center();
    prepareLighting(Vector3{center.x, center.y + 6.0f, center.z}, false);

    // Ombres portées en forme d'objet : lune + lumière ponctuelle qui
    // éclaire le plus le centre de l'écran (feu ou lanterne).
    const int shadowLight = shadowLightAt(center);
    const Vector4 pointLight = shadowLight >= 0 ? frame_.lightPos[static_cast<size_t>(shadowLight)] : Vector4{};
    shadows_.render(view2d_, chunks_, cull, frame_.moonDir, materials_.light.shadowLength, pointLight, width, height);

    // Regard de la vue de trois quarts (vers le nord, incliné de 40°) : celui
    // du sprite du personnage, et celui qui fait briller l'eau.
    const float pitch = kSpritePitchDegrees * DEG2RAD;
    const Vector3 forward{0.0f, -std::sin(pitch), -std::cos(pitch)};
    const Vector3 screenUp{0.0f, std::cos(pitch), -std::sin(pitch)};

    // Barques visibles (refaites à chaque image : elles bougent).
    {
        const float vh = cameraRig_.viewHeight(), aspect = static_cast<float>(width) / static_cast<float>(std::max(height, 1));
        const Rectangle area{center.x - vh * aspect, center.z - 1.5f * vh, 2.0f * vh * aspect, 3.0f * vh};
        boatRenderer_.build(boats_.boats(), *island_, area, time_, boardedBoat_, view2d_.heightScale);
        pickupRenderer_.build(pickups_.all(), *island_, area, time_, pickupHere_, view2d_.heightScale);
        // Chevaux visibles (hors celui qu'on monte) : les plus proches du
        // centre de l'écran, une passe ASCII chacun.
        horsesShown_.clear();
        std::vector<std::pair<float, int>> seen;
        const auto& horses = herds_.horses();
        for (size_t i = 0; i < horses.size(); ++i) {
            const world::Horse& h = horses[i];
            if (static_cast<int>(i) == riddenHorse_ || h.x < area.x - 3.0f || h.x > area.x + area.width + 3.0f || h.z < area.y - 3.0f ||
                h.z > area.y + area.height + 3.0f) continue;
            seen.emplace_back(std::hypot(h.x - center.x, h.z - center.z), static_cast<int>(i));
        }
        std::sort(seen.begin(), seen.end());
        for (size_t k = 0; k < seen.size() && k < horsePasses_.size(); ++k) horsesShown_.push_back(seen[k].second);
        // Squelettes visibles (debout, ou à terre depuis peu), de même.
        enemiesShown_.clear();
        std::vector<std::pair<float, int>> foes;
        const auto& list = enemies_.enemies();
        for (size_t i = 0; i < list.size(); ++i) {
            const world::Enemy& e = list[i];
            if (!e.alive() && e.stateTime > world::EnemyCamps::kCorpseTime) continue;
            if (e.x < area.x - 2.0f || e.x > area.x + area.width + 2.0f || e.z < area.y - 2.0f || e.z > area.y + area.height + 2.0f) continue;
            foes.emplace_back(std::hypot(e.x - center.x, e.z - center.z), static_cast<int>(i));
        }
        std::sort(foes.begin(), foes.end());
        for (size_t k = 0; k < foes.size() && k < enemyPasses_.size(); ++k) enemiesShown_.push_back(foes[k].second);
        // Marchands visibles, de même.
        merchantsShown_.clear();
        std::vector<std::pair<float, int>> sellers;
        const auto& merchants = merchants_.all();
        for (size_t i = 0; i < merchants.size(); ++i) {
            const world::Merchant& m = merchants[i];
            if (m.x < area.x - 2.0f || m.x > area.x + area.width + 2.0f || m.z < area.y - 2.0f || m.z > area.y + area.height + 2.0f) continue;
            sellers.emplace_back(std::hypot(m.x - center.x, m.z - center.z), static_cast<int>(i));
        }
        std::sort(sellers.begin(), sellers.end());
        for (size_t k = 0; k < sellers.size() && k < merchantPasses_.size(); ++k) merchantsShown_.push_back(sellers[k].second);
        // Habitants visibles, de même.
        villagersShown_.clear();
        std::vector<std::pair<float, int>> folk;
        const auto& villagers = villagers_.all();
        for (size_t i = 0; i < villagers.size(); ++i) {
            const world::Villager& v = villagers[i];
            if (v.x < area.x - 2.0f || v.x > area.x + area.width + 2.0f || v.z < area.y - 2.0f || v.z > area.y + area.height + 2.0f) continue;
            folk.emplace_back(std::hypot(v.x - center.x, v.z - center.z), static_cast<int>(i));
        }
        std::sort(folk.begin(), folk.end());
        for (size_t k = 0; k < folk.size() && k < villagerPasses_.size(); ++k) villagersShown_.push_back(folk[k].second);
        villagersHidden_ = static_cast<int>(folk.size()) - static_cast<int>(villagersShown_.size());
    }
    // Hauteurs des barques : absolues (sur l'eau), pas relatives au relief.
    // Pas de fondu des brins (bladeFade) non plus : une barque reste entière au loin.
    auto drawBoats = [this]() {
        const unsigned int relief = glyphRenderer_.heightMap;
        const Vector2 fade = glyphRenderer_.bladeFade;
        glyphRenderer_.heightMap = 0;
        glyphRenderer_.bladeFade = Vector2{0.0f, 0.0f};
        boatRenderer_.draw(glyphRenderer_, atlas_, time_);
        pickupRenderer_.draw(glyphRenderer_, atlas_, time_);   // sacs, herbe de rive : posés sur le relief ici
        glyphRenderer_.heightMap = relief;
        glyphRenderer_.bladeFade = fade;
    };

    // 0. Reflet : la même vue 2D, monde retourné sous le plan de l'eau :
    //    chaque objet est dessiné tête en bas sous sa base. L'eau lit cette
    //    image à sa propre place à l'écran (sans la retourner).
    water_.reflectionFlip = false;
    // À 8 m : le reflet de la lune tombe au tiers bas de l'écran.
    const Vector3 eye = Vector3Subtract(Vector3{center.x, 0.0f, center.z}, Vector3Scale(forward, 8.0f));
    water_.eye2d = Vector4{eye.x, eye.y, eye.z, 1.0f};   // y : hauteur de l'œil au-dessus de l'eau
    // Une seule image de reflet : retournée sous le niveau de l'étendue
    // d'eau la plus proche du centre de l'écran (mer ou lac).
    view2d_.mirrorLevel = island_->waterLevelAt(center.x, center.z);
    water_.beginReflection(cull, width, height);
    view2d_.begin(true);
    chunks_.drawUpright(glyphRenderer_, atlas_, cull, time_, true);
    drawTrees(cull, true);
    drawBoats();
    chunks_.drawStone(stone_, atlas_, cull, true);
    chunks_.drawMoss(glyphRenderer_, atlas_, cull, time_, true);
    // Reflet du personnage : seulement ce qui sort de l'eau (en nageant ou
    // en marchant dans l'eau, le reste est sous la surface).
    const float heroWater = island_->waterLevelAt(feet.x, feet.z);
    hero_.clipBelow = feet.y < heroWater - 0.01f ? heroWater : -1.0e6f;
    hero_.draw(feet, player_.facing(), Vector3Subtract(feet, Vector3Scale(forward, 8.0f)));
    hero_.clipBelow = -1.0e6f;
    {
        std::vector<int> reflected = horsesShown_;
        if (riddenHorse_ >= 0) reflected.push_back(riddenHorse_);
        for (int i : reflected) {
            const world::Horse& h = herds_.horses()[static_cast<size_t>(i)];
            const Vector3 hf = horseFeet(h);
            const float level = island_->waterLevelAt(h.x, h.z);
            poseHorse(h);
            horseModels_[static_cast<size_t>(h.coat) % horseModels_.size()].draw(hf, h.heading, Vector3Subtract(hf, Vector3Scale(forward, 8.0f)),
                                                                                  hf.y < level - 0.01f ? level : -1.0e6f);
        }
    }
    atmosphere_.drawFires(board, lights_, atlas_, time_);
    atmosphere_.drawLampGlows(board, grid_->lights(), lightMap_.rect(), time_);
    atmosphere_.drawHalos(board, frame_);
    view2d_.end();
    water_.endReflection();

    // 1. Personnage : le modèle 3D est vu de trois quarts (caméra fixe
    //    inclinée de 40°, sans perspective, même échelle que la carte), placé
    //    pour que ses pieds tombent à leur place sur la carte. Converti en
    //    ASCII plus bas : c'est un sprite.
    const Vector2 anchor = view2d_.toScreen(feet);
    const float dx = (anchor.x - 0.5f * static_cast<float>(width)) / ppm;
    const float dy = (0.5f * static_cast<float>(height) - anchor.y) / ppm;
    Camera3D sprite{};
    sprite.target = Vector3Subtract(feet, Vector3Add(Vector3{dx, 0.0f, 0.0f}, Vector3Scale(screenUp, dy)));
    sprite.position = Vector3Subtract(sprite.target, Vector3Scale(forward, 30.0f));
    sprite.up = Vector3{0.0f, 1.0f, 0.0f};
    sprite.fovy = view2d_.viewHeight();
    sprite.projection = CAMERA_ORTHOGRAPHIC;
    // Zone d'un sprite à l'écran autour de ses pieds (le personnage fait
    // ~1,4 ppm de haut) : assez grande pour un cavalier, une épée levée, un
    // cheval de profil ou un corps couché. Seule cette zone est traitée.
    const auto spriteRegion = [ppm](Vector2 at) { return Rectangle{at.x - 2.2f * ppm, at.y - 3.0f * ppm, 4.4f * ppm, 4.5f * ppm}; };
    ascii_.region = spriteRegion(anchor);
    ascii_.begin(width, height);
    BeginMode3D(sprite);
    hero_.draw(feet, player_.facing(), Vector3Subtract(feet, Vector3Scale(forward, 8.0f)));
    if (riddenHorse_ >= 0) {   // le cheval monté, dans le même sprite que son cavalier
        const world::Horse& h = herds_.horses()[static_cast<size_t>(riddenHorse_)];
        const Vector3 hf = horseFeet(h);
        const float level = island_->waterLevelAt(h.x, h.z);
        poseHorse(h);
        horseModels_[static_cast<size_t>(h.coat) % horseModels_.size()].draw(hf, h.heading, Vector3Subtract(hf, Vector3Scale(forward, 8.0f)),
                                                                              hf.y < level - 0.01f ? level : -1.0e6f);
    }
    EndMode3D();
    ascii_.end();
    // Chevaux visibles : chacun son sprite, même caméra (placée pour que ses
    // sabots tombent à leur place sur la carte).
    for (size_t k = 0; k < horsesShown_.size(); ++k) {
        const world::Horse& h = herds_.horses()[static_cast<size_t>(horsesShown_[k])];
        const Vector3 hf = horseFeet(h);
        const Vector2 at = view2d_.toScreen(hf);
        const float hx = (at.x - 0.5f * static_cast<float>(width)) / ppm, hy = (0.5f * static_cast<float>(height) - at.y) / ppm;
        Camera3D cam = sprite;
        cam.target = Vector3Subtract(hf, Vector3Add(Vector3{hx, 0.0f, 0.0f}, Vector3Scale(screenUp, hy)));
        cam.position = Vector3Subtract(cam.target, Vector3Scale(forward, 30.0f));
        horsePasses_[k]->region = spriteRegion(at);
        horsePasses_[k]->begin(width, height);
        BeginMode3D(cam);
        poseHorse(h);
        horseModels_[static_cast<size_t>(h.coat) % horseModels_.size()].draw(hf, h.heading, Vector3Subtract(hf, Vector3Scale(forward, 8.0f)));
        EndMode3D();
        horsePasses_[k]->end();
    }
    // Squelettes : de même, chacun son sprite. Mort : couché, puis il
    // s'enfonce dans le sol (rien n'est dessiné sous le sol) et disparaît.
    for (size_t k = 0; k < enemiesShown_.size(); ++k) {
        const world::Enemy& e = enemies_.enemies()[static_cast<size_t>(enemiesShown_[k])];
        const Vector3 ef{e.x, island_->heightAt(e.x, e.z), e.z};
        const Vector2 at = view2d_.toScreen(ef);
        const float ex = (at.x - 0.5f * static_cast<float>(width)) / ppm, ey = (0.5f * static_cast<float>(height) - at.y) / ppm;
        Camera3D cam = sprite;
        cam.target = Vector3Subtract(ef, Vector3Add(Vector3{ex, 0.0f, 0.0f}, Vector3Scale(screenUp, ey)));
        cam.position = Vector3Subtract(cam.target, Vector3Scale(forward, 30.0f));
        constexpr float kSinkStart = world::EnemyCamps::kCorpseTime - world::EnemyCamps::kSinkTime;
        const float sink = e.alive() ? 0.0f : 0.9f * std::clamp((e.stateTime - kSinkStart) / world::EnemyCamps::kSinkTime, 0.0f, 1.0f);
        const float clip = e.alive() ? -1.0e6f : ef.y - 0.02f;
        // Bond : un arc au-dessus du sol (jusqu'à 0,5 m au milieu).
        const float lift = e.mode == world::Enemy::Mode::Leap
                               ? 0.5f * std::sin(PI * std::clamp(e.stateTime / world::EnemyCamps::kLeapTime, 0.0f, 1.0f))
                               : 0.0f;
        const Vector3 drawn{ef.x, ef.y - sink + lift, ef.z}, view = Vector3Subtract(ef, Vector3Scale(forward, 8.0f));
        enemyPasses_[k]->region = spriteRegion(at);
        enemyPasses_[k]->begin(width, height);
        BeginMode3D(cam);
        poseEnemy(e);
        if (world::isBeast(e.kind)) {
            render::AnimalModel& beast = beastModels_[static_cast<size_t>(e.kind) - world::kSkeletonKinds];
            beast.selfLight = materials_.enemies.selfLight;
            beast.draw(drawn, e.heading, view, clip);
        } else {
            render::CharacterModel& model = enemyModels_[static_cast<size_t>(e.kind)];
            model.selfLight = materials_.enemies.selfLight;
            model.clipBelow = clip;
            model.draw(drawn, e.heading, view);
            model.clipBelow = -1.0e6f;
        }
        EndMode3D();
        enemyPasses_[k]->end();
    }
    // Habitants : de même (repos ou marche selon leur vitesse).
    for (size_t k = 0; k < villagersShown_.size(); ++k) {
        const world::Villager& v = villagers_.all()[static_cast<size_t>(villagersShown_[k])];
        render::CharacterModel& model = villagerModels_[static_cast<size_t>(v.look) % villagerModels_.size()];
        const Vector3 vf{v.x, island_->heightAt(v.x, v.z), v.z};
        const Vector2 at = view2d_.toScreen(vf);
        const float vx = (at.x - 0.5f * static_cast<float>(width)) / ppm, vy = (0.5f * static_cast<float>(height) - at.y) / ppm;
        Camera3D cam = sprite;
        cam.target = Vector3Subtract(vf, Vector3Add(Vector3{vx, 0.0f, 0.0f}, Vector3Scale(screenUp, vy)));
        cam.position = Vector3Subtract(cam.target, Vector3Scale(forward, 30.0f));
        villagerPasses_[k]->region = spriteRegion(at);
        villagerPasses_[k]->begin(width, height);
        BeginMode3D(cam);
        // Ce qu'il tient : le garde son épée (chargée une fois) ; un voyageur
        // une chope, un mage son bâton, les autres rien.
        if (v.role != world::VillagerRole::Guard) {
            model.hold(0, v.role == world::VillagerRole::Traveler ? "mug" : (v.look == 3 ? "staff" : ""));
        }
        const bool swinging = v.swing >= 0.0f;
        model.pose(v.speed, world::Player::kWalkSpeed, world::Player::kRunSpeed, v.idleTime, v.stride,
                   swinging ? render::CharacterModel::Act::Attack : render::CharacterModel::Act::None,
                   swinging ? v.swing / world::Villagers::kSwingTime : 0.0f);
        model.draw(vf, v.heading, Vector3Subtract(vf, Vector3Scale(forward, 8.0f)));
        EndMode3D();
        villagerPasses_[k]->end();
    }
    // Marchands : de même, au repos, face au sud.
    for (size_t k = 0; k < merchantsShown_.size(); ++k) {
        const world::Merchant& m = merchants_.all()[static_cast<size_t>(merchantsShown_[k])];
        render::CharacterModel& model = merchantModels_[static_cast<size_t>(m.look) % merchantModels_.size()];
        const Vector3 mf{m.x, island_->heightAt(m.x, m.z), m.z};
        const Vector2 at = view2d_.toScreen(mf);
        const float mx = (at.x - 0.5f * static_cast<float>(width)) / ppm, my = (0.5f * static_cast<float>(height) - at.y) / ppm;
        Camera3D cam = sprite;
        cam.target = Vector3Subtract(mf, Vector3Add(Vector3{mx, 0.0f, 0.0f}, Vector3Scale(screenUp, my)));
        cam.position = Vector3Subtract(cam.target, Vector3Scale(forward, 30.0f));
        merchantPasses_[k]->region = spriteRegion(at);
        merchantPasses_[k]->begin(width, height);
        BeginMode3D(cam);
        model.pose(0.0f, world::Player::kWalkSpeed, world::Player::kRunSpeed, time_ + 7.0f * world::unitFloat(m.seed), 0.0f,
                   render::CharacterModel::Act::None, 0.0f);
        model.draw(mf, m.heading, Vector3Subtract(mf, Vector3Scale(forward, 8.0f)));
        EndMode3D();
        merchantPasses_[k]->end();
    }

    // 2. Rochers et colonnes : rendus dans la vue 2D dans une image cachée
    //    (couleur du symbole + ton + profondeur, sans mélange), convertis en
    //    lignes de texte plus bas.
    stoneText_.begin(width, height);
    rlDisableColorBlend();   // le ton est dans l'alpha : pas de mélange
    stone_.textMode = true;
    view2d_.begin();
    chunks_.drawStone(stone_, atlas_, cull, false);
    view2d_.end();
    stone_.textMode = false;
    rlEnableColorBlend();
    stoneText_.end();

    // 3. La carte.
    ClearBackground(backgroundColor());
    // Relief : sous-couche opaque, un peu repoussée vers le fond (les glyphes
    // posés dessus passent devant). Elle cache ce qui est derrière la colline.
    view2d_.begin(false, 0.05f);
    chunks_.drawUnderlay(cull, backgroundColor());
    view2d_.end();
    view2d_.begin();
    // Couches au sol (eau, sable, herbe couchée) : sans écrire de
    // profondeur, elles restent derrière tout ce qui a de la hauteur.
    rlDisableDepthMask();
    water_.draw(atlas_, time_);
    glyphRenderer_.shadowMap = shadows_.texture();
    glyphRenderer_.shadowLight = shadowLight;
    glyphRenderer_.shadowStrength = materials_.light.shadowStrength;
    chunks_.drawFlat(glyphRenderer_, atlas_, cull, time_);
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    // Ce qui a de la hauteur : la profondeur range tout du nord au sud.
    chunks_.drawUpright(glyphRenderer_, atlas_, cull, time_, false);
    drawTrees(cull, false);   // le pied des troncs reçoit les ombres portées
    drawBoats();
    // Silhouettes pleines des arbres, un peu en retrait : elles bouchent les
    // trous entre les aiguilles et cachent ce qui passe derrière le tronc.
    view2d_.end();
    view2d_.begin(false, 0.05f);
    if (treeFillShader_.id != 0) {
        const Vector4 st = seeThrough();
        const float aspect = static_cast<float>(width) / static_cast<float>(std::max(height, 1));
        SetShaderValue(treeFillShader_, GetShaderLocation(treeFillShader_, "seeThrough"), &st, SHADER_UNIFORM_VEC4);
        SetShaderValue(treeFillShader_, GetShaderLocation(treeFillShader_, "viewAspect"), &aspect, SHADER_UNIFORM_FLOAT);
    }
    chunks_.drawTreeFill(cull, treeFillShader_);
    view2d_.end();
    view2d_.begin();
    glyphRenderer_.shadowMap = 0;   // la mousse et la suite : pas d'ombre portée
    glyphRenderer_.shadowLight = -1;
    // Pierre : grille de texte accrochée à la carte (ancre = origine du
    // monde à l'écran), cases de taille fixe sur la carte ([stone] text_cell).
    stoneText_.drawCells(atlas_, view2d_.toScreen(Vector3{0.0f, 0.0f, 0.0f}),
                         Vector2Scale(materials_.stone.textCell, ppm));
    chunks_.drawMoss(glyphRenderer_, atlas_, cull, time_, false);
    // Personnage : sprite à la profondeur de ses pieds (l'herbe plus au sud
    // passe devant ses jambes, celle plus au nord derrière lui).
    // Dans l'eau (pieds sous la surface) : rien sous la ligne de flottaison,
    // l'eau dessinée avant se voit à la place des jambes.
    ascii_.forcedDepth = view2d_.depthOf(feet);
    if (hero_.dead()) {   // couché : profondeur du bout du corps le plus proche (comme les squelettes)
        for (float along : {-1.4f, 1.4f}) {
            const float bx = feet.x + std::sin(player_.facing()) * along, bz = feet.z + std::cos(player_.facing()) * along;
            ascii_.forcedDepth = std::min(ascii_.forcedDepth, view2d_.depthOf(Vector3{bx, island_->heightAt(bx, bz), bz}));
        }
    }
    const float waterLevel = island_->waterLevelAt(feet.x, feet.z);
    ascii_.clipBelowY = feet.y < waterLevel - 0.01f ? view2d_.toScreen(Vector3{feet.x, waterLevel, feet.z}).y : -1.0f;
    // Taille des cases : le personnage garde ~22 lignes de symboles quelle
    // que soit la distance (de loin, cases plus petites, jusqu'à 4 px de
    // haut), sans dépasser la taille normale (8 px pour 720 lignes) de près.
    // Petites cases : fond plus clair, la silhouette reste lisible.
    const float screenScale = static_cast<float>(height) / 720.0f;
    const float spritePx = ppm * 1.4f;   // hauteur du personnage à l'écran
    const float normalCell = ascii_.cellPixels.y * screenScale;
    const float cellH = std::clamp(spritePx / 22.0f, std::min(4.0f, normalCell), normalCell);
    const float small = std::clamp((normalCell - cellH) / std::max(normalCell - 4.0f, 1.0f), 0.0f, 1.0f);
    ascii_.backgroundScale = 0.16f + 0.3f * small;
    ascii_.drawCells(atlas_, Vector2{std::floor(anchor.x + 0.5f), std::floor(anchor.y + 0.5f)},
                     Vector2{cellH * ascii_.cellPixels.x / ascii_.cellPixels.y, cellH});
    ascii_.backgroundScale = 0.16f;
    ascii_.forcedDepth = -1.0f;
    ascii_.clipBelowY = -1.0f;
    // Chevaux : même taille de cases, chacun à la profondeur de ses sabots ;
    // dans l'eau, rien sous la surface.
    for (size_t k = 0; k < horsesShown_.size(); ++k) {
        const world::Horse& h = herds_.horses()[static_cast<size_t>(horsesShown_[k])];
        const Vector3 hf = horseFeet(h);
        const float level = island_->waterLevelAt(h.x, h.z);
        render::AsciiPass& pass = *horsePasses_[k];
        pass.forcedDepth = view2d_.depthOf(hf);
        pass.clipBelowY = hf.y < level - 0.01f ? view2d_.toScreen(Vector3{hf.x, level, hf.z}).y : -1.0f;
        pass.backgroundScale = 0.16f + 0.3f * small;
        const Vector2 at = view2d_.toScreen(hf);
        pass.drawCells(atlas_, Vector2{std::floor(at.x + 0.5f), std::floor(at.y + 0.5f)},
                       Vector2{cellH * pass.cellPixels.x / pass.cellPixels.y, cellH});
    }
    // Squelettes : même taille de cases, à la profondeur de leurs pieds.
    // Couché : à celle du bout du corps le plus proche de la caméra (sinon
    // l'herbe devant ses pieds recouvre le reste du corps).
    for (size_t k = 0; k < enemiesShown_.size(); ++k) {
        const world::Enemy& e = enemies_.enemies()[static_cast<size_t>(enemiesShown_[k])];
        const Vector3 ef{e.x, island_->heightAt(e.x, e.z), e.z};
        render::AsciiPass& pass = *enemyPasses_[k];
        pass.forcedDepth = view2d_.depthOf(ef);
        if (!e.alive()) {
            for (float along : {-1.4f, 1.4f}) {
                const float bx = e.x + std::sin(e.heading) * along, bz = e.z + std::cos(e.heading) * along;
                pass.forcedDepth = std::min(pass.forcedDepth, view2d_.depthOf(Vector3{bx, island_->heightAt(bx, bz), bz}));
            }
        }
        pass.clipBelowY = -1.0f;
        pass.backgroundScale = 0.16f + 0.3f * small;
        const Vector2 at = view2d_.toScreen(ef);
        pass.drawCells(atlas_, Vector2{std::floor(at.x + 0.5f), std::floor(at.y + 0.5f)},
                       Vector2{cellH * pass.cellPixels.x / pass.cellPixels.y, cellH});
    }
    // Habitants : à la profondeur de leurs pieds.
    for (size_t k = 0; k < villagersShown_.size(); ++k) {
        const world::Villager& v = villagers_.all()[static_cast<size_t>(villagersShown_[k])];
        const Vector3 vf{v.x, island_->heightAt(v.x, v.z), v.z};
        render::AsciiPass& pass = *villagerPasses_[k];
        pass.forcedDepth = view2d_.depthOf(vf);
        pass.clipBelowY = -1.0f;
        pass.backgroundScale = 0.16f + 0.3f * small;
        const Vector2 at = view2d_.toScreen(vf);
        pass.drawCells(atlas_, Vector2{std::floor(at.x + 0.5f), std::floor(at.y + 0.5f)},
                       Vector2{cellH * pass.cellPixels.x / pass.cellPixels.y, cellH});
    }
    // Marchands : à la profondeur de leurs pieds.
    for (size_t k = 0; k < merchantsShown_.size(); ++k) {
        const world::Merchant& m = merchants_.all()[static_cast<size_t>(merchantsShown_[k])];
        const Vector3 mf{m.x, island_->heightAt(m.x, m.z), m.z};
        render::AsciiPass& pass = *merchantPasses_[k];
        pass.forcedDepth = view2d_.depthOf(mf);
        pass.clipBelowY = -1.0f;
        pass.backgroundScale = 0.16f + 0.3f * small;
        const Vector2 at = view2d_.toScreen(mf);
        pass.drawCells(atlas_, Vector2{std::floor(at.x + 0.5f), std::floor(at.y + 0.5f)},
                       Vector2{cellH * pass.cellPixels.x / pass.cellPixels.y, cellH});
    }
    atmosphere_.drawFires(board, lights_, atlas_, time_);
    if (rainOn_) {
        // Vue 2D : gouttes étirées en traits qui tombent vers le bas de
        // l'écran, pas de rétrécissement près de la « caméra ».
        render::Atmosphere::RainFrame rain = rainFrame();
        rain.stretch = materials_.rain.stretch2d;
        rain.nearFade = false;
        // Tout l'écran, quelle que soit sa forme et le zoom. Une goutte à la
        // hauteur y s'affiche plus haut : on couvre aussi d'autant vers le sud.
        const float halfW = 0.5f * view2d_.viewHeight() * static_cast<float>(width) / static_cast<float>(height) + 1.0f;
        const float halfH = 0.5f * view2d_.viewHeight() + 1.0f;
        const float fallReach = view2d_.heightScale * materials_.rain.areaHeight;
        rain.cover = Rectangle{center.x - halfW, center.z - halfH, 2.0f * halfW, 2.0f * halfH + fallReach};
        // Volume de pluie autour du centre de l'écran (caméra libre comprise).
        // Le volume de pluie part du sol sous le centre de l'écran (relief).
        atmosphere_.drawRain(board, Vector3{center.x, island_->heightAt(center.x, center.z), center.z}, atlas_, time_,
                             rain);
    }
    atmosphere_.drawLampGlows(board, grid_->lights(), lightMap_.rect(), time_);
    atmosphere_.drawHalos(board, frame_);
    view2d_.end();
}

void App::draw3D(int width, int height) {
    chunks_.settings.heightScale = 0.0f;   // vue 3D : choix des zones par la caméra en perspective
    const Camera3D camera = cameraRig_.camera();
    const Camera3D detail = detailCamera();   // = camera avec l'angle de référence
    // Zones de sol : choix, génération en arrière-plan, envoi au GPU. En
    // capture, on attend chaque zone (images reproductibles).
    chunks_.update(detail, captureMode_);
    // Dans l'eau peu profonde, le personnage s'enfonce : ses jambes passent
    // sous la surface (cachées par l'eau, qui est opaque).
    const Vector3 feet{player_.x(), player_.y(), player_.z()};
    prepareLighting(detail.position, true);

    // 0. Reflet : ce qui dépasse de l'eau, vu par la caméra miroir.
    water_.reflectionFlip = true;
    water_.eye2d = Vector4{};
    const float mirrorLevel = island_->waterLevelAt(feet.x, feet.z);
    const Camera3D mirror = water_.beginReflection(camera, width, height, mirrorLevel);
    BeginMode3D(mirror);
    chunks_.drawUpright(glyphRenderer_, atlas_, mirror, time_, true);
    drawTrees(mirror, true);
    chunks_.drawStone(stone_, atlas_, mirror, true);
    chunks_.drawMoss(glyphRenderer_, atlas_, mirror, time_, true);
    hero_.draw(feet, player_.facing(),
               Vector3{detail.position.x, 2.0f * mirrorLevel - detail.position.y, detail.position.z});
    atmosphere_.drawFires(mirror, lights_, atlas_, time_);
    atmosphere_.drawHalos(mirror, frame_);
    EndMode3D();
    water_.endReflection();

    // 1. Personnage rendu en 3D dans l'image cachée, avec la même caméra.
    ascii_.begin(width, height);
    BeginMode3D(camera);
    hero_.draw(feet, player_.facing(), detail.position);
    EndMode3D();
    ascii_.end();

    // 2. Scène : eau, sol, puis personnage converti en symboles. La grille du
    //    personnage est ancrée sur la projection de ses pieds à l'écran.
    ClearBackground(backgroundColor());
    Vector2 anchor = GetWorldToScreenEx(feet, camera, width, height);
    anchor.x = std::floor(anchor.x + 0.5f);
    anchor.y = std::floor(anchor.y + 0.5f);
    BeginMode3D(camera);
    chunks_.drawUnderlay(detail, backgroundColor());   // relief opaque (cache ce qui est derrière)
    water_.draw(atlas_, time_);
    // Zones visibles : choisies depuis la caméra de référence (plus large).
    chunks_.drawFlat(glyphRenderer_, atlas_, detail, time_);
    chunks_.drawUpright(glyphRenderer_, atlas_, detail, time_, false);
    drawTrees(detail, false);
    chunks_.drawStone(stone_, atlas_, detail, false);
    chunks_.drawMoss(glyphRenderer_, atlas_, detail, time_, false);
    ascii_.draw(atlas_, anchor);
    atmosphere_.drawFires(camera, lights_, atlas_, time_);
    if (rainOn_) atmosphere_.drawRain(camera, Vector3{player_.x(), 0.0f, player_.z()}, atlas_, time_, rainFrame());
    atmosphere_.drawLampGlows(camera, grid_->lights(), lightMap_.rect(), time_);
    atmosphere_.drawHalos(camera, frame_);
    EndMode3D();
}

void App::drawHud() const {
    if (!settings_.showDebug) return;   // infos techniques (menu > Graphismes)
    const Color text{170, 190, 230, 255};
    const Color dim{110, 125, 160, 255};

    // La police par défaut de raylib ne contient que l'ASCII : pas d'accents.
    DrawRectangle(10, 10, 640, 170, Color{0, 0, 0, 150});
    DrawText("glyph engine - zones, jump, weather", 20, 18, 24, text);
    const double fps = frameMs_ > 0.0f ? 1000.0 / static_cast<double>(frameMs_) : 0.0;
    DrawText(TextFormat("%.0f FPS  |  %.2f ms/frame  |  vsync %s", fps,
                        static_cast<double>(frameMs_), IsWindowState(FLAG_VSYNC_HINT) ? "on" : "off"),
             20, 48, 20, GREEN);
    DrawText(TextFormat("%d glyphs  |  chunks %d (L0 %d, L1 %d, L2 %d, pending %d)  |  %d prop cells",
                        chunks_.glyphCount() + chunks_.mossCount(), chunks_.chunkCount(), chunks_.lodCount(0),
                        chunks_.lodCount(1), chunks_.lodCount(2), chunks_.pendingCount(), grid_->cachedCells()),
             20, 70, 18, dim);
    DrawText(TextFormat("GPU: %s", gpuName_.c_str()), 20, 90, 18, dim);
    DrawText(TextFormat("player %.1f m/s  |  in water %.2f m%s  |  %s view, camera %s%s", static_cast<double>(player_.speed()),
                        static_cast<double>(player_.distanceIntoWater(*island_)), player_.swimming() ? " (swimming)" : "", config_.view3d ? "3D" : "2D",
                        cameraRig_.follow ? "follow" : "free", config_.autopilot ? "  |  autopilot" : ""),
             20, 110, 18, dim);
    // Lieu le plus proche (carte) : nom, sorte, distance.
    const world::Place* nearest = nullptr;
    float nearestDistance = 3000.0f;
    for (const world::Place& p : places_) {
        const float d = std::hypot(p.x - player_.x(), p.z - player_.z());
        if (d < nearestDistance) {
            nearestDistance = d;
            nearest = &p;
        }
    }
    const char* near = nearest ? TextFormat("  |  near %s (%s, %.0f m)", nearest->name.c_str(), nearest->kind.c_str(),
                                            static_cast<double>(nearestDistance))
                               : "";
    DrawText(TextFormat("lights %d  |  rain %s (R)  |  lantern %s (L)  |  boat glyphs %d%s", frame_.lightCount, rainOn_ ? "on" : "off",
                        lanternOn_ ? "on" : "off", boatRenderer_.glyphCount(), near),
             20, 130, 18, dim);
    if (weather_.inTransition()) {
        DrawText(TextFormat("weather: %s -> %s (%.0f%%)  |  T: next", world::Weather::name(weather_.current()),
                            world::Weather::name(weather_.target()), 100.0 * static_cast<double>(weather_.transitionProgress())),
                 20, 150, 18, dim);
    } else {
        DrawText(TextFormat("weather: %s  |  T: next", world::Weather::name(weather_.current())), 20, 150, 18, dim);
    }
}

}  // namespace core
