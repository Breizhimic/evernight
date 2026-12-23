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
#include "world/streets.h"

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cctype>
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
// Rafale qui montre le chemin : durée, chemin suivi derrière et devant soi (m),
// vie et longueur d'un trait d'air.
constexpr float kGustTime = 5.0f, kStreakLife = 2.4f, kStreakLength = 5.0f;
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
    "≈∼∽≋∴∵∷⋯∘∙√∫∂∇⌒ϟψλΩ♣♠♦♥"
    "⚒✝♞⚜⚖⚓❦";   // enseignes des bâtiments de métier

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
constexpr float kDodgeSafe = 0.7f;           // part de l'esquive pendant laquelle aucun coup ne touche (0,35 s)
constexpr float kParryTime = 0.25f;          // s : bouclier levé depuis moins longtemps, la parade sonne l'ennemi
constexpr float kParryRest = 0.4f;           // s de bouclier baissé avant de pouvoir le refaire (lever sans cesse ne suffit pas)
constexpr float kParryStun = 1.4f;           // s : ennemi sonné
constexpr float kChargedBlow = 2.0f;         // dégâts d'un coup chargé (il coûte aussi l'endurance de deux coups)
constexpr float kRiposteTime = 1.0f;         // s après une parade juste à temps pour riposter
constexpr float kRiposteBlow = 1.5f;         // dégâts de chacun de ses deux coups
constexpr float kBellLift = 0.2f;            // s : le bras se lève, puis la cloche à main sonne
constexpr float kRiddleTime = 120.0f;       // s : l'énigme pas trouvée, un indice
constexpr float kTrialGround = 25.0f;       // m : les morts du lieu d'une épreuve
constexpr float kTrialLeave = 45.0f;        // m : plus loin, le siège ou les morts sans repos sont à refaire
constexpr float kBellSpeed = 12.0f;          // m/s : son onde
constexpr float kBellStun = 3.0f;            // s : guerrier ou chef sonné par elle
constexpr float kArmorScale = 30.0f;         // dégâts reçus x 30 / (30 + armure) : 20 d'armure -> 60 %
constexpr float kRespawnDelay = 4.5f;        // s entre la mort et le retour
constexpr float kPoisonTime = 4.0f;          // s de venin après une morsure d'araignée
constexpr float kPoisonDamage = 2.0f;        // vie perdue par seconde de venin
constexpr float kHerbsPerKm2 = 120.0f;       // touffes d'herbe de rive (densité de tirage, voir Pickups::placeHerbs)
constexpr float kDropTime = 900.0f;          // s : un sac jeté reste là plus longtemps que celui d'un ennemi
constexpr float kPickupReach = 1.6f;         // m : on ramasse ce qui est à portée de main
constexpr float kTalkReach = 2.0f;           // m : on parle à un marchand ou à un habitant
constexpr float kRingReach = 60.0f;          // m : la Première Cloche sonne près de la cible du dernier chapitre

// 0 hors des heures [from, to], 1 dedans ; fondu adouci de `fade` h avant et après.
float hourWindow(float hour, float from, float to, float fade) {
    const float t = std::clamp(std::min((hour - (from - fade)) / fade, (to + fade - hour) / fade), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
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
        "  --route <lieu | x,z>        itineraire trace des le depart\n"
        "  --travel <lieu>             voyage vers ce lieu a 1 s\n"
        "  --reveal-all                toute la carte exploree (essais)\n"
        "  --map-zoom <m/px>           grande carte ouverte a ce zoom, centree sur le joueur\n"
        "  --map-darkness <0..1>       ambiance de la carte : 0 claire, 1 nuit\n"
        "  --scene <id>                cinematique de scenes.ini jouee au depart (ex. bell_silent)\n"
        "  --train                     exercice de combat au depart, ses lecons se ferment seules\n"
        "  --menu <page>               menu ouvert au depart (main, settings, graphics, sound, controls, save, load)\n"
        "  --inventory                 inventaire ouvert au depart\n"
        "  --vitals <v,m,e>            vie, mana, endurance de depart (captures)\n"
        "  --swim-pose                 essai : animations de nage meme sur la terre\n"
        "  --boat                      depart assis dans la barque la plus proche\n"
        "  --horse                     depart sur le cheval le plus proche\n"
        "  --interact-at <s,s...>      essai : appuie sur Interagir a ces instants\n"
        "  --attack-at <s,s...>        essai : appuie sur Attaquer a ces instants\n"
        "  --charge-at <s,s...>        essai : tient Attaquer 1 s a ces instants\n"
        "  --dodge-at <s,s...>         essai : esquive a ces instants\n"
        "  --block-at <s,s...>         essai : leve le bouclier 1 s a ces instants\n"
        "  --ring-at <s,s...>          essai : sonne la cloche a main a ces instants\n"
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
        "  --hour <h>                  heure de depart, 0 a 24 (crepuscule vers 12 h)\n"
        "  --record <dossier>          enregistre 15 images/s pendant --seconds, quitte\n"
        "  --async-chunks              capture : le sol se charge sans attendre, comme en jeu\n"
        "  --no-aa                     sans MSAA ni bords adoucis\n"
        "  --no-vsync                  images aussi vite que possible\n"
        "  --help                      affiche cette aide\n",
        static_cast<double>(AppConfig{}.screenshotSeconds));
}

// Voix de chaque sorte d'ennemi : son cri (il voit le joueur, il attaque), sa
// plainte sous les coups, la dernière, et le bruit de sa morsure. seen, strike,
// hurt, dying : leurs volumes ; fall : hauteur de la dernière plainte.
struct EnemyVoice {
    Sfx shout, cry, last, bite;
    float seen, strike, hurt, dying, fall;
};
const EnemyVoice& voiceOf(world::EnemyKind kind) {
    static constexpr EnemyVoice kBones{Sfx::SkeletonRattle, Sfx::SkeletonRattle, Sfx::SkeletonCollapse, Sfx::HitFlesh, 0.8f, 0.6f, 0.8f, 0.6f, 1.0f};
    static constexpr EnemyVoice kVoices[world::kEnemyKinds] = {
        kBones, kBones, kBones,
        {Sfx::CultistShout, Sfx::CultistHurt, Sfx::CultistDeath, Sfx::HitFlesh, 0.6f, 0.45f, 0.8f, 0.8f, 1.0f},
        {Sfx::WolfGrowl, Sfx::WolfHurt, Sfx::WolfDie, Sfx::WolfBite, 0.8f, 0.55f, 0.75f, 0.8f, 1.0f},
        {Sfx::SpiderHiss, Sfx::SpiderHurt, Sfx::SpiderDie, Sfx::SpiderBite, 0.8f, 0.6f, 0.8f, 0.9f, 1.0f},
        {Sfx::BoarGrunt, Sfx::BoarSqueal, Sfx::BoarSqueal, Sfx::HitFlesh, 1.0f, 0.85f, 0.9f, 0.95f, 0.82f},
        {Sfx::BearRoar, Sfx::BearGroan, Sfx::BearGroan, Sfx::HitFlesh, 1.0f, 0.75f, 0.85f, 1.0f, 0.82f},
        {Sfx::PantherSnarl, Sfx::PantherCry, Sfx::PantherCry, Sfx::WolfBite, 0.6f, 0.45f, 0.5f, 0.6f, 0.8f},
    };
    return kVoices[static_cast<size_t>(kind)];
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
        if (std::strcmp(arg, "--route") == 0 && hasValue) {
            config.routeTo = argv[++i];
            continue;
        }
        if (std::strcmp(arg, "--travel") == 0 && hasValue) {
            config.travelTo = argv[++i];
            continue;
        }
        if (std::strcmp(arg, "--scene") == 0 && hasValue) {
            config.scene = argv[++i];
            continue;
        }
        if (std::strcmp(arg, "--train") == 0) {
            config.train = true;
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
        std::vector<float>* const presses = std::strcmp(arg, "--interact-at") == 0 ? &config.interactAt
                                            : std::strcmp(arg, "--attack-at") == 0 ? &config.attackAt
                                            : std::strcmp(arg, "--charge-at") == 0 ? &config.chargeAt
                                            : std::strcmp(arg, "--dodge-at") == 0  ? &config.dodgeAt
                                            : std::strcmp(arg, "--block-at") == 0  ? &config.blockAt
                                            : std::strcmp(arg, "--ring-at") == 0   ? &config.ringAt
                                                                                   : nullptr;
        if (presses != nullptr && hasValue) {
            // Une ou plusieurs dates : 0.5,2
            std::vector<float>& dates = *presses;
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
        if (std::strcmp(arg, "--hour") == 0 && hasValue) {
            config.hour = std::fmod(std::max(std::strtof(argv[++i], nullptr), 0.0f), 24.0f);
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
    appliedVsync_ = settings_.vsync;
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
        if (!loadGame(config_.loadSlot)) {
            TraceLog(LOG_WARNING, "SAVE: [%s] cannot be loaded", saveSlotPath(config_.loadSlot).c_str());
            gameStarted_ = !savesEnabled_;   // l'écran titre, plutôt qu'une partie neuve qui prendrait la place de l'automatique
        }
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
        if (savesEnabled_) saveGame(-1);   // la partie neuve : reprise après la fin du jeu (returnToTitle)
    }
    if (config_.openInventory) openInventory();
    if (!config_.routeTo.empty()) {
        // --route : un lieu, ou x,z.
        char* end = nullptr;
        const float gx = std::strtof(config_.routeTo.c_str(), &end);
        if (const world::Place* p = world::findPlace(places_, config_.routeTo)) setRoute(Vector2{p->x, p->z});
        else if (end != nullptr && *end == ',') setRoute(Vector2{gx, std::strtof(end + 1, nullptr)});
        else TraceLog(LOG_WARNING, "ROUTE: --route: no place named '%s'", config_.routeTo.c_str());
    }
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
        update(captureMode ? kFixedDt : std::min(GetFrameTime(), 0.1f));   // fenêtre déplacée, chargement : le monde ne saute pas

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
    treeText_.softEdges = soft;
    for (auto& pass : animalPasses_) pass->softEdges = soft;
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
        if (IsWindowMaximized()) RestoreWindow();
        SetWindowSize(settings_.windowWidth, settings_.windowHeight);
        const int m = GetCurrentMonitor();
        const Vector2 origin = GetMonitorPosition(m);
        SetWindowPosition(static_cast<int>(origin.x) + (GetMonitorWidth(m) - settings_.windowWidth) / 2,
                          static_cast<int>(origin.y) + (GetMonitorHeight(m) - settings_.windowHeight) / 2);
    }
    if (settings_.vsync != appliedVsync_) {
        appliedVsync_ = settings_.vsync;
        if (settings_.vsync) SetWindowState(FLAG_VSYNC_HINT);
        else ClearWindowState(FLAG_VSYNC_HINT);
    }
    SetTargetFPS(settings_.fpsLimit);
    // Bords adoucis : il leur faut le MSAA, choisi à l'ouverture de la fenêtre.
    setSoftEdges(settings_.antialias && msaaActive_);
    if (!villagerPasses_.empty() && static_cast<int>(villagerPasses_.size()) != settings_.villagersShown) loadPasses(villagerPasses_, settings_.villagersShown);
    audio_.setVolumes(settings_.masterVolume / 100.0f, settings_.musicVolume / 100.0f, settings_.effectsVolume / 100.0f,
                      settings_.ambienceVolume / 100.0f, settings_.creaturesVolume / 100.0f);
}

void App::loadPasses(std::vector<std::unique_ptr<render::AsciiPass>>& passes, int count) {
    for (auto& pass : passes) pass->unload();
    passes.clear();
    for (int i = 0; i < count; ++i) {
        auto pass = std::make_unique<render::AsciiPass>();
        if (!pass->load(dataPath("shaders/ascii.vs"), dataPath("shaders/ascii.fs"), atlas_)) break;
        pass->softEdges = settings_.antialias && msaaActive_;
        passes.push_back(std::move(pass));
    }
}

void App::saveSettings() {
    if (!settingsFile_) return;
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
                      settings_.ambienceVolume / 100.0f, settings_.creaturesVolume / 100.0f);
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
    if (!lore_.load(editableDataPath("assets/data/lore.ini"))) TraceLog(LOG_WARNING, "LORE: lore.ini missing");
    if (!quests_.load(editableDataPath("assets/data/quests.ini"))) TraceLog(LOG_WARNING, "QUEST: quests.ini missing");
    if (!quests_.loadStory(editableDataPath("assets/data/story.ini"))) TraceLog(LOG_WARNING, "QUEST: story.ini missing or empty");
    if (!cinema_.load(editableDataPath("assets/data/scenes.ini"))) TraceLog(LOG_WARNING, "SCENE: scenes.ini missing or empty");
    if (!dialog_.load(dataPath("assets/fonts/DejaVuSansMono.ttf")) || !journal_.load(dataPath("assets/fonts/DejaVuSansMono.ttf"))) {
        TraceLog(LOG_WARNING, "QUEST: dialog font missing");
    }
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
                    render::loadShaderWithIncludes(dataPath("shaders/character.vs"), dataPath("shaders/character.fs")), true)) {
        return false;
    }
    // Équipement visible : pièces d'armure et objets en main (items.ini).
    loadEquipmentModels(models);
    applyEquipment();
    // Chevaux (Quaternius, CC0) : shader du personnage. Une passe ASCII par
    // bête visible, chevaux ou autres (au plus 8), comme le personnage.
    if (!horseModel_.load(dataPath("assets/models/animals/Horse.glb"), hero_.shader(), 2.3f)) TraceLog(LOG_WARNING, "HORSES: model missing");
    loadPasses(animalPasses_, 8);
    // Squelettes (KayKit Skeletons, CC0) : même squelette et mêmes
    // animations que le chevalier ; armes en main. Une passe ASCII par
    // squelette visible (au plus 6).
    {
        const std::string skel = dataPath("assets/models/skeletons/");
        // Même squelette nu pour les trois sortes (tools/bare_skeleton.py : les os
        // du Minion, sans habits) ; elles se distinguent par leurs armes.
        static const char* const kNames[world::kSkeletonKinds] = {"Minion", "Warrior", "Rogue"};
        static const char* const kWeapons[world::kSkeletonKinds] = {"Skeleton_Blade", "Skeleton_Axe", "Skeleton_Blade"};
        static const char* const kShields[world::kSkeletonKinds] = {"", "Skeleton_Shield_Large_A", "Skeleton_Shield_Small_A"};
        for (int k = 0; k < world::kSkeletonKinds; ++k) {
            render::CharacterModel& m = enemyModels_[static_cast<size_t>(k)];
            if (!m.load(skel + "Skeleton_Bare.glb",
                        {models + "Rig_Medium_General.glb", models + "Rig_Medium_MovementBasic.glb", models + "Rig_Medium_CombatMelee.glb"},
                        hero_.shader(), false)) {   // éclairé comme le chevalier
                TraceLog(LOG_WARNING, "ENEMIES: [%s] not loaded", kNames[k]);
                continue;
            }
            if (m.loadProp("weapon", skel + "items/" + kWeapons[k] + ".gltf")) m.hold(0, "weapon");
            if (kShields[k][0] != '\0' && m.loadProp("shield", skel + "items/" + kShields[k] + ".gltf")) m.hold(1, "shield");
            if (m.loadProp("hand_bell", editableDataPath("assets/models/props/hand_bell.glb"))) m.ringBell("hand_bell");   // le Sonneur (poseEnemy)
            m.glowMesh = m.findMesh("Skeleton_Bare_Eyes");
        }
        // Fidèle de l'Oracle : le voleur encapuchonné (KayKit Adventurers),
        // masqué, une dague en main ; les animations de combat des squelettes.
        {
            render::CharacterModel& m = enemyModels_[static_cast<size_t>(world::EnemyKind::Cultist)];
            if (m.load(models + "Rogue_Hooded.glb",
                       {models + "Rig_Medium_General.glb", models + "Rig_Medium_MovementBasic.glb", models + "Rig_Medium_CombatMelee.glb"},
                       hero_.shader(), false)) {   // teinte des habits ([enemies] cult_tint) : au moment du dessin
                if (m.loadProp("dagger", models + "items/dagger.gltf")) m.hold(0, "dagger");
            } else {
                TraceLog(LOG_WARNING, "ENEMIES: [Cultist] not loaded");
            }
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
        if (!beastModels_[1].load(beasts + "Spider.glb", hero_.shader(), 1.33f, spider)) TraceLog(LOG_WARNING, "ENEMIES: spider missing");
        static constexpr std::pair<const char*, float> kDerived[] = {{"Boar", 1.55f}, {"Bear", 2.2f}, {"Panther", 2.2f}};   // longueur (m)
        for (size_t k = 0; k < std::size(kDerived); ++k) {
            if (!beastModels_[2 + k].load(beasts + kDerived[k].first + ".glb", hero_.shader(), kDerived[k].second)) {
                TraceLog(LOG_WARNING, "ENEMIES: %s missing", kDerived[k].first);
            }
        }
        loadPasses(enemyPasses_, 10);   // autant que le plus grand groupe (la pyramide : le Veilleur, ses fidèles et les morts)
    }
    // Habitants et marchands (KayKit Adventurers, CC0) : le garde (chevalier,
    // épée et bouclier), puis barbare, rôdeur (sans carquois), mage, voleur,
    // voleur encapuchonné (sans masque) ; mêmes animations que le chevalier.
    // Une passe ASCII pour chacun des 8, 16 ou 24 habitants les plus proches
    // (~0,4 ms chacun : pose et rendu) ; 6 marchands au plus, pris sur ce nombre.
    {
        static const char* const kLooks[6] = {"Knight", "Barbarian", "Ranger", "Mage", "Rogue", "Rogue_Hooded"};
        for (size_t k = 0; k < villagerModels_.size(); ++k) {
            render::CharacterModel& m = villagerModels_[k];
            if (!m.load(models + kLooks[k] + ".glb", {models + "Rig_Medium_General.glb", models + "Rig_Medium_MovementBasic.glb"},
                        hero_.shader(), false)) {
                TraceLog(LOG_WARNING, "VILLAGERS: [%s] not loaded", kLooks[k]);
            }
        }
        if (villagerModels_[0].loadProp("sword", models + "items/sword_1handed.gltf")) villagerModels_[0].hold(0, "sword");
        if (villagerModels_[0].loadProp("shield", models + "items/shield_round.gltf")) villagerModels_[0].hold(1, "shield");
        if (const int quiver = villagerModels_[2].findMesh("Ranger_Quiver"); quiver >= 0) villagerModels_[2].setMeshVisible(quiver, false);
        if (const int mask = villagerModels_[5].findMesh("RogueHooded_Mask"); mask >= 0) villagerModels_[5].setMeshVisible(mask, false);
        // Chope (voyageurs) et bâton (mages), tenus selon le rôle au moment du dessin.
        for (size_t k = 1; k < villagerModels_.size(); ++k) villagerModels_[k].loadProp("mug", models + "items/mug_full.gltf");
        villagerModels_[3].loadProp("staff", models + "items/staff.gltf");
        loadPasses(villagerPasses_, settings_.villagersShown);
        loadPasses(merchantPasses_, 6);
    }
    if (!tradeScreen_.load(dataPath("assets/fonts/DejaVuSansMono.ttf"))) TraceLog(LOG_WARNING, "MERCHANTS: trade screen font missing");
    menu_.setAudio(&audio_);
    inventoryScreen_.setAudio(&audio_);
    tradeScreen_.setAudio(&audio_);
    dialog_.setAudio(&audio_);
    journal_.setAudio(&audio_);
    if (!ascii_.load(dataPath("shaders/ascii.vs"), dataPath("shaders/ascii.fs"), atlas_)) return false;
    ascii_.softEdges = config_.antialias;
    ascii_.backgroundScale = 0.16f;
    // Pierre en blocs de texte (vue orthographique) : même principe que le
    // personnage, grille accrochée au monde. Rampe : celle de [stone].
    if (!stoneText_.load(dataPath("shaders/ascii.vs"), dataPath("shaders/stone_text.fs"), atlas_)) return false;
    stoneText_.softEdges = config_.antialias;
    if (!treeText_.load(dataPath("shaders/ascii.vs"), dataPath("shaders/stone_text.fs"), atlas_)) return false;
    treeText_.softEdges = config_.antialias;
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
    if (!config_.view3d) {
        cameraRig_.setDistance(19.0f);
        glyphRenderer_.bladeFade = Vector2{};   // l'herbe garde sa taille : tout l'écran est au même niveau de détail
    }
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
            // Lieux sans rien à voir (rencontre, mirage, monstre marin, pirates au
            // large...) : retirés (sur place, il n'y aurait qu'une pierre, ou rien).
            const size_t listed = places_.size();
            places_.erase(std::remove_if(places_.begin(), places_.end(),
                                         [](const world::Place& p) { return world::siteOf(p.kind) == world::Site::None; }),
                          places_.end());
            TraceLog(LOG_INFO, "MAP: %d places without anything to see dropped", static_cast<int>(listed - places_.size()));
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
            roadGraph_ = world::RoadGraph{};
            if (roads->load(folder + "/routes.bin", materials_.map.roads, kIslandSeed)) {
                roads->keepDry([this](float x, float z) { return island_->seaCoastDistance(x, z); });
                island_->setRoads(roads);
                TraceLog(LOG_INFO, "MAP: %d roads and trails", roads->routeCount());
            } else {
                TraceLog(LOG_WARNING, "MAP: [%s/routes.bin] missing, no roads (rerun tools/azgaar_import.py)", folder.c_str());
            }
            // Villes : taille selon la population (hameau, bourg, grande
            // ville ; les capitales sont des grandes villes), rayon borné par
            // la ville la plus proche.
            const render::MapStyle& ms = materials_.map;
            auto tierOf = [&](const world::Place& p) {
                if (p.kind == "capital") return 2;
                return p.population >= ms.towns.populationCity ? 2 : p.population >= ms.towns.populationTown ? 1 : 0;
            };
            int tierCount[3] = {0, 0, 0};
            for (world::Place& p : places_) {
                if (world::siteOf(p.kind) != world::Site::Town) continue;
                float nearest = 1e9f;
                for (const world::Place& o : places_) {
                    if (&o != &p && world::siteOf(o.kind) == world::Site::Town) nearest = std::min(nearest, std::hypot(o.x - p.x, o.z - p.z));
                }
                const float full = p.kind == "fort" ? ms.fort.radius : ms.tiers[tierOf(p)].radius;
                p.radius = std::min(full, ms.towns.spacing * nearest);
                p.tier = p.kind == "fort" ? 3 : tierOf(p);
                if (p.kind != "fort") ++tierCount[tierOf(p)];
            }
            TraceLog(LOG_INFO, "MAP: towns, %d hamlets, %d towns, %d cities", tierCount[0], tierCount[1], tierCount[2]);
            // Lieux : clairière, sol aplani, place en terre battue, pierre
            // levée, maisons, selon leur sorte ([places]).
            std::vector<world::PlaceArea> areas;
            std::vector<size_t> inTown;   // lieux d'Azgaar dans une ville (auberge, guilde...)
            for (size_t pi = 0; pi < places_.size(); ++pi) {
                const world::Place& p = places_[pi];
                const world::Site site = world::siteOf(p.kind);
                // Lieu remarquable dans une ville : auberge, guilde... (un
                // bâtiment de la ville, à son nom) ; mine de la ville... (la
                // ville seule).
                if (site != world::Site::Town && world::nearTown(places_, p.x, p.z, 0.0f)) {
                    if (world::hallTrade(p.kind) != world::Trade::None) inTown.push_back(pi);
                    continue;
                }
                const bool town = site == world::Site::Town, fort = p.kind == "fort", necropolis = p.kind == "necropolises";
                const bool built = p.kind == "ruins" || p.kind == "dungeons";   // murs écroulés ; bois sacré : cercle de pierres
                const render::MapStyle::PlaceKind& k = fort ? ms.fort : town ? ms.tiers[tierOf(p)] : necropolis ? ms.necropolis : ms.remarkable(site);
                world::PlaceArea area{p.x, p.z, town ? p.radius : k.radius, k.plaza, k.marker};
                // Maisons : selon la surface (ville plus petite que prévu, à
                // cause d'une voisine).
                const float share = town ? (p.radius * p.radius) / (k.radius * k.radius) : 1.0f;
                area.houses = std::max(static_cast<int>(std::lround(static_cast<float>(k.houses) * share)), std::min(k.houses, 3));
                area.site = site;
                area.kind = static_cast<std::uint8_t>(p.kind == "capital" ? 1 : fort ? 3 : town ? 2 : necropolis ? 4 : built ? 5 : 0);
                area.tier = static_cast<std::uint8_t>(town && !fort ? tierOf(p) : 0);
                area.paved = p.kind == "capital" && ms.towns.pavedCapitals;
                area.walls = town && !fort && p.walls && ms.towns.walls;
                area.port = town && p.port && ms.towns.piers;
                areas.push_back(area);
            }
            for (size_t pi : inTown) {
                const world::Place& p = places_[pi];
                world::PlaceArea* best = nullptr;
                for (world::PlaceArea& a : areas) {
                    if (a.site == world::Site::Town && std::hypot(a.x - p.x, a.z - p.z) < a.radius &&
                        (best == nullptr || std::hypot(a.x - p.x, a.z - p.z) < std::hypot(best->x - p.x, best->z - p.z))) {
                        best = &a;
                    }
                }
                if (best != nullptr) best->halls.push_back({static_cast<int>(pi), world::hallTrade(p.kind)});
            }
            if (!roads->empty()) {
                const double trailStart = GetTime();
                const int added = world::connectRoads(*roads, areas, [this](float x, float z) {
                    return island_->seaCoastDistance(x, z) < -2.0f && island_->slopeAt(x, z) < 0.8f * world::kMaxWalkSlope;
                });
                TraceLog(LOG_INFO, "MAP: %d missing trails added (%.0f ms)", added, (GetTime() - trailStart) * 1000.0);
            }
            // Rivières (rivers.bin) : eau, lit creusé, niveau propre ; elles
            // contournent les routes et les lieux.
            const double riverStart = GetTime();
            if (island_->loadRivers(folder + "/rivers.bin", materials_.map.rivers, areas)) {
                TraceLog(LOG_INFO, "MAP: %d rivers (%.0f ms)", island_->rivers()->count(), (GetTime() - riverStart) * 1000.0);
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
            island_->setPlaces(std::move(areas));
            // Rues des villes (world/streets.h), ajoutées au réseau des
            // routes ; puis le graphe des itinéraires (rues comprises).
            if (island_->roads() != nullptr) {
                const double streetStart = GetTime();
                std::vector<world::RoadNetwork::Route> streets;
                for (const world::PlaceArea& a : island_->places()) {
                    if (a.site != world::Site::Town || a.kind == 3) continue;   // forts : la place seule
                    std::vector<world::RoadNetwork::Route> town =
                        world::planStreets(*island_, roads.get(), a, a.tier, ms.towns, ms.roads);
                    for (world::RoadNetwork::Route& r : town) streets.push_back(std::move(r));
                }
                const int count = static_cast<int>(streets.size());
                roads->addRoutes(std::move(streets));
                TraceLog(LOG_INFO, "MAP: %d town streets (%.0f ms)", count, (GetTime() - streetStart) * 1000.0);
                const double graphStart = GetTime();
                roadGraph_.build(*roads);
                TraceLog(LOG_INFO, "MAP: road graph, %d points (%.0f ms)", roadGraph_.nodeCount(), (GetTime() - graphStart) * 1000.0);
            }
            // Ponts : là où les routes traversent les rivières.
            island_->buildBridges();
            const std::vector<world::Bridge>& bridges = island_->bridges();
            TraceLog(LOG_INFO, "MAP: %d bridges, %d piers", static_cast<int>(bridges.size()),
                     static_cast<int>(std::count_if(bridges.begin(), bridges.end(), [](const world::Bridge& b) { return b.pier; })));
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
    // Auberges, guildes... d'Azgaar dans une ville : le lieu passe devant la
    // porte de son bâtiment (carte, HUD, voyageurs, marchand).
    for (const world::PropPlacement::NamedBuilding& n : grid_->named()) {
        if (n.place < 0 || static_cast<size_t>(n.place) >= places_.size()) continue;
        places_[static_cast<size_t>(n.place)].x = n.x;
        places_[static_cast<size_t>(n.place)].z = n.z;
    }
    TraceLog(LOG_INFO, "MAP: %d named buildings in towns", static_cast<int>(grid_->named().size()));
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
    treeText_.setLeafRamps(materials_.treeTextRamp, materials_.treeNeedleRamps, atlas_);   // feuillages : même grille, leurs symboles
    treeText_.backgroundScale = materials_.treeTextBackground;
    treeText_.bold = materials_.stone.textBold;
    treeText_.glyphBox = materials_.stone.textGlyphBox;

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
    context->pavingGlyphs = render::glyphIndices(materials_.path.paving.symbols, atlas_);
    context->snowGlyphs = render::glyphIndices(materials_.snow.symbols, atlas_);
    context->bridgeGlyphs = render::glyphIndices("█=", atlas_);
    context->houseGlyphs = render::glyphIndices(render::houseSymbols(), atlas_);
    context->viewHeightScale = std::cos(kSpritePitchDegrees * DEG2RAD);
    context->textLeaves = !config_.view3d;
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

    // Carte du jeu : textures, zones explorées (gardées avec chaque partie, saveGame).
    mapName_ = materials_.map.folder.substr(materials_.map.folder.find_last_of("/\\") + 1);
    if (island.hasMap()) {
        if (exploration_.empty()) exploration_.init(island.bounds());
        if (config_.revealAll) exploration_.revealAll();
        worldMap_.build(island, editableDataPath(materials_.map.folder) + "/map.json", grid_.get());
        worldMap_.setDarkness(config_.mapDarkness >= 0.0f ? config_.mapDarkness : materials_.map.mapDarkness);
    }

    // Ce qui vit ou se ramasse : modèles et symboles, puis leur tirage.
    boatRenderer_.setup(atlas_, materials_.wood.dark, materials_.wood.light);
    pickupRenderer_.setup(atlas_);
    wildlife_.clear();
    for (const render::AnimalStyle& a : materials_.animals) {
        wildlife_.push_back(std::make_unique<Wildlife>());
        if (!wildlife_.back()->model.load(dataPath("assets/models/" + a.model), hero_.shader(), a.herds.length)) TraceLog(LOG_WARNING, "ANIMALS: %s, model missing", a.name.c_str());
    }
    populateWorld();
    const auto isHerb = [](const world::Pickup& p) { return p.kind == world::Pickup::Kind::Herb; };
    const int herbs = static_cast<int>(std::count_if(pickups_.all().begin(), pickups_.all().end(), isHerb));
    TraceLog(LOG_INFO, "PICKUPS: %d tufts of %s, %d chests", herbs, items_.herbItem.c_str(), static_cast<int>(pickups_.all().size()) - herbs);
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
    int onRoads = 0;
    for (const world::Villager& v : villagers_.all()) onRoads += v.route >= 0 ? 1 : 0;
    TraceLog(LOG_INFO, "VILLAGERS: %d in the places, %d on the roads", static_cast<int>(villagers_.all().size()) - onRoads, onRoads);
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
        TraceLog(LOG_INFO, "ENEMIES: %d in all (%d skeletons, %d faithful, %d wolves, %d spiders, %d boars, %d bears, %d panthers), %d within 1.5 km of the spawn",
                 static_cast<int>(enemies_.enemies().size()), perKind[0] + perKind[1] + perKind[2], perKind[3], perKind[4], perKind[5],
                 perKind[6], perKind[7], perKind[8], near);
        int cultCamps = 0, patrols = 0, duskPatrols = 0;
        for (const world::EnemyCamp& c : enemies_.camps()) {
            cultCamps += c.group == world::kCultCamp ? 1 : 0;
            patrols += c.group == world::kPatrolCamp ? 1 : 0;
            duskPatrols += c.group == world::kPatrolCamp && c.dusk ? 1 : 0;
        }
        TraceLog(LOG_INFO, "ENEMIES: %d patrols on the roads (%d at dusk only)", patrols, duskPatrols);
        if (cultCamps != static_cast<int>(materials_.enemies.cultPlaces.size())) {
            TraceLog(LOG_WARNING, "ENEMIES: %d cult camps for %d cult_places (unknown place name?)", cultCamps,
                     static_cast<int>(materials_.enemies.cultPlaces.size()));
        }
        for (int k = world::kSkeletonKinds; k < world::kEnemyKinds; ++k) {   // fidèles, bêtes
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
    hour_ = config_.hour >= 0.0f ? config_.hour : materials_.dusk.startHour;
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

void App::populateWorld() {
    // Tout est remis à son tirage, le même à chaque fois : au lancement, après
    // F5, et avant ce qu'une partie reprise a changé (loadGame). L'ordre compte :
    // les coffres après les ennemis (leurs camps), les marchands après les
    // habitants (les colporteurs sont des voyageurs des routes).
    boardedBoat_ = riddenHorse_ = myHorse_ = tamingHorse_ = trainee_ = speaker_ = pickupHere_ = -1;
    tameProgress_ = 0.0f;
    bellHeard_.clear();   // des numéros d'avant
    enemiesShown_.clear();
    villagersShown_.clear();
    boats_.place(*island_, places_, materials_.boats);   // au hasard le long des rives, plus près des ports
    herds_.place(*island_, grid_.get(), places_, materials_.horses);
    placeWildlife();
    enemies_.place(*island_, grid_.get(), places_, materials_.enemies);
    pickups_.clearLoot();
    pickups_.placeHerbs(*island_, kHerbsPerKm2, items_.herbItem);
    placeChests();
    villagers_.place(*island_, grid_.get(), places_, materials_.props, static_cast<int>(villagerModels_.size()), materials_.map.towns.roadTravelers);
    talks_.assign(villagers_.all().size(), 0);
    placeMerchants();
}

void App::unloadScene() {
    menu_.unload();
    inventoryScreen_.unload();
    hud_.unload();
    inventoryPass_.unload();
    horseModel_.unload();
    wildlife_.clear();
    for (auto& pass : animalPasses_) pass->unload();
    animalPasses_.clear();
    for (render::CharacterModel& m : enemyModels_) m.unload();
    for (render::AnimalModel& m : beastModels_) m.unload();
    for (auto& pass : enemyPasses_) pass->unload();
    enemyPasses_.clear();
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
    treeText_.unload();
    shadows_.unload();
    terrainMap_.unload();
    hero_.unload();
    water_.unload();
    chunks_.unload();
    if (treeFillShader_.id != 0) UnloadShader(treeFillShader_);
    treeFillShader_ = Shader{};
    lightMap_.unload();
    pickupRenderer_.unload();
    boatRenderer_.unload();
    dialog_.unload();
    journal_.unload();
    glyphRenderer_.unload();
    atlas_.unload();
}

void App::update(float dt) {
    audio_.update(dt);   // fondus et boucles d'ambiance, même en pause ou sur l'écran titre
    audio_.setAmbience(Ambience::Hooves, 0.0f);   // remis par updateSound si le jeu tourne : pas de galop en pause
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
        menu_.quitLoses = savesEnabled_ && gameStarted_ && inDanger();
        switch (menu_.update(settings_)) {
            case GameMenu::Command::OpenMap: openBigMap(); break;
            case GameMenu::Command::OpenInventory: openInventory(); break;
            case GameMenu::Command::Quit: quitRequested_ = true; break;
            case GameMenu::Command::SaveGame: menu_.saveDone(saveGame(menu_.commandSlot())); break;
            case GameMenu::Command::NewGame:
                // La carte est telle qu'au lancement : on y entre.
                gameStarted_ = true;
                dawn_ = 0.0f;   // le jour revenu restait sur l'écran titre après la fin
                if (quests_.chapterCount() > 0) hud_.showQuest(quests_.storyLabel, quests_.storyTitle);
                sceneQueued_ = quests_.storyOpening;
                lessons_ = kAllLessons;
                lastAutosave_ = time_;
                TraceLog(LOG_INFO, "TITLE: new game");
                break;
            case GameMenu::Command::Continue:
            case GameMenu::Command::LoadGame:
                if (loadGame(menu_.commandSlot())) {
                    gameStarted_ = true;
                    dawn_ = 0.0f;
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
        if (command == InventoryScreen::Command::Drop) {
            applyEquipment();
            dropItem(inventoryScreen_.dropped());
        }
        if (command == InventoryScreen::Command::Close) audio_.play(Sfx::UiClose, 0.55f);
        if (command == InventoryScreen::Command::Read) {
            if (const Lore::Book* b = lore_.book(items_[inventoryScreen_.readItem()].book)) openBook(*b, 0);
            return;
        }
        hero_.update(dt, 0.0f, world::Player::kWalkSpeed, world::Player::kRunSpeed, false, 0.0f, 10.0f);
        return;
    }
    // Boîte de dialogue, journal : le jeu est en pause.
    if (dialog_.isOpen()) {
        int choice = dialog_.update(settings_.controls);
        if (config_.train && (dialogAge_ += dt) > 1.5f && choice == DialogBox::kNone) {
            dialog_.close();
            choice = 0;
        }
        if (choice >= 0) answer(choice);
        return;
    }
    if (journal_.isOpen()) {
        QuestGiver next;
        const bool pending = quests_.storyActive() < 0 && quests_.storyGiver(quests_.storyChapter, questWorld(), next);   // chapitre suivant (dernière ligne)
        const int count = static_cast<int>(quests_.active.size());
        switch (journal_.update(settings_.controls, count + (pending ? 1 : 0), count, lore_.knownCount())) {
            case JournalScreen::Command::Abandon: abandonQuest(journal_.selected()); break;
            case JournalScreen::Command::Follow: followQuest(journal_.selected()); break;
            default: break;
        }
        return;
    }
    // Cinématique : celle d'un chapitre (boîte de dialogue fermée), ou --scene.
    if (!config_.scene.empty() && time_ >= 0.3f) {
        sceneQueued_ = config_.scene;
        config_.scene.clear();
    }
    if (!sceneQueued_.empty()) {
        startScene(sceneQueued_);
        sceneQueued_.clear();
    }
    if (config_.train && time_ >= 0.3f && time_ - dt < 0.3f) {
        talkMerchant_ = merchants_.nearest(player_.x(), player_.z(), 1000.0f);
        startTraining();
    }
    dawn_ = quests_.dawnRisen() ? std::min(1.0f, dawn_ + dt / materials_.dawn.rise) : 0.0f;
    if (cinema_.playing()) {
        updateScene(dt);
        return;
    }
    // Récoltes, objets trouvés : où l'on en est d'après le sac.
    announceReady(quests_.onBag(inventory_, items_));
    if (settings_.controls.pressed(Action::Inventory) && !showOverview_ && !playerDead_) {
        openInventory();
        return;
    }
    if (settings_.controls.pressed(Action::Journal) && !showOverview_ && !playerDead_) {
        openJournal();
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
        appliedVsync_ = settings_.vsync = IsWindowState(FLAG_VSYNC_HINT);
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
    if (keys.pressed(Action::Minimap)) settings_.showMinimap = !settings_.showMinimap;
    const bool mapOpen = showOverview_ || config_.overview;
    if (mapOpen) updateMapInput();
    travelFade_ = std::max(travelFade_ - dt / 0.8f, 0.0f);
    if (!config_.travelTo.empty() && time_ >= 1.0f && time_ - dt < 1.0f) {   // --travel : à 1 s
        const world::Place* p = world::findPlace(places_, config_.travelTo);
        std::string why;
        if (p != nullptr && canTravel(why)) travelTo(*p);
        else TraceLog(LOG_WARNING, "TRAVEL: --travel %s refused: %s", config_.travelTo.c_str(), p ? why.c_str() : "no such place");
    }

    // Météo : vent dans l'herbe, chute et dérive de la pluie (cumulées).
    weather_.update(dt * config_.weatherSpeed);
    // Heure du jour ; au premier crépuscule, son entrée du codex.
    {
        const bool wasDusk = duskAmount() >= 0.5f;
        const float before = hour_;
        if (trainee_ < 0) hour_ = std::fmod(hour_ + dt * 24.0f / (60.0f * materials_.dusk.dayMinutes), 24.0f);   // l'exercice : les cloches recoucheraient le mort
        if (wasDusk != (duskAmount() >= 0.5f)) {
            TraceLog(LOG_INFO, "DUSK: %s at %.2f h", wasDusk ? "ends" : "begins", static_cast<double>(hour_));
            if (!wasDusk) {
                learn(lore_.find("crepuscule"));
                ringBells();
            }
        }
        if (hour_ < before) {   // minuit : les morts couchés par les cloches pourront revenir
            for (world::Enemy& e : enemies_.enemies()) e.laid = false;
        }
        if (tollsLeft_ > 0 && (tollTimer_ -= dt) <= 0.0f) {
            audio_.playAt(Sfx::Bell, tollAt_.x, tollAt_.y, 1.0f, tollHearing_);
            --tollsLeft_;
            tollTimer_ = materials_.bells.tollInterval;
        }
    }
    ringFirstBell();
    const world::WeatherParams& w = weather_.params();
    if (keys.pressed(Action::Guide) && !mapOpen && !playerDead_) callWind();
    updateWind(dt);
    const Vector2 windDir = Vector2Normalize(glyphRenderer_.windDirection);
    glyphRenderer_.windStrength = kBaseWind * w.wind + 0.45f * gust_;
    glyphRenderer_.windOffset = Vector2Add(glyphRenderer_.windOffset, Vector2Scale(windDir, (3.5f * w.gust + 9.0f * gust_) * dt));
    const float fall = materials_.rain.speed * w.rainSpeed * dt;
    rainSlant_ = Vector2Scale(windDir, materials_.rain.wind * w.wind);
    rainTravel_ += fall;
    rainDrift_ = Vector2Add(rainDrift_, Vector2Scale(rainSlant_, fall));
    // Nappes de brouillard : dérivent lentement avec le vent.
    fogDrift_ = Vector2Add(fogDrift_, Vector2Scale(windDir, 0.35f * w.wind * dt));
    if (keys.pressed(Action::Lantern) && !mapOpen) lanternOn_ = !lanternOn_;
    if (IsKeyPressed(KEY_F5) && !packagedBuild()) {   // relit assets/data/materials.ini ; le monde repart de son tirage
        rebuildWorld();
        for (Quest& q : quests_.active) if (q.kind == Quest::Kind::Fetch && !q.ready()) beginFetch(q);
    }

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
    bool held = keys.down(Action::Attack);
    for (const float at : config_.chargeAt) {
        scriptedAttack = scriptedAttack || (time_ >= at && time_ - dt < at);
        held = held || (time_ >= at && time_ < at + 1.0f);
    }
    hero_.raise = held && knows(kCharged) && !mapOpen && !playerDead_ && !inventory_.slots[static_cast<size_t>(Slot::MainHand)].empty();
    if ((keys.pressed(Action::Attack) || scriptedAttack) && !mapOpen && !playerDead_) startAttack();
    // Esquiver : même au milieu d'un coup, qui est abandonné.
    bool scriptedDodge = false;
    for (const float at : config_.dodgeAt) scriptedDodge = scriptedDodge || (time_ >= at && time_ - dt < at);
    if ((keys.pressed(Action::Dodge) || scriptedDodge) && !mapOpen && !playerDead_) startDodge(intent);
    // Cloche à main : elle recouche les morts autour de soi.
    bool scriptedRing = false;
    for (const float at : config_.ringAt) scriptedRing = scriptedRing || (time_ >= at && time_ - dt < at);
    if ((keys.pressed(Action::Bell) || scriptedRing) && !mapOpen && !playerDead_) ringHandBell();
    updateHandBell(dt);
    if (hero_.attacking() || hero_.ringing()) {
        intent.x *= 0.3f;
        intent.z *= 0.3f;
        intent.run = intent.jump = false;
        if (const world::Enemy* e = hero_.charge() > 0.0f ? nearestEnemy(2.8f) : nullptr) {   // coup chargé : il suit sa cible
            intent.look = true;
            intent.lookAt = std::atan2(e->x - player_.x(), e->z - player_.z());
        }
    }
    updateGuard(intent, !mapOpen && !playerDead_, dt);
    if (player_.dashing()) intent.jump = false;
    // Appeler son cheval : il vient (de loin, il arrive hors de vue).
    if (keys.pressed(Action::CallHorse) && myHorse_ >= 0 && riddenHorse_ < 0 && !mapOpen && !playerDead_) {
        herds_.call(myHorse_, player_.x(), player_.z(), *island_);
        audio_.play(Sfx::Whistle, 0.7f);
    }
    if (boardedBoat_ >= 0) {
        updateBoating(intent, dt);
    } else if (riddenHorse_ >= 0) {
        updateRiding(intent, dt);
    } else {
        player_.update(intent, dt, *island_, *grid_);
        if (std::hypot(player_.x() - spawnX_, player_.z() - spawnZ_) > 3.0f) lessons_ &= ~kWalk;
        if (intent.run && player_.speed() > world::Player::kWalkSpeed) lessons_ &= ~kRun;
        hero_.dodge = player_.dashProgress();
        hero_.guard = guarding_;
        hero_.backwards = guarding_ && player_.velocityX() * std::sin(player_.facing()) + player_.velocityZ() * std::cos(player_.facing()) < 0.0f;
        const bool charging = hero_.charging(), full = hero_.charge() >= 1.0f;
        hero_.update(dt, player_.speed(), world::Player::kWalkSpeed, world::Player::kRunSpeed, player_.airborne(),
                     player_.airTime(), player_.timeSinceLanding(), player_.swimming() || config_.swimPose);
        if (!full && hero_.charge() >= 1.0f) audio_.play(Sfx::EquipWeapon, 0.6f, 0.0f, 1.4f);   // prêt
        if (full && charging && !hero_.charging() && hero_.attacking()) {   // lâché
            audio_.play(Sfx::Swing, 0.5f, 0.0f, 0.75f);
            audio_.play(Sfx::HeroEffort, 0.6f, 0.0f, 0.95f);
        }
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
    for (auto& other : wildlife_) other->herds.update(dt, *island_, grid_.get(), player_.x(), player_.z(), player_.speed(), -1, 150.0f);
    // Squelettes : ils poursuivent le joueur à pied ou à cheval (pas dans
    // l'eau, ni en barque, ni mort) ; leurs coups le blessent.
    strikes_.clear();
    if (player_.dashing() && player_.dashProgress() < kDodgeSafe) enemies_.slip(player_.x(), player_.z());
    const bool targetable = !playerDead_ && boardedBoat_ < 0 && !player_.swimming();
    // Crépuscule : loin des cloches, les morts s'agitent ; à portée d'une cloche, le joueur est à l'abri.
    const bool dusk = duskAmount() >= 0.5f;
    enemies_.setRestless(dusk ? materials_.bells.restless : 1.0f);
    enemies_.setDusk(dusk);
    const bool summoned = !enemies_.enemies().empty() && enemies_.enemies().back().camp < 0;   // exercice, épreuve : la cloche n'y change rien
    enemies_.update(dt, *island_, grid_.get(), player_.x(), player_.z(), targetable && (summoned || !(dusk && underBell(player_.x(), player_.z()))), 120.0f, strikes_);
    // Habitants : ennemis debout près du joueur (les gardes les combattent,
    // les autres s'enfuient) ; les coups des gardes blessent l'ennemi.
    threats_.clear();
    {
        const auto& list = enemies_.enemies();
        for (size_t i = 0; i < list.size(); ++i) {
            const world::Enemy& e = list[i];
            if (static_cast<int>(i) == trainee_) continue;   // l'affaire du joueur
            if (e.alive() && std::fabs(e.x - player_.x()) < 140.0f && std::fabs(e.z - player_.z()) < 140.0f) threats_.push_back(world::Threat{e.x, e.z, static_cast<int>(i)});
        }
    }
    guardStrikes_.clear();
    villagers_.update(dt, *island_, grid_.get(), player_.x(), player_.z(), 120.0f, threats_, guardStrikes_);
    for (world::Merchant& m : merchants_.all()) {   // colporteurs : là où marche leur voyageur
        if (m.walker < 0) continue;
        const world::Villager& v = villagers_.all()[static_cast<size_t>(m.walker)];
        m.x = v.x;
        m.z = v.z;
    }
    for (const world::GuardStrike& g : guardStrikes_) {
        world::Enemy& e = enemies_.enemies()[static_cast<size_t>(g.enemy)];
        if (!e.alive()) continue;
        audio_.playAt(world::isUndead(e.kind) ? Sfx::HitBone : Sfx::HitFlesh, e.x, e.z, 0.8f);
        const bool killed = enemies_.hurt(g.enemy, g.damage, g.fromX, g.fromZ, time_);
        if (killed) {
            dropLoot(e);   // le butin est pour le joueur
            questKill(g.enemy);   // la prime aussi
        }
        TraceLog(LOG_INFO, "GUARD: %s hit for %d (%d left)%s", world::EnemyCamps::info(e.kind).name, g.damage, e.health, killed ? ", killed" : "");
    }
    for (const world::EnemyStrike& s : strikes_) {
        if (playerDead_) continue;
        if (player_.dashing() && player_.dashProgress() < kDodgeSafe) {
            TraceLog(LOG_INFO, "COMBAT: dodged a blow of %d", s.damage);
            continue;
        }
        if (s.wide) {
            if (guarding_) hud_.notify("Le bouclier n'arrête pas cela (" + keys.keyName(Action::Dodge) + " : esquiver)");
        } else if (blockStrike(s)) {
            continue;
        }
        if (!s.wide) {   // une onde, un cercle de feu : déjà entendus (enemySounds)
            audio_.playAt(voiceOf(enemies_.enemies()[static_cast<size_t>(s.enemy)].kind).bite, s.fromX, s.fromZ, 0.9f);
        }
        takeHit(s);
    }
    updateTraining(dt);
    updateTrial(dt);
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
    // Pierre gravée à portée de main (tombe, monument), si personne à qui parler.
    inscriptionHere_ = -1;
    if (boardedBoat_ < 0 && riddenHorse_ < 0 && !playerDead_ && villagerHere_ < 0 && merchantHere_ < 0 && grid_) {
        float best = 1e9f;
        grid_->forEachNear(player_.x(), player_.z(), 4.0f, [&](const world::Prop& p) {
            if (p.kind != world::PropKind::Grave) return;
            const float d = std::hypot(p.x - player_.x(), p.z - player_.z()) - p.radius;
            if (d < kPickupReach && d < best) {
                best = d;
                inscriptionHere_ = p.halfZ <= 0.0f ? 1 : 0;
                inscriptionSeed_ = p.seed;
            }
        });
    }
    if (speaker_ >= 0) {
        speechTime_ -= dt;
        const world::Villager& v = villagers_.all()[static_cast<size_t>(speaker_)];
        if (speechTime_ <= 0.0f || std::hypot(v.x - player_.x(), v.z - player_.z()) > 8.0f) speaker_ = -1;
    }
    if (playerDead_) {
        deathTime_ += dt;
        if (deathTime_ >= 0.5f && deathTime_ - dt < 0.5f) {   // le corps touche le sol, avec son fer
            audio_.play(Sfx::Punch, 1.0f, 0.0f, 0.5f);
            audio_.play(Sfx::Armor, 0.25f, 0.0f, 0.8f);
        }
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
            if (m.walker >= 0) continue;   // colporteur : déjà repoussé comme habitant
            const float dx = player_.x() - m.x, dz = player_.z() - m.z, d = std::hypot(dx, dz);
            const float minD = world::Merchants::kRadius + world::Player::kRadius;
            if (d < minD && d > 1e-4f) player_.nudge(dx / d * (minD - d), dz / d * (minD - d));
        }
        for (const world::Boat& b : boats_.boats()) {   // ni une barque (à la nage, on la contourne)
            if (std::fabs(b.x - player_.x()) > 3.0f || std::fabs(b.z - player_.z()) > 3.0f) continue;
            // Coque : capsule (segment proue-poupe, rayon la demi-largeur).
            const float fx = std::sin(b.heading), fz = std::cos(b.heading);
            const float half = 0.5f * (world::Boat::kLength - world::Boat::kWidth);
            const float along = std::clamp((player_.x() - b.x) * fx + (player_.z() - b.z) * fz, -half, half);
            const float dx = player_.x() - (b.x + fx * along), dz = player_.z() - (b.z + fz * along), d = std::hypot(dx, dz);
            const float minD = 0.5f * world::Boat::kWidth + world::Player::kRadius;
            if (d < minD && d > 1e-4f) player_.nudge(dx / d * (minD - d), dz / d * (minD - d));
        }
    }
    updateVitals(intent, dt);
    updateSound(dt);
    updatePlace();
    updateGrassPushers();
    updateWaterRings(dt);
    advanceGaits(dt);
    updateRoute(dt);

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

void App::updateGrassPushers() {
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

    // Nouveau point en tête de la traînée (les plus anciens glissent vers la fin).
    const auto addPoint = [&](float strength, float r) {
        for (size_t i = trail_.size() - 1; i > 0; --i) trail_[i] = trail_[i - 1];
        trail_[0] = TrailPoint{player_.x(), player_.z(), time_, strength, r};
    };
    // Atterrissage : l'herbe est aplatie plus fort et plus large, d'autant
    // plus qu'on tombe vite.
    if (player_.events().landed) {
        const float impact = std::clamp(player_.events().landingSpeed / world::Player::kJumpSpeed, 0.3f, 1.5f);
        addPoint(kStrength * (1.0f + 0.8f * impact), radius * (1.4f + 0.6f * impact));
    }
    // Un point dès qu'on s'est éloigné du dernier, d'un écart selon la
    // vitesse : les 15 segments couvrent ~1,8 s de course, du pas au galop
    // (le shader écarte l'herbe le long des segments : pas de trou).
    const float spacing = std::clamp(player_.speed() * 0.12f, 0.25f, 1.2f);
    if (contact > 0.5f && std::hypot(player_.x() - trail_[0].x, player_.z() - trail_[0].z) > spacing) addPoint(kStrength, radius * 0.9f);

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
    hero_.updateSeated(dt, b.strokePhase, std::min(b.effort + std::fabs(b.turning), 1.0f));   // on rame aussi pour tourner sur place

    // Remous : sillage depuis la poupe, et les pales qui entrent dans l'eau
    // au début de chaque coup de rame.
    water_.wakeWidth = 0.55f;
    updateWake(b.x - fx * 1.9f, b.z - fz * 1.9f, std::fabs(b.speed));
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
constexpr float kHorseSink = 0.8f;   // m : enfoncement d'un cheval là où il n'a plus pied

void App::interact() {
    // À pied, à portée de main : ramasser passe avant le reste.
    if (pickupHere_ >= 0 && boardedBoat_ < 0 && riddenHorse_ < 0) {
        pickUp(pickupHere_);
        pickupHere_ = -1;
        return;
    }
    if (merchantHere_ >= 0 && boardedBoat_ < 0 && riddenHorse_ < 0) {
        openTalk(merchantHere_, -1);
        return;
    }
    if (villagerHere_ >= 0 && boardedBoat_ < 0 && riddenHorse_ < 0) {
        openTalk(-1, villagerHere_);
        return;
    }
    if (inscriptionHere_ >= 0 && boardedBoat_ < 0 && riddenHorse_ < 0) {
        readInscription();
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
    if (player_.airborne()) return;
    // Un cheval calme à portée : apprivoisé, on monte ; sauvage, chaque appui
    // l'apprivoise un peu (il faut marteler la touche : la jauge redescend
    // si l'on s'arrête) ; sinon une barque (aussi à la nage : on y remonte).
    const int horse = player_.swimming() ? -1 : herds_.nearest(player_.x(), player_.z(), kMountReach);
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

Vector3 App::footing(float x, float z) const {
    float y = island_->heightAt(x, z), deck = 0.0f;
    if (island_->bridgeAt(x, z, &deck)) y = std::max(y, deck);
    return Vector3{x, y, z};
}

Vector3 App::horseFeet(const world::Horse& h) const {
    // Sur la terre : le sol ; sur un pont : le tablier ; dans l'eau, il
    // s'enfonce jusqu'au ventre à la limite où il a pied (le lit des
    // rivières est au niveau de l'eau, comme pour Player::groundHeight).
    Vector3 feet = footing(h.x, h.z);
    if (const float d = island_->coastDistance(h.x, h.z); d > 0.0f && !island_->bridgeAt(h.x, h.z, nullptr)) {
        feet.y = island_->waterLevelAt(h.x, h.z) - kHorseSink * std::pow(std::min(d / world::HorseHerds::kWade, 1.0f), 0.7f);
    }
    return feet;
}

void App::advanceGaits(float dt) {
    // Foulée (cycles de l'animation) des bêtes et des gens affichés : elle
    // avance de la distance parcourue divisée par la longueur d'une foulée à
    // la vitesse du moment. (Diviser les mètres cumulés par cette longueur
    // faisait sauter les pattes dès que la vitesse changeait : départs,
    // arrêts, passage au galop.) Seule la partie fractionnaire compte.
    const auto step = [dt](float& gait, float speed, float length) {
        gait += std::fabs(speed) * dt / std::max(length, 0.1f);
        gait -= std::floor(gait);
    };
    const auto animal = [&](ShownAnimal a) {
        world::Horse& h = animalAt(a);
        const world::HorseSettings& hs = (a.kind < 0 ? herds_ : wildlife_[static_cast<size_t>(a.kind)]->herds).settings();
        const render::AnimalModel& m = a.kind < 0 ? horseModel_ : wildlife_[static_cast<size_t>(a.kind)]->model;
        // Petite bête : pas plus vifs (cadence en racine de la taille).
        step(h.gait, h.speed, m.strideLength(h.speed, hs.walkSpeed, hs.gallopSpeed) * std::sqrt(lengthOf(a) / horseModel_.length()));
    };
    for (const ShownAnimal& a : animalsShown_) animal(a);
    if (riddenHorse_ >= 0) animal(ShownAnimal{-1, riddenHorse_});
    const world::EnemySettings& es = enemies_.settings();
    for (int i : enemiesShown_) {
        world::Enemy& e = enemies_.enemies()[static_cast<size_t>(i)];
        const float speed = std::fabs(e.speed);
        const float length = world::isBeast(e.kind)
                                 ? beastModels_[static_cast<size_t>(e.kind) - world::kHumanoidKinds].strideLength(
                                       speed, es.walkSpeed, es.runSpeed * world::EnemyCamps::info(e.kind).speed)
                                 : enemyModels_[static_cast<size_t>(e.kind)].strideLength(speed, es.walkSpeed, es.runSpeed);
        step(e.gait, speed, length);
    }
    for (int i : villagersShown_) {
        world::Villager& v = villagers_.all()[static_cast<size_t>(i)];
        const render::CharacterModel& m = villagerModels_[static_cast<size_t>(v.look) % villagerModels_.size()];
        step(v.gait, v.speed, m.strideLength(v.speed, world::Player::kWalkSpeed, world::Player::kRunSpeed));
    }
}

void App::placeWildlife() {
    animalsShown_.clear();   // les numéros des bêtes changent
    for (size_t k = 0; k < wildlife_.size(); ++k) {
        world::HorseHerds& herds = wildlife_[k]->herds;
        herds.place(*island_, grid_.get(), places_, materials_.animals[k].herds);
        if (const int n = herds.nearest(spawnX_, spawnZ_, 1e6f); n >= 0) {
            const world::Horse& h = herds.horses()[static_cast<size_t>(n)];
            TraceLog(LOG_INFO, "ANIMALS: %d %s, nearest to spawn at %.1f,%.1f", static_cast<int>(herds.horses().size()), materials_.animals[k].name.c_str(),
                     static_cast<double>(h.x), static_cast<double>(h.z));
        }
    }
}

void App::drawAnimal(ShownAnimal a, Vector3 feet, Vector3 view, float clipBelow) {
    const world::Horse& h = animalAt(a);
    const world::HorseSettings& s = (a.kind < 0 ? herds_ : wildlife_[static_cast<size_t>(a.kind)]->herds).settings();
    render::AnimalModel& model = a.kind < 0 ? horseModel_ : wildlife_[static_cast<size_t>(a.kind)]->model;
    const render::AnimalModel::Rest rest = h.mode == world::Horse::Mode::Graze ? render::AnimalModel::Rest::Graze
                                           : (h.seed & 1U) != 0U                ? render::AnimalModel::Rest::HeadLow
                                                                                : render::AnimalModel::Rest::Stand;
    model.pose(h.speed, s.walkSpeed, s.gallopSpeed, rest, h.restTime, h.gait);
    model.draw(feet, h.heading, view, clipBelow, coatOf(a), h.seed);
}

const render::Coat* App::coatOf(ShownAnimal a) {
    const world::Horse& h = animalAt(a);
    if (a.kind < 0) return coatOf("horse", h.seed, -1);   // la même partout où on le mène
    return coatOf(materials_.animals[static_cast<size_t>(a.kind)].name.c_str(), h.seed, h.biome);
}

float App::lengthOf(ShownAnimal a) {
    const float length = a.kind < 0 ? horseModel_.length() : wildlife_[static_cast<size_t>(a.kind)]->model.length();
    const render::Coat* coat = coatOf(a);
    return length * (coat != nullptr ? coat->size : 1.0f);
}

const render::Coat* App::coatOf(const char* animal, std::uint32_t seed, int biome) const {
    const auto coats = materials_.coats.find(animal);
    return coats == materials_.coats.end() ? nullptr : render::pickCoat(coats->second, seed, biome);
}

void App::updateRiding(const world::MoveIntent& intent, float dt) {
    herds_.ride(riddenHorse_, intent, dt, *island_, grid_.get(), player_.wadeDistance);
    const world::Horse& h = herds_.horses()[static_cast<size_t>(riddenHorse_)];
    const world::HorseSettings& s = herds_.settings();
    // Le cavalier suit le dos : il monte et descend avec les foulées.
    const float bounce = 0.05f * std::sin(h.gait * 4.0f * PI) * std::clamp(h.speed / s.trotSpeed, 0.0f, 1.0f);
    const Vector3 feet = horseFeet(h);
    // La selle est un peu en avant du milieu (la boîte du modèle va de la
    // queue au museau) : kSaddleForward m vers l'encolure.
    const float fx = std::sin(h.heading), fz = std::cos(h.heading);
    player_.carry(h.x + fx * kSaddleForward, feet.y + horseModel_.saddleHeight() - kRiderSeat + bounce, h.z + fz * kSaddleForward, h.heading,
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
        if (!it.model.empty() && it.id == it.base) hero_.loadProp(it.id, folder + "items/" + it.model + ".gltf");
    }
    hero_.loadProp("hand_bell", editableDataPath("assets/models/props/hand_bell.glb"));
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
        return st.empty() ? std::string{} : items_[st.item].base;
    };
    hero_.hold(0, held(core::Slot::MainHand));
    hero_.hold(1, held(core::Slot::OffHand));
}

// --- Parties sauvegardées -------------------------------------------------------

bool App::saveGame(int slot) {
    // Après la Première Cloche, le jeu est fini : rien n'est sauvegardé (Continuer reprend avant).
    if (!island_ || !island_->hasMap() || playerDead_ || quests_.dawnRisen()) return false;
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
    s.hour = hour_;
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
    s.questsDone = quests_.finished;
    s.storyChapter = quests_.storyChapter;
    s.codex = lore_.knownIds();
    for (const Quest& q : quests_.active) s.quests.push_back(QuestBook::encode(q));
    for (const auto& r : quests_.resting) {
        if (r.second > playTime_) s.questRest.push_back(r);
    }

    bool ok = s.write(saveSlotPath(slot));
    if (ok && !exploration_.empty()) ok = exploration_.save(saveExplorationPath(slot));
    if (slot == 0) lastAutosave_ = time_;
    if (ok && slot >= 0) lastSave_ = slot;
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
    // Le héros peut être mort ou empoisonné : pas dans la partie reprise.
    playerDead_ = false;
    deathTime_ = 0.0f;
    poison_ = 0.0f;
    hero_.revive();
    routeOn_ = false;
    route_.clear();
    bellTime_ = 1e9f;
    populateWorld();
    // Ce que la partie a changé : sacs au sol, herbe cueillie, coffres
    // ouverts (ce qui y reste), marchands (leur or, leur stock).
    for (const SaveGame::Loot& l : s.loot) pickups_.addLoot(l.x, l.z, l.what.gold, l.what.items, time_, l.left);
    for (const auto& [seed, left] : s.herbs) pickups_.regrowLater(seed, time_, left);
    for (const SaveGame::Chest& c : s.chests) pickups_.restoreChest(c.id, c.what.gold, c.what.items);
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
    // Quêtes : retrouvées dans le monde par leurs graines.
    dialog_.close();
    journal_.close();
    quests_.active.clear();
    quests_.finished = std::max(s.questsDone, 0);
    quests_.resting = s.questRest;
    quests_.storyChapter = std::clamp(s.storyChapter, 0, quests_.chapterCount());
    lore_.setKnown(s.codex);
    // Partie reprise : on connaît les touches, sauf (sans l'exercice) celles du combat.
    lessons_ = kBell | kCharge | kRiposte | (knows(kTrained) ? 0U : kFightLessons);
    if (quests_.handBell()) learn(lore_.find("cloche_a_main"));   // partie d'avant la cloche, plus loin que son chapitre
    std::vector<Quest> lost;
    for (const std::string& r : s.quests) {
        Quest q, story;
        std::string offer;
        if (!QuestBook::decode(r, q)) q.giver = 0;
        // Chapitre de l'histoire : refait d'après story.ini, où l'on en était.
        if (q.chapter >= 0 && quests_.storyQuest(q.chapter, questWorld(), story, offer)) {
            story.progress = std::min(q.progress, story.total);
            quests_.active.push_back(story);
        } else if (q.chapter < 0 && q.giver != 0 && quests_.resolve(q, questWorld())) {
            quests_.active.push_back(q);
        } else {
            TraceLog(LOG_WARNING, "SAVE: quest [%s] not found in the world, dropped", r.c_str());
            if (q.chapter < 0 && q.giver != 0) lost.push_back(q);
        }
    }
    for (const Quest& q : quests_.active) {
        if (q.kind == Quest::Kind::Bounty && !q.ready()) markChief(q, true);
    }

    // Joueur : posé au sol (ou dans l'eau où il était), tourné comme avant.
    player_.spawn(s.x, s.z);
    player_.carry(s.x, std::max(island_->heightAt(s.x, s.z), island_->waterLevelAt(s.x, s.z) - player_.swimDepth), s.z, s.facing, 0.0f,
                  0.0f);
    applyGains();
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
    // Quêtes que le monde n'a plus : l'objet confié est repris (ni jeté ni
    // vendu, il resterait dans le sac), et le joueur le sait.
    for (const Quest& q : lost) takeQuestItem(q);
    if (!lost.empty()) hud_.notify(lost.size() == 1 ? "Une quête de cette partie n'existe plus : elle est abandonnée" : "Des quêtes de cette partie n'existent plus : elles sont abandonnées");
    // Quêtes : où l'on en est d'après le sac (sans avis) ; coffre des objets
    // pas encore trouvés, tel qu'on l'a laissé.
    quests_.onBag(inventory_, items_);
    for (Quest& q : quests_.active) {
        if (q.kind != Quest::Kind::Fetch || q.ready()) continue;
        beginFetch(q);
        for (const SaveGame::Chest& c : s.chests) {
            if (c.id == questChestId(q)) pickups_.restoreChest(c.id, c.what.gold, c.what.items);
        }
    }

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
    if (s.hour >= 0.0f && config_.hour < 0.0f) hour_ = std::fmod(s.hour, 24.0f);

    // Carte : l'exploration de cette partie (sinon on garde celle en cours).
    world::Exploration explored;
    explored.init(island_->bounds());
    if (explored.load(saveExplorationPath(slot))) exploration_ = std::move(explored);

    playTime_ = s.playTime;
    lastAutosave_ = time_;
    lastSave_ = slot;
    currentPlace_ = -1;   // le nom du lieu s'affiche en arrivant
    for (TrailPoint& t : trail_) t = TrailPoint{};
    // Caméra et premières zones de sol autour de la nouvelle place.
    cameraRig_.setTarget(Vector3{player_.x(), island_->heightAt(player_.x(), player_.z()) + 0.8f, player_.z()});
    chunks_.update(detailCamera(), true);
    TraceLog(LOG_INFO, "SAVE: %s loaded (%.0f,%.0f, %s, %.0f min played)", saveSlotName(slot).c_str(), static_cast<double>(s.x),
             static_cast<double>(s.z), s.place.empty() ? "-" : s.place.c_str(), static_cast<double>(s.playTime / 60.0f));
    return true;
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
        if (h.speed > herds_.settings().trotSpeed + 0.5f) effort = materials_.stamina.gallop;
    } else if (player_.swimming()) {
        if (intent.run && player_.speed() > world::Player::kSwimSpeed + 0.2f) effort = 10.0f;
    } else if (intent.run && !player_.airborne() && player_.speed() > world::Player::kWalkSpeed * 1.3f) {
        effort = materials_.stamina.run;
    } else if (guarding_ || hero_.charging()) {
        effort = 1.0f;   // bouclier ou arme levés : elle ne revient pas
    }
    if (player_.events().jumped) vitals_.spend(5.0f);
    const bool exhausted = vitals_.exhausted;
    vitals_.update(dt, effort);
    if (exhausted && !vitals_.exhausted && enemyFighting()) lessons_ &= ~kBreath;
    hud_.update(dt, vitals_);
}

// --- Combat ---------------------------------------------------------------------

void App::startAttack() {
    // À pied seulement (ni à cheval, ni en barque, ni en l'air, ni à la nage),
    // et pas essoufflé.
    if (!canFight() || hero_.ringing()) return;
    const bool armed = !inventory_.slots[static_cast<size_t>(Slot::MainHand)].empty();
    const bool riposte = armed && riposteTime_ > 0.0f && !hero_.attacking();
    if (!hero_.attack(armed, riposte)) return;
    if (riposte) {
        riposteTime_ = 0.0f;
        lessons_ &= ~kRiposte;
        TraceLog(LOG_INFO, "COMBAT: riposte");
    }
    vitals_.spend(armed ? kAttackStamina : 0.5f * kAttackStamina);
    audio_.play(Sfx::Swing, armed ? 0.3f : 0.15f, 0.0f, armed ? 1.0f : 1.35f);   // l'arme (ou le poing) fend l'air
    if (riposte || ++blows_ % 3 == 0) audio_.play(Sfx::HeroEffort, 0.35f);   // un souffle d'effort, pas à chaque coup
    // Le coup se tourne vers l'ennemi debout le plus proche (à moins de
    // 2,8 m) : on frappe à la souris sans avoir à se placer au degré près.
    if (const world::Enemy* target = nearestEnemy(2.8f)) player_.face(std::atan2(target->x - player_.x(), target->z - player_.z()));
    enemies_.swing(player_.x(), player_.z(), player_.facing());
}

bool App::onFoot() const {
    return boardedBoat_ < 0 && riddenHorse_ < 0 && !player_.airborne() && !player_.swimming() && !player_.dashing();
}

bool App::canFight() const { return onFoot() && !vitals_.exhausted; }

const world::Enemy* App::nearestEnemy(float range, bool striking) const {
    const world::Enemy* nearest = nullptr;
    float best = range;
    for (const world::Enemy& e : enemies_.enemies()) {
        float d = std::hypot(e.x - player_.x(), e.z - player_.z()) - world::EnemyCamps::info(e.kind).radius;
        if (!e.alive() || d >= range) continue;
        const float strike = world::EnemyCamps::strikeIn(e);
        if (striking && strike >= 0.0f) d = strike - 100.0f;   // passe avant tous ceux qui ne frappent pas
        if (d < best) {
            best = d;
            nearest = &e;
        }
    }
    return nearest;
}

void App::startDodge(const world::MoveIntent& intent) {
    if (!canFight()) return;
    float dx = intent.x, dz = intent.z;
    if (std::hypot(dx, dz) < 0.1f) {   // sans direction : en arrière
        dx = -std::sin(player_.facing());
        dz = -std::cos(player_.facing());
    }
    player_.dash(dx, dz);
    hero_.stopAction();
    vitals_.spend(materials_.combat.dodge);
    audio_.play(Sfx::Swing, 0.22f, 0.0f, 0.7f);   // l'air déplacé, plus grave qu'une lame
    if (enemyFighting()) lessons_ &= ~kDodge;
    if (trainee_ >= 0 && world::EnemyCamps::strikeIn(enemies_.enemies()[static_cast<size_t>(trainee_)]) >= 0.0f) drilled(kDodgeDrill);
}

void App::updateGuard(world::MoveIntent& intent, bool allowed, float dt) {
    riposteTime_ -= dt;
    const Controls& keys = settings_.controls;
    bool scripted = false;
    for (const float at : config_.blockAt) scripted = scripted || (time_ >= at && time_ < at + 1.0f);
    const bool wanted = allowed && (keys.down(Action::Block) || scripted);
    const bool shield = !inventory_.slots[static_cast<size_t>(Slot::OffHand)].empty();
    if (allowed && keys.pressed(Action::Block) && !shield && canFight()) {
        hud_.notify("Pas de bouclier au bras (" + keys.keyName(Action::Inventory) + " : inventaire)");
    }
    const bool raised = wanted && shield && canFight() && !hero_.attacking() && !hero_.ringing();
    if (raised && !guarding_) {
        parryReady_ = guardTime_ >= kParryRest;
        guardTime_ = 0.0f;
        audio_.play(Sfx::EquipArmor, 0.35f);
    } else if (!raised && guarding_) {
        guardTime_ = 0.0f;
    }
    guarding_ = raised;
    guardTime_ += dt;
    if (!guarding_) return;
    // Pas à pas derrière le bouclier, tourné vers celui qui va frapper (sinon le plus proche).
    intent.x *= 0.55f;
    intent.z *= 0.55f;
    intent.run = intent.jump = false;
    if (const world::Enemy* e = nearestEnemy(7.0f, true)) {
        intent.look = true;
        intent.lookAt = std::atan2(e->x - player_.x(), e->z - player_.z());
    }
}

bool App::blockStrike(const world::EnemyStrike& s) {
    if (!guarding_) return false;
    const float dx = s.fromX - player_.x(), dz = s.fromZ - player_.z(), d = std::hypot(dx, dz);
    if (std::fabs(std::remainder(std::atan2(dx, dz) - player_.facing(), 2.0f * PI)) > 75.0f * DEG2RAD) return false;   // de côté, dans le dos
    if (parryReady_ && guardTime_ <= kParryTime) {   // juste à temps : l'ennemi est sonné, sans rien coûter
        enemies_.stagger(s.enemy, kParryStun);
        if (knows(kRiposteId)) riposteTime_ = kRiposteTime;
        hero_.shieldHit();
        audio_.playAt(Sfx::Parry, s.fromX, s.fromZ, 0.7f);
        TraceLog(LOG_INFO, "COMBAT: perfect block, enemy stunned");
        lessons_ &= ~kBlock;
        drilled(kBlockDrill);
        return true;
    }
    const float cost = materials_.combat.block * static_cast<float>(s.damage);
    const bool held = vitals_.stamina > cost;
    vitals_.spend(cost);
    if (!held) {   // à bout de souffle : la garde cède, le coup passe
        TraceLog(LOG_INFO, "COMBAT: guard broken");
        return false;
    }
    hero_.shieldHit();
    audio_.playAt(Sfx::Block, s.fromX, s.fromZ, 1.0f);
    if (d > 1e-3f) player_.nudge(-dx / d * 0.12f, -dz / d * 0.12f);
    TraceLog(LOG_INFO, "COMBAT: blocked a blow of %d (stamina %.0f left)", s.damage, static_cast<double>(vitals_.stamina));
    lessons_ &= ~kBlock;
    drilled(kBlockDrill);
    return true;
}

void App::applyGains() {
    const Vitals base;
    const QuestBook::Gains g = quests_.gains();
    vitals_.healthMax = base.healthMax + static_cast<float>(g.health);
    vitals_.staminaMax = base.staminaMax + static_cast<float>(g.stamina);
    vitals_.manaMax = base.manaMax + static_cast<float>(g.mana);
}

float App::bellMana() const { return std::max(materials_.combat.bellMana - static_cast<float>(quests_.gains().bellMana), 0.0f); }

float App::bellRange() const { return materials_.combat.bellRange + static_cast<float>(quests_.gains().bellRange); }

void App::ringHandBell() {
    // Même essoufflé (elle ne coûte que de la mana) ou au milieu d'un coup, qui est abandonné.
    if (!onFoot() || hero_.ringing()) return;
    if (!quests_.handBell()) {
        hud_.notify("Vous n'avez pas de cloche à main");
        return;
    }
    if (vitals_.mana < bellMana()) {
        hud_.notify("Pas assez de mana pour la cloche");
        audio_.play(Sfx::UiError, 0.4f);
        return;
    }
    vitals_.mana -= bellMana();
    hero_.stopAction();
    hero_.ringBell("hand_bell");
    bellTime_ = -kBellLift;
    lessons_ &= ~kBell;
}

void App::updateHandBell(float dt) {
    const bool before = bellTime_ < 0.0f;
    bellTime_ += dt;
    auto& list = enemies_.enemies();
    if (before && bellTime_ >= 0.0f) {   // elle sonne : l'onde part, chaque mort à portée l'entendra à son passage
        bellAt_ = Vector2{player_.x(), player_.z()};
        bellHeard_.clear();
        const float range = bellRange();
        for (size_t i = 0; i < list.size(); ++i) {
            const float d = std::hypot(list[i].x - bellAt_.x, list[i].z - bellAt_.y);
            const bool there = list[i].alive() || list[i].stateTime < world::EnemyCamps::kCorpseTime;   // abattu : il ne se relèvera pas
            if (there && world::isUndead(list[i].kind) && d <= range) bellHeard_.emplace_back(static_cast<int>(i), d / kBellSpeed);
        }
        if (bellHeard_.empty()) hud_.notify("Aucun mort à portée de la cloche");
        audio_.play(Sfx::Bell, 0.7f, 0.0f, 3.0f);   // la grande cloche, une douzième plus haut
        TraceLog(LOG_INFO, "COMBAT: hand bell rings, %d dead in range (mana %.0f left)", static_cast<int>(bellHeard_.size()), static_cast<double>(vitals_.mana));
    }
    bellHeard_.erase(std::remove_if(bellHeard_.begin(), bellHeard_.end(), [&](const std::pair<int, float>& heard) {
        if (bellTime_ < heard.second) return false;
        const world::Enemy& e = list[static_cast<size_t>(heard.first)];
        if (e.alive() && (e.chief || e.kind == world::EnemyKind::Warrior)) {
            enemies_.stagger(heard.first, kBellStun);
        } else if (enemies_.layDown(heard.first)) {
            questKill(heard.first);   // compte pour les quêtes, mais sans butin
        }
        TraceLog(LOG_INFO, "COMBAT: %s %s by the hand bell", world::EnemyCamps::info(e.kind).name, e.alive() ? "stunned" : "laid down");
        return true;
    }), bellHeard_.end());
}

App::MeleeReach App::meleeReach() const {
    // Portée : arme en main ou poing ; arc devant le joueur.
    const bool armed = !inventory_.slots[static_cast<size_t>(Slot::MainHand)].empty();
    MeleeReach r;
    r.x = player_.x();
    r.z = player_.z();
    r.facing = player_.facing();
    r.armed = armed;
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
    MeleeReach r = meleeReach();
    const bool charged = hero_.charge() >= 1.0f;
    if (charged) {
        vitals_.spend(kAttackStamina);
        lessons_ &= ~kCharge;
    }
    r.damage = static_cast<int>(std::lround(static_cast<float>(r.damage) * (charged ? kChargedBlow : hero_.riposting() ? kRiposteBlow : 1.0f)));
    auto& list = enemies_.enemies();
    for (size_t i = 0; i < list.size(); ++i) {
        world::Enemy& e = list[i];
        if (!e.alive() || !r.touches(e.x, e.z, world::EnemyCamps::info(e.kind).radius)) continue;
        if (enemies_.wards(static_cast<int>(i), r.x, r.z, charged)) {
            const bool open = e.stun > 0.0f;   // sa garde cède
            audio_.playAt(Sfx::Block, e.x, e.z, 1.0f, 30.0f, open ? 0.7f : 1.15f);
            TraceLog(LOG_INFO, "COMBAT: blow stopped by a shield%s", open ? ", guard broken" : "");
            continue;
        }
        const bool trainee = static_cast<int>(i) == trainee_;
        const int damage = trainee && drill_ < kFinishDrill ? std::min(r.damage, e.health - 1) : r.damage;   // l'exercice n'est pas fini : il ne tombe pas
        const bool killed = enemies_.hurt(static_cast<int>(i), damage, r.x, r.z, time_);
        if (killed) {
            dropLoot(e);
            questKill(static_cast<int>(i));
        }
        lessons_ &= ~kAttack;
        if (trainee) drilled(kStrikeDrill);
        audio_.playAt(world::isUndead(e.kind) ? Sfx::HitBone : r.armed ? Sfx::HitFlesh : Sfx::Punch, e.x, e.z, r.armed ? 0.9f : 0.6f);   // le cri ou la chute : enemySounds
        TraceLog(LOG_INFO, "COMBAT: %s hit for %d (%d left)%s%s", world::EnemyCamps::info(e.kind).name, r.damage, e.health, charged ? ", charged" : "",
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
        if (c.group != world::kSkeletonCamp || world::unitFloat(world::hash32(c.seed ^ 0xc4e57U)) >= items_.chestCamps) continue;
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
    // Un marchand par ville et maison de marchands, un par forge, auberge,
    // chapelle et étal. Stock selon sa sorte ([merchant], [merchant.forge]...,
    // une sorte d'étal tirée avec sa graine) : ce qu'il vend toujours
    // (always), plus quelques objets tirés avec sa graine (sometimes) ; le
    // même à chaque chargement.
    merchants_.place(*island_, grid_.get(), places_);
    // Colporteurs : une part des voyageurs des routes (même tirage à chaque
    // chargement, d'après la graine du voyageur).
    int pedlars = 0;
    auto& folk = villagers_.all();
    for (size_t i = 0; i < folk.size(); ++i) {
        world::Villager& v = folk[i];
        v.pedlar = v.route >= 0 && world::unitFloat(world::hash32(v.seed + 29U)) < materials_.map.towns.roadPedlars;
        if (!v.pedlar) continue;
        world::Merchant m;
        m.kind = "pedlar";
        m.x = v.x;
        m.z = v.z;
        m.seed = world::hash32(v.seed + 31U);
        m.walker = static_cast<int>(i);
        merchants_.all().push_back(m);
        ++pedlars;
    }
    int byTrade[10] = {};
    for (world::Merchant& m : merchants_.all()) {
        std::string kind = m.kind;   // passeur : « ferry »
        switch (m.trade) {
            case world::Trade::Forge: kind = "forge";
                m.look = 1;
                break;
            case world::Trade::Chapel: kind = "chapel";
                m.look = 2;
                break;
            case world::Trade::Inn: kind = "inn";
                m.look = 3;
                break;
            case world::Trade::Stall:
                if (!items_.stallKinds.empty()) kind = items_.stallKinds[world::hash32(m.seed + 17U) % items_.stallKinds.size()];
                m.look = (m.seed & 8U) != 0U ? 0 : 3;
                break;
            default: m.look = static_cast<int>(m.seed % 2U); break;   // voyageur ou fourreur
        }
        ++byTrade[static_cast<int>(m.trade) % 10];
        const ItemCatalog::MerchantStock& st = items_.stockOf(kind);
        m.kind = kind;
        m.title = st.title;
        m.talk = st.talk;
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
    TraceLog(LOG_INFO, "MERCHANTS: %d in the towns (%d town, %d smiths, %d innkeepers, %d priests, %d stalls)",
             static_cast<int>(merchants_.all().size()) - pedlars, byTrade[static_cast<int>(world::Trade::None)] - pedlars, byTrade[static_cast<int>(world::Trade::Forge)],
             byTrade[static_cast<int>(world::Trade::Inn)], byTrade[static_cast<int>(world::Trade::Chapel)], byTrade[static_cast<int>(world::Trade::Stall)]);
    int ferries = 0, lands = 0;
    for (const world::Merchant& m : merchants_.all()) {
        if (m.kind != "ferry") continue;
        ++ferries;
        lands = std::max(lands, m.land + 1);
    }
    TraceLog(LOG_INFO, "FERRIES: %d on the quays, on %d lands", ferries, lands);
    TraceLog(LOG_INFO, "PEDLARS: %d on the roads", pedlars);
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
                if (d < bestD && d > 60.0f && c.route < 0) {   // pas les patrouilles (elles bougent)
                    bestD = d;
                    best = &c;
                }
            }
            if (best == nullptr) continue;
            const std::string& t = dialogue_.camps[static_cast<size_t>(best->group)];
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
    int learned = -1;
    // Rumeur de son royaume ou de sa foi (lore.ini), qui fait connaître une entrée du codex.
    if (v.place >= 0 && static_cast<size_t>(v.place) < places_.size() &&
        world::unitFloat(world::hash32(v.seed + 104729U * static_cast<std::uint32_t>(count + 1))) < lore_.rumorChance) {
        const world::Place& p = places_[static_cast<size_t>(v.place)];
        std::vector<std::pair<int, size_t>> said;
        std::vector<int> topics = lore_.about(p.realm, p.faith, "");
        for (const std::string& id : lore_.common) topics.push_back(lore_.find(id));
        for (const int e : topics) {
            if (e < 0) continue;
            for (size_t r = 0; r < lore_.entries[static_cast<size_t>(e)].rumors.size(); ++r) said.emplace_back(e, r);
        }
        if (!said.empty()) {
            const auto [e, r] = said[(v.seed + static_cast<std::uint32_t>(count)) % said.size()];
            const auto& [line, about] = lore_.entries[static_cast<size_t>(e)].rumors[r];
            text = line;
            learned = about.empty() ? e : lore_.find(about);
        }
    }
    if (text.empty() && world::unitFloat(world::hash32(v.seed + 7919U * static_cast<std::uint32_t>(count + 1))) < dialogue_.rumorChance) text = rumor(v, count);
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
    learn(learned);
}

void App::learn(int entry) {
    if (!lore_.learn(entry)) return;
    const Lore::Entry& e = lore_.entries[static_cast<size_t>(entry)];
    hud_.notify("Codex : " + e.title);
    TraceLog(LOG_INFO, "CODEX: learned \"%s\" (%d of %d)", e.id.c_str(), lore_.knownCount(), static_cast<int>(lore_.entries.size()));
}

void App::openBook(const Lore::Book& book, int page) {
    // Une page par boîte : « Page suivante » jusqu'à la dernière, puis « Fermer ».
    // Le livre fait connaître ses entrées du codex dès qu'on l'ouvre.
    if (page >= static_cast<int>(book.pages.size())) return;
    if (page == 0) {
        for (const std::string& id : book.unlocks) learn(lore_.find(id));
    }
    reading_ = &book;
    readingPage_ = page;
    talkMerchant_ = talkVillager_ = -1;
    answers_.clear();
    std::vector<std::string> labels;
    if (page + 1 < static_cast<int>(book.pages.size())) {
        labels.push_back("Page suivante");
        answers_.push_back(Answer::Page);
    }
    labels.push_back("Fermer");
    answers_.push_back(Answer::Bye);
    const std::string folio = book.pages.size() > 1 ? "  ·  " + std::to_string(page + 1) + " / " + std::to_string(book.pages.size()) : "";
    dialog_.open(book.title + folio, book.pages[static_cast<size_t>(page)], labels);
    audio_.play(page == 0 ? Sfx::UiOpen : Sfx::UiMove, 0.45f);
    TraceLog(LOG_INFO, "BOOK: \"%s\" page %d", book.id.c_str(), page + 1);
}

void App::readInscription() {
    // Tombe : une épitaphe tirée par sa graine. Monument : des signes de la
    // langue du jour, que personne ne lit ; une fois qu'on a appris à les
    // lire (story.ini, chapitre translated_after de lore.ini), leur sens.
    talkMerchant_ = talkVillager_ = -1;
    answers_ = {Answer::Bye};
    const bool monument = inscriptionHere_ == 1;
    const bool translated = monument && !lore_.monumentTranslation.empty() && quests_.chapterDone(lore_.translatedAfter);
    Quest* q = translated ? trialQuest() : nullptr;   // la pierre qui dit où est l'éclat
    if (q != nullptr && (quests_.trial(*q) != Trial::Riddle || std::hypot(player_.x() - trialAt_.x, player_.z() - trialAt_.y) > 12.0f)) q = nullptr;
    const std::string text = monument ? lore_.runes(inscriptionSeed_) + "\n\n" + (q != nullptr ? quests_.trialRiddle(*q) : translated ? lore_.monumentTranslation : lore_.monumentText)
                                      : lore_.epitaph(inscriptionSeed_);
    if (text.empty()) return;
    dialog_.open(monument ? lore_.monumentTitle : lore_.graveTitle, text, {"Fermer"});
    audio_.play(Sfx::UiOpen, 0.45f);
    TraceLog(LOG_INFO, "INSCRIPTION: \"%s\"", text.c_str());
    if (monument) learn(lore_.find(lore_.monumentCodex));
    if (translated) learn(lore_.find(lore_.translationCodex));
    if (q != nullptr && q->stage == 0) startTrial(*q);
}

void App::openTrade(int merchant) {
    if (merchant < 0 || static_cast<size_t>(merchant) >= merchants_.all().size()) return;
    trading_ = merchant;
    tradeScreen_.open();
    audio_.play(Sfx::UiOpen, 0.55f);
    const world::Merchant& m = merchants_.all()[static_cast<size_t>(merchant)];
    TraceLog(LOG_INFO, "TRADE: with %s of %s", m.title.c_str(), m.place.c_str());
}

QuestWorld App::questWorld() const {
    QuestWorld w;
    w.enemies = &enemies_;
    w.merchants = &merchants_.all();
    w.villagers = &villagers_.all();
    w.places = &places_;
    return w;
}

QuestGiver App::giverOf(int merchant, int villager) const {
    QuestGiver g;
    if (merchant >= 0) {
        const world::Merchant& m = merchants_.all()[static_cast<size_t>(merchant)];
        g.seed = m.seed;
        g.trade = m.kind;
        g.title = m.title;
        g.town = m.place;
        g.x = m.x;
        g.z = m.z;
    } else if (villager >= 0) {
        const world::Villager& v = villagers_.all()[static_cast<size_t>(villager)];
        g.guard = v.role == world::VillagerRole::Guard;
        g.seed = v.seed;
        g.trade = g.guard ? "guard" : "";
        g.title = g.guard ? "Garde" : "Habitant";
        g.town = v.place >= 0 && static_cast<size_t>(v.place) < places_.size() ? places_[static_cast<size_t>(v.place)].name : "";
        g.x = v.homeX;
        g.z = v.homeZ;
    }
    return g;
}

void App::say(const std::string& text, std::vector<std::pair<std::string, Answer>> answers) {
    const QuestGiver g = giverOf(talkMerchant_, talkVillager_);
    std::vector<std::string> labels;
    answers_.clear();
    for (auto& [label, a] : answers) {
        labels.push_back(label);
        answers_.push_back(a);
    }
    dialogAge_ = 0.0f;
    dialog_.open(g.town.empty() ? g.title : g.title + "  ·  " + g.town, text, labels);
}

void App::openTalk(int merchant, int villager) {
    // Commerce (marchand) ou Parler (garde), Travail s'il en donne, Remettre
    // la lettre s'il en attend une. Un marchand sans rien d'autre : le
    // commerce directement.
    lessons_ &= ~kTalk;
    talkMerchant_ = merchant;
    talkVillager_ = villager;
    const QuestGiver g = giverOf(merchant, villager);
    std::vector<std::pair<std::string, Answer>> answers;
    // Histoire : le donneur du chapitre suivant, ou celui du chapitre en
    // cours (rappel, fin) ; en premier.
    const int story = quests_.storyActive();
    QuestGiver next;
    if (story >= 0) {
        const Quest& q = quests_.active[static_cast<size_t>(story)];
        if (q.giver == g.seed && q.kind != Quest::Kind::Courier) answers.emplace_back("« " + quests_.title(q) + " »", Answer::Story);
    } else if (quests_.storyGiver(quests_.storyChapter, questWorld(), next) && next.seed == g.seed) {
        answers.emplace_back("« " + quests_.chapterTitle(quests_.storyChapter) + " »", Answer::Story);
    }
    if (const int d = merchant >= 0 ? quests_.deliveryFor(g.seed) : -1; d >= 0) {
        const Quest& q = quests_.active[static_cast<size_t>(d)];
        const int item = items_.find(q.want);
        answers.emplace_back(q.chapter >= 0 && item >= 0 ? "Remettre : " + items_[item].name : std::string("Remettre la lettre"), Answer::Deliver);
    }
    if (g.trade == "ferry") answers.emplace_back("Traversée", Answer::Ferry);
    else answers.emplace_back(merchant >= 0 ? "Commerce" : "Parler", merchant >= 0 ? Answer::Trade : Answer::Talk);
    if (merchant >= 0 && g.trade == "forge" && !toForge().empty()) answers.emplace_back("Renforcer", Answer::Forge);
    if (quests_.gives(g.trade)) {
        const int q = quests_.questOf(g.seed);
        answers.emplace_back(q >= 0 && quests_.active[static_cast<size_t>(q)].ready() ? "Travail (c'est fait)" : "Travail", Answer::Work);
    }
    if (g.guard && nextMove() != nullptr) answers.emplace_back("Apprendre un coup", Answer::Learn);
    if (g.guard) answers.emplace_back("M'exercer", Answer::Train);
    if (answers.size() == 1) {
        if (g.trade == "ferry") ferryTalk();
        else if (merchant >= 0) openTrade(merchant);
        else talkTo(villager);
        return;
    }
    answers.emplace_back("Au revoir", Answer::Bye);
    say(merchant >= 0 ? quests_.hello : quests_.helloGuard, answers);
    audio_.play(Sfx::UiOpen, 0.45f);
}

void App::answer(int choice) {
    if (choice < 0 || static_cast<size_t>(choice) >= answers_.size()) return;
    const QuestGiver g = giverOf(talkMerchant_, talkVillager_);
    switch (answers_[static_cast<size_t>(choice)]) {
        case Answer::Ferry: ferryTalk(); break;
        case Answer::Sail:
            if (static_cast<size_t>(choice) < sailTo_.size()) sail(sailTo_[static_cast<size_t>(choice)]);
            break;
        case Answer::Learn: learnMove(); break;
        case Answer::Train: startTraining(); break;
        case Answer::Forge: forgeTalk(); break;
        case Answer::ForgePick:
            if (static_cast<size_t>(choice) < forgeable_.size()) forgePrice(forgeable_[static_cast<size_t>(choice)]);
            break;
        case Answer::ForgeDo: forge(forging_); break;
        case Answer::Trade: openTrade(talkMerchant_); break;
        case Answer::Talk: talkTo(talkVillager_); break;
        case Answer::Work: work(); break;
        case Answer::Story: storyTalk(); break;
        case Answer::Deliver: {
            const int q = quests_.deliveryFor(g.seed);
            if (q < 0) break;
            const Quest quest = quests_.active[static_cast<size_t>(q)];
            inventory_.take(items_.find(quest.want.empty() ? quests_.courierItem : quest.want), 1);   // la lettre quitte le sac
            reward(q);
            storyNextAfter(quests_.done(quest));
            break;
        }
        case Answer::Accept: {
            if (offered_.kind == Quest::Kind::Courier) {
                const int letter = items_.find(offered_.want.empty() ? quests_.courierItem : offered_.want);
                if (letter >= 0 && inventory_.canCarry(items_, letter) != Inventory::Carry::Ok) {
                    say(quests_.full, {{"Au revoir", Answer::Bye}});
                    break;
                }
                if (letter >= 0) inventory_.add(items_, letter, 1);
            }
            quests_.active.push_back(offered_);
            if (offered_.chapter >= 0) sceneQueued_ = quests_.chapterScene(offered_.chapter, false);
            if (offered_.kind == Quest::Kind::Fetch) beginFetch(quests_.active.back());
            if (offered_.kind == Quest::Kind::Bounty) markChief(offered_, true);
            hud_.showQuest(offered_.chapter >= 0 ? quests_.storyLabel + " : " + quests_.storyTitle : quests_.noticeNew, quests_.title(offered_));
            audio_.play(Sfx::Pickup, 0.6f);
            TraceLog(LOG_INFO, "QUEST: accepted \"%s\" from %s of %s (%s)", quests_.title(offered_).c_str(), g.title.c_str(), g.town.c_str(),
                     QuestBook::encode(offered_).c_str());
            if (offered_.chapter == 0 && !knows(kTrained)) say(dialogue_.drillOffer, {{"M'exercer", Answer::Train}, {"Je sais me battre", Answer::Bye}});
            break;
        }
        case Answer::Page:
            if (reading_ != nullptr) openBook(*reading_, readingPage_ + 1);
            break;
        case Answer::Bye: break;
    }
}

bool App::knows(const char* move) const {
    const int entry = lore_.find(move);
    return entry >= 0 && lore_.known[static_cast<size_t>(entry)];
}

const App::Move* App::nextMove() const {
    for (const Move& m : kMoves) {
        if (lore_.find(m.id) >= 0 && !knows(m.id)) return &m;
    }
    return nullptr;
}

void App::learnMove() {
    const Move* m = nextMove();
    if (m == nullptr) return;
    if (const int left = m->quests - quests_.finished; left > 0) {
        say("J'apprends mes coups à ceux qui ont fait leurs preuves. Finissez encore " + std::to_string(left) + (left > 1 ? " quêtes" : " quête") +
                ", et je vous montrerai " + m->name + ".",
            {{"Au revoir", Answer::Bye}});
        return;
    }
    const core::Lore::Entry& e = lore_.entries[static_cast<size_t>(lore_.find(m->id))];
    hud_.showQuest("Coup appris", e.title);
    learn(lore_.find(m->id));
    audio_.play(Sfx::EquipWeapon, 0.8f);
    say(e.text, {{"Au revoir", Answer::Bye}});
}

void App::startTraining() {
    if (trainee_ >= 0) dismissSummoned();   // le corps du dernier exercice, ou celui en cours : on reprend du début
    // Une place libre à quelques pas, sans rien entre elle et le joueur :
    // d'abord dans le dos de celui qui parle à la leçon.
    const QuestGiver g = giverOf(talkMerchant_, talkVillager_);
    const float away = std::atan2(player_.x() - g.x, player_.z() - g.z);
    float x = 0.0f, z = 0.0f;
    bool found = false;
    for (int k = 0; k < 36 && !found; ++k) {
        const float r = 5.0f + 1.5f * static_cast<float>(k / 12);
        const float a = away + (k % 2 == 0 ? 1.0f : -1.0f) * 30.0f * DEG2RAD * static_cast<float>((k % 12 + 1) / 2);
        x = player_.x() + r * std::sin(a);
        z = player_.z() + r * std::cos(a);
        found = true;
        for (float t = 0.2f; t <= 1.0f; t += 0.1f) {
            found = found && world::clearSpot(*island_, grid_.get(), player_.x() + t * (x - player_.x()), player_.z() + t * (z - player_.z()), 0.6f);
        }
    }
    if (!found) {
        hud_.notify("Pas la place de s'exercer ici");
        return;
    }
    trainee_ = enemies_.summon(world::EnemyKind::Minion, x, z, player_.x(), player_.z());
    trainer_ = {talkMerchant_, talkVillager_};
    drill_ = kRiseDrill;
    TraceLog(LOG_INFO, "TRAIN: a skeleton rises at %.1f,%.1f", static_cast<double>(x), static_cast<double>(z));
}

void App::drillLesson() {
    // Le squelette se bat dès qu'on a fini de lire.
    drillCount_ = 0;
    drillPause_ = 0.0f;
    talkMerchant_ = trainer_.first;
    talkVillager_ = trainer_.second;
    std::string text = drill_ == kDrillsDone ? dialogue_.drillEnd : dialogue_.drills[static_cast<size_t>(drill_)];
    if (drill_ == kDrillsDone) {
        if (!knows(kTrained)) {   // la première fois
            text += " " + dialogue_.drillGift;
            learn(lore_.find(kTrained));
            if (const int potion = items_.find("potion"); potion >= 0) {
                if (inventory_.add(items_, potion, 1) > 0) pickups_.addLoot(player_.x(), player_.z(), 0, {{"potion", 1}}, time_);
                hud_.notify("+ " + items_[potion].name);
            }
        }
        lessons_ &= ~kFightLessons;
    }
    std::string quick;
    for (int i = 0; i < 4; ++i) quick += (i > 0 ? ", " : "") + settings_.controls.keyName(static_cast<Action>(static_cast<int>(Action::Quick1) + i));
    say(Dialogue::fill(text, {{"frapper", keysOf(Action::Attack)}, {"parer", keysOf(Action::Block)}, {"esquiver", keysOf(Action::Dodge)}, {"raccourcis", quick}}),
        {{drill_ == kDrillsDone ? "Merci" : "Compris", Answer::Bye}});
    TraceLog(LOG_INFO, "TRAIN: lesson %d of %d", drill_ + 1, kDrillsDone + 1);
}

void App::updateTraining(float dt) {
    if (trainee_ < 0) return;
    world::Enemy& e = enemies_.enemies()[static_cast<size_t>(trainee_)];
    if (drill_ == kDrillsDone) {   // le corps s'enfonce, comme les autres
        if (e.stateTime > world::EnemyCamps::kCorpseTime) dismissSummoned();
        return;
    }
    if (playerDead_ || std::hypot(e.homeX - player_.x(), e.homeZ - player_.z()) > 25.0f) {
        hud_.notify("Exercice abandonné");
        dismissSummoned();
        return;
    }
    if (drill_ == kRiseDrill) {
        if (e.mode == world::Enemy::Mode::Rise) return;
        drill_ = kStrikeDrill;
        drillLesson();
        return;
    }
    if (drill_ == kStrikeDrill || drill_ == kHealDrill) e.cooldown = std::max(e.cooldown, 1.0f);   // il attend, sans frapper
    if (e.alive() && drillCount_ < kDrillTimes[drill_]) return;
    if ((drillPause_ += dt) < 1.0f) return;   // le temps de voir ce qu'on a réussi
    drill_ = e.alive() ? drill_ + 1 : static_cast<int>(kDrillsDone);   // (couché par la cloche à main : l'exercice est fini aussi)
    if (drill_ == kBlockDrill && inventory_.slots[static_cast<size_t>(Slot::OffHand)].empty()) ++drill_;   // sans bouclier
    if (drill_ == kFinishDrill) e.health = e.healthMax;
    drillLesson();
    if (drill_ == kHealDrill && (vitals_.health >= vitals_.healthMax || healingSlot() < 0)) ++drillCount_;   // rien à soigner : la leçon suffit
}

void App::dismissSummoned() {
    if (trainee_ >= 0) TraceLog(LOG_INFO, "TRAIN: over");
    enemies_.dismiss();
    enemiesShown_.clear();   // des numéros d'ennemis
    bellHeard_.clear();
    trainee_ = -1;
}

std::vector<int> App::toForge() const {
    std::vector<int> out;
    const auto look = [&](const ItemStack& s) {
        if (!s.empty() && !items_[s.item].forged.empty() && std::find(out.begin(), out.end(), s.item) == out.end()) out.push_back(s.item);
    };
    for (const ItemStack& s : inventory_.slots) look(s);
    for (const ItemStack& s : inventory_.bag) look(s);
    return out;
}

void App::forgeTalk() {
    forgeable_ = toForge();
    std::vector<std::pair<std::string, Answer>> answers;
    for (const int item : forgeable_) {
        const core::ItemDef& next = items_[items_.find(items_[item].forged)];
        answers.emplace_back(next.name + "  ·  " + (next.attack > 0 ? "attaque " + std::to_string(next.attack) : "armure " + std::to_string(next.armor)),
                             Answer::ForgePick);
    }
    answers.emplace_back("Au revoir", Answer::Bye);
    say(forgeable_.empty() ? "Je ne ferai pas mieux que ce que vous portez là." : "Je peux rendre votre acier meilleur, si vous apportez de quoi. Quelle pièce ?",
        answers);
}

void App::forgePrice(int item) {
    const core::ItemDef& d = items_[item];
    const core::ItemDef& next = items_[items_.find(d.forged)];
    std::string price = std::to_string(d.forgeGold) + " or", missing;
    if (inventory_.gold < d.forgeGold) missing = std::to_string(d.forgeGold - inventory_.gold) + " or";
    for (const auto& [id, count] : d.forgeNeeds) {
        const int need = items_.find(id);
        if (need < 0) continue;
        const std::string name = std::string(" × ") + items_[need].name;
        price += ", " + std::to_string(count) + name;
        if (const int left = count - inventory_.countOf(need); left > 0) missing += (missing.empty() ? "" : ", ") + std::to_string(left) + name;
    }
    const bool weapon = d.category == core::ItemCategory::Weapon;
    std::string text = next.name + " : " + (weapon ? "attaque " : "armure ") + std::to_string(weapon ? next.attack : next.armor) + " au lieu de " +
                       std::to_string(weapon ? d.attack : d.armor) + ". Il me faut : " + price + ".";
    std::vector<std::pair<std::string, Answer>> answers;
    if (missing.empty()) answers.emplace_back("Forger", Answer::ForgeDo);
    else text += " Il vous manque : " + missing + ".";
    answers.emplace_back("Une autre pièce", Answer::Forge);
    answers.emplace_back("Au revoir", Answer::Bye);
    forging_ = item;
    say(text, answers);
}

void App::forge(int item) {
    // Le prix est revu ici : rien n'est pris s'il manque quelque chose.
    if (item < 0 || items_[item].forged.empty()) return;
    const core::ItemDef& d = items_[item];
    bool enough = inventory_.gold >= d.forgeGold;
    for (const auto& [id, count] : d.forgeNeeds) enough = enough && inventory_.countOf(items_.find(id)) >= count;
    ItemStack* piece = nullptr;
    for (ItemStack& s : inventory_.bag) if (!s.empty() && s.item == item) piece = &s;
    for (ItemStack& s : inventory_.slots) if (!s.empty() && s.item == item) piece = &s;   // celle qu'il porte d'abord
    if (!enough || piece == nullptr) return;
    inventory_.gold -= d.forgeGold;
    for (const auto& [id, count] : d.forgeNeeds) inventory_.take(items_.find(id), count);
    piece->item = items_.find(d.forged);
    applyEquipment();
    const core::ItemDef& next = items_[piece->item];
    hud_.notify(next.name);
    audio_.play(next.category == core::ItemCategory::Weapon ? Sfx::EquipWeapon : Sfx::EquipArmor, 0.9f);
    TraceLog(LOG_INFO, "FORGE: %s (attack %d, armor %d), %d gold left", next.id.c_str(), next.attack, next.armor, inventory_.gold);
    std::vector<std::pair<std::string, Answer>> answers;
    if (!toForge().empty()) answers.emplace_back("Une autre pièce", Answer::Forge);
    answers.emplace_back("Au revoir", Answer::Bye);
    say("Voilà, c'est fait. Prenez-en soin : le métal, lui, s'en souviendra.", answers);
}

void App::ferryTalk() {
    // Le quai le plus près de la quête suivie, si elle est outre-mer, puis les
    // trois quais les plus proches sur une autre terre (les réponses Sail
    // viennent en premier : sailTo_ suit leur numéro).
    if (talkMerchant_ < 0) return;
    const world::Merchant& here = merchants_.all()[static_cast<size_t>(talkMerchant_)];
    std::vector<std::pair<float, int>> far;
    for (size_t i = 0; i < merchants_.all().size(); ++i) {
        const world::Merchant& m = merchants_.all()[i];
        if (m.kind == "ferry" && m.land != here.land && static_cast<int>(i) != goal_.quay) far.emplace_back(std::hypot(m.x - here.x, m.z - here.z), static_cast<int>(i));
    }
    std::sort(far.begin(), far.end());
    sailTo_.clear();
    if (goal_.quay >= 0) sailTo_.push_back(goal_.quay);
    for (size_t i = 0; i < far.size() && i < 3; ++i) sailTo_.push_back(far[i].second);
    std::vector<std::pair<std::string, Answer>> answers;
    const world::BoatSettings& bo = materials_.boats;
    for (const int i : sailTo_) {
        const world::Merchant& there = merchants_.all()[static_cast<size_t>(i)];
        const float d = std::hypot(there.x - here.x, there.z - here.z);
        const int price = static_cast<int>(std::lround(bo.ferryBase + bo.ferryPerKm * d / 1000.0f));
        answers.emplace_back(there.place + "  ·  " + std::to_string(std::lround(d / 1000.0f)) + " km  ·  " + std::to_string(price) + " or" +
                                 (i == goal_.quay ? "  ·  vers votre quête" : ""),
                             Answer::Sail);
    }
    answers.emplace_back("Au revoir", Answer::Bye);
    say(sailTo_.empty() ? "D'ici, je ne passe nulle part." : "Je vous passe sur l'autre rive, cheval compris. Où allez-vous ?", answers);
    audio_.play(Sfx::UiOpen, 0.45f);
}

void App::sail(int merchant) {
    if (talkMerchant_ < 0 || merchant < 0 || static_cast<size_t>(merchant) >= merchants_.all().size()) return;
    const world::Merchant& here = merchants_.all()[static_cast<size_t>(talkMerchant_)];
    const world::Merchant& there = merchants_.all()[static_cast<size_t>(merchant)];
    const world::BoatSettings& bo = materials_.boats;
    const int price = static_cast<int>(std::lround(bo.ferryBase + bo.ferryPerKm * std::hypot(there.x - here.x, there.z - here.z) / 1000.0f));
    const world::Place* town = world::findPlace(places_, there.place);
    std::string why;
    if (town == nullptr) return;
    if (inventory_.gold < price) {
        say("Il vous manque " + std::to_string(price - inventory_.gold) + " or.", {{"Au revoir", Answer::Bye}});
        return;
    }
    if (!canTravel(why)) {
        hud_.notify(why);
        return;
    }
    inventory_.gold -= price;
    hud_.notify("- " + std::to_string(price) + " or");
    audio_.play(Sfx::Coins, 0.7f);
    world::Place dock = *town;   // on débarque à côté du passeur d'en face
    dock.x = there.x;
    dock.z = there.z;
    TraceLog(LOG_INFO, "FERRY: %s to %s, %d gold", here.place.c_str(), there.place.c_str(), price);
    travelTo(dock);
}

void App::work() {
    // Sa quête en cours : rendue si elle est remplie (ce qu'il fallait
    // rapporter quitte le sac), sinon un rappel ; sinon il propose du travail.
    const QuestGiver g = giverOf(talkMerchant_, talkVillager_);
    if (const int q = quests_.questOf(g.seed); q >= 0) {
        const Quest& quest = quests_.active[static_cast<size_t>(q)];
        if (quest.ready()) {
            if (quest.kind == Quest::Kind::Gather || quest.kind == Quest::Kind::Fetch) inventory_.take(items_.find(quest.want), quest.total);
            say(quests_.done(quest), {{"Au revoir", Answer::Bye}});
            reward(q);
        } else {
            say(quests_.remind(quest), {{"Au revoir", Answer::Bye}});
        }
        return;
    }
    std::string text;
    if (!quests_.offer(g, questWorld(), playTime_, offered_, text)) {
        say(text, {{"Au revoir", Answer::Bye}});
        return;
    }
    say(text, {{"Accepter", Answer::Accept}, {"Refuser", Answer::Bye}});
}

void App::reward(int quest) {
    const Quest q = quests_.active[static_cast<size_t>(quest)];
    quests_.active.erase(quests_.active.begin() + quest);
    ++quests_.finished;
    if (q.chapter >= 0) {   // histoire : chapitre suivant, cinématique de fin de chapitre
        const bool had = quests_.handBell(), silent = !quests_.greatBellRings();
        quests_.storyChapter = std::max(quests_.storyChapter, q.chapter + 1);
        if (silent && quests_.greatBellRings()) audio_.play(Sfx::Bell, 0.6f);   // « écoutez... » : la grande cloche, au loin
        if (!had && quests_.handBell()) {
            hud_.notify("+ Cloche à main (" + settings_.controls.keyName(Action::Bell) + ")");
            learn(lore_.find("cloche_a_main"));
        }
        sceneQueued_ = quests_.chapterScene(q.chapter, true);
    } else {
        quests_.rest(q.giver, playTime_);
    }
    inventory_.gold += q.gold;
    std::string got = q.gold > 0 ? "+ " + std::to_string(q.gold) + " or" : std::string();
    if (const int item = items_.find(q.item); !q.item.empty() && item >= 0) {
        // Sac plein : l'objet est posé à ses pieds.
        if (inventory_.add(items_, item, 1) > 0) pickups_.addLoot(player_.x(), player_.z(), 0, {{q.item, 1}}, time_);
        got += (got.empty() ? "+ " : ", ") + items_[item].name;
    }
    const bool storyEnd = q.chapter >= 0 && quests_.storyChapter >= quests_.chapterCount();
    hud_.showQuest(storyEnd ? quests_.storyEnd : quests_.noticeDone, storyEnd ? quests_.storyTitle : quests_.title(q));
    if (!got.empty()) {
        hud_.notify(got);
        audio_.play(Sfx::Coins, 0.7f);
    }
    if (std::string gain = quests_.gainText(q.chapter); !gain.empty()) {
        // Il devient plus fort : remis sur pied, et une onde dorée part de lui (celle de la cloche, sans effet).
        applyGains();
        vitals_.health = vitals_.healthMax;
        vitals_.stamina = vitals_.staminaMax;
        vitals_.mana = vitals_.manaMax;
        gain[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(gain[0])));
        hud_.notify(gain);
        audio_.play(Sfx::Bell, 0.5f, 0.0f, 3.0f);
        bellAt_ = Vector2{player_.x(), player_.z()};
        bellTime_ = 0.0f;
        bellHeard_.clear();
        TraceLog(LOG_INFO, "STORY: gain (%s)", gain.c_str());
    }
    TraceLog(LOG_INFO, "QUEST: done \"%s\" (%s), %d finished", quests_.title(q).c_str(), got.c_str(), quests_.finished);
}

void App::storyTalk() {
    // Chapitre en cours chez ce donneur : fin (ce qu'il fallait rapporter
    // quitte le sac) ou rappel ; sinon l'offre du chapitre suivant.
    const QuestGiver g = giverOf(talkMerchant_, talkVillager_);
    if (const int s = quests_.storyActive(); s >= 0) {
        const Quest q = quests_.active[static_cast<size_t>(s)];
        if (q.giver != g.seed) return;
        if (!q.ready() || quests_.chapterRings(q.chapter)) {   // un chapitre qui sonne finit sur place
            say(quests_.remind(q), {{"Au revoir", Answer::Bye}});
            return;
        }
        if (q.kind == Quest::Kind::Fetch) inventory_.take(items_.find(q.want), 1);
        reward(s);
        storyNextAfter(quests_.done(q));
        return;
    }
    std::string text;
    if (!quests_.storyQuest(quests_.storyChapter, questWorld(), offered_, text) || offered_.giver != g.seed) return;
    say(text, {{"Accepter", Answer::Accept}, {"Plus tard", Answer::Bye}});
}

void App::storyNextAfter(const std::string& text) {
    QuestGiver next;
    const QuestGiver g = giverOf(talkMerchant_, talkVillager_);
    // (une cinématique attend la fin du dialogue : elle passe d'abord, on lui reparlera après)
    const bool here = sceneQueued_.empty() && quests_.storyActive() < 0 && quests_.storyGiver(quests_.storyChapter, questWorld(), next) && next.seed == g.seed;
    if (here) say(text, {{"Suite", Answer::Story}, {"Au revoir", Answer::Bye}});
    else say(text, {{"Au revoir", Answer::Bye}});
}

void App::ringBells() {
    const render::BellStyle& b = materials_.bells;
    int bells = 0, laid = 0;
    float nearest = 1.0f;   // distance de la plus proche, en part de sa distance d'écoute
    auto ring = [&](float x, float z, float range, float hearing) {
        ++bells;
        laid += layDead(x, z, range);
        const float heard = std::hypot(x - player_.x(), z - player_.z()) / hearing;
        if (heard < nearest) {
            nearest = heard;
            tollAt_ = Vector2{x, z};
            tollHearing_ = hearing;
        }
    };
    if (grid_) {
        for (const world::Prop& w : grid_->workshops()) {
            if (w.trade == world::Trade::Chapel) ring(w.x, w.z, b.chapelRange, b.chapelHearing);
        }
    }
    if (quests_.greatBellRings()) {
        if (const world::Place* p = world::findPlace(places_, b.great)) ring(p->x, p->z, b.greatRange, b.greatHearing);
    }
    // Loin des cloches, les morts tombés se relèvent.
    int rose = 0;
    for (size_t i = 0; i < enemies_.enemies().size(); ++i) {
        if (world::isUndead(enemies_.enemies()[i].kind) && enemies_.rise(static_cast<int>(i))) ++rose;
    }
    tollsLeft_ = nearest < 1.0f ? b.tolls : 0;
    tollTimer_ = 0.0f;
    learn(lore_.find(underBell(player_.x(), player_.z()) ? "refuge" : "sans_cloche"));   // à l'abri, ou dehors
    TraceLog(LOG_INFO, "BELLS: %d ring, %d dead laid down, %d rise, heard: %s", bells, laid, rose, nearest < 1.0f ? "yes" : "no");
}

void App::ringFirstBell() {
    // Dernier chapitre (story.ini, ring) : la Voix tombée, le héros attend le
    // crépuscule dans les ruines et sonne la Première Cloche ; l'aube suit
    // (cinématique de fin de chapitre, puis [dawn]).
    const int s = quests_.storyActive();
    if (s < 0) return;
    const Quest q = quests_.active[static_cast<size_t>(s)];
    if (!q.ready() || !quests_.chapterRings(q.chapter) || std::hypot(q.targetX - player_.x(), q.targetZ - player_.z()) > kRingReach) return;
    if (duskAmount() < 0.5f) hour_ = materials_.dusk.from;
    reward(s);
    talkMerchant_ = talkVillager_ = -1;
    answers_ = {Answer::Bye};
    dialog_.open(quests_.title(q), quests_.done(q), {"Fermer"});
    TraceLog(LOG_INFO, "STORY: the First Bell rings at %.0f,%.0f, %.1f h", static_cast<double>(player_.x()), static_cast<double>(player_.z()), static_cast<double>(hour_));
}

bool App::underBell(float x, float z) const {
    const render::BellStyle& b = materials_.bells;
    if (grid_) {
        for (const world::Prop& w : grid_->workshops()) {
            if (w.trade == world::Trade::Chapel && std::hypot(w.x - x, w.z - z) < b.chapelRange) return true;
        }
    }
    if (quests_.greatBellRings()) {
        if (const world::Place* p = world::findPlace(places_, b.great)) return std::hypot(p->x - x, p->z - z) < b.greatRange;
    }
    return false;
}

int App::layDead(float x, float z, float range) {
    int fell = 0;
    std::vector<world::Enemy>& list = enemies_.enemies();
    for (size_t i = 0; i < list.size(); ++i) {
        const world::Enemy& e = list[i];
        if (!world::isUndead(e.kind) || std::hypot(e.homeX - x, e.homeZ - z) > range) continue;
        if (enemies_.layDown(static_cast<int>(i))) ++fell;
    }
    return fell;
}

void App::startScene(const std::string& id) {
    if (!cinema_.start(id)) {
        TraceLog(LOG_WARNING, "SCENE: no scene \"%s\" in scenes.ini", id.c_str());
        return;
    }
    sceneZoom_ = cameraRig_.distance();
    TraceLog(LOG_INFO, "SCENE: start %s", id.c_str());
}

void App::updateScene(float dt) {
    if (IsKeyPressed(KEY_ESCAPE)) {   // passer la scène
        endScene();
        return;
    }
    time_ += dt;
    if (cinema_.update(dt)) {
        // Nouveau plan, écran noir : caméra en place, sol chargé sans attendre.
        const Cinema::Shot& s = cinema_.shot();
        Vector2 at{player_.x(), player_.z()};
        if (s.at != "hero") {
            if (const world::Place* p = world::findPlace(places_, s.at)) at = Vector2{p->x, p->z};
            else TraceLog(LOG_WARNING, "SCENE: no place \"%s\", shot on the hero", s.at.c_str());
        }
        sceneFrom_ = Vector2{at.x + s.dx, at.y + s.dz};
        cameraRig_.follow = false;
        cameraRig_.setDistance(s.zoom);
        cameraRig_.setTarget(Vector3{sceneFrom_.x, island_->heightAt(sceneFrom_.x, sceneFrom_.y) + 0.8f, sceneFrom_.y});
        chunks_.update(detailCamera(), true);
        if (s.bell) audio_.play(Sfx::Bell, 1.0f);
        // La grande cloche réparée, ou la Première Cloche, sonne dans la scène : les morts tombent sous la caméra.
        if (s.bell && (quests_.dawnRisen() || (s.at == materials_.bells.great && quests_.greatBellRings()))) layDead(at.x, at.y, materials_.bells.greatRange);
        TraceLog(LOG_INFO, "SCENE: shot at %s (%.0f, %.0f)", s.at.c_str(), static_cast<double>(sceneFrom_.x), static_cast<double>(sceneFrom_.y));
    }
    if (!cinema_.playing()) {
        endScene();
        return;
    }
    if (!cinema_.inShot()) return;   // fondu d'entrée : le jeu s'assombrit, immobile
    const Cinema::Shot& s = cinema_.shot();
    const float x = sceneFrom_.x + s.panX * cinema_.progress(), z = sceneFrom_.y + s.panZ * cinema_.progress();
    cameraRig_.setTarget(Vector3{x, island_->heightAt(x, z) + 0.8f, z});
    // Le monde vit autour de la caméra : morts et habitants marchent, sans
    // viser personne.
    strikes_.clear();
    threats_.clear();
    guardStrikes_.clear();
    enemies_.update(dt, *island_, grid_.get(), x, z, false, 120.0f, strikes_);
    villagers_.update(dt, *island_, grid_.get(), x, z, 120.0f, threats_, guardStrikes_);
    advanceGaits(dt);
}

void App::endScene() {
    cinema_.stop();
    cameraRig_.follow = true;
    cameraRig_.setDistance(sceneZoom_);
    cameraRig_.setTarget(Vector3{player_.x(), island_->heightAt(player_.x(), player_.z()) + 0.8f, player_.z()});
    chunks_.update(detailCamera(), true);
    travelFade_ = 1.0f;   // retour au jeu par un fondu
    TraceLog(LOG_INFO, "SCENE: end");
    if (quests_.dawnRisen()) returnToTitle();   // la cinématique de l'aube finit le jeu
}

void App::returnToTitle() {
    // Fin du jeu : écran titre, sur une partie neuve (celle écrite au lancement) ;
    // Continuer reprend la dernière sauvegarde, d'avant la fin.
    gameStarted_ = false;
    travelFade_ = 0.0f;   // le dernier plan finit au noir ; le titre s'ouvre sur le monde
    exploration_.init(island_->bounds());   // si son fichier manque : la partie neuve n'a rien exploré
    if (!loadGame(-1)) TraceLog(LOG_WARNING, "SAVE: new game state missing, the world stays as it is");
    menu_.openTitle();
    menu_.notice(quests_.storyFinale);
    TraceLog(LOG_INFO, "STORY: the end, back to the title");
}

void App::announceReady(const std::vector<int>& filled) {
    for (const int i : filled) {
        const Quest& q = quests_.active[static_cast<size_t>(i)];
        hud_.showQuest(quests_.noticeReady, quests_.title(q));
        audio_.play(Sfx::UiSelect, 0.6f);
        TraceLog(LOG_INFO, "QUEST: objective done for \"%s\"", quests_.title(q).c_str());
        if (quests_.trial(q) == Trial::Waking) startTrial(quests_.active[static_cast<size_t>(i)]);
    }
}

void App::questKill(int enemy) {
    world::Enemy& e = enemies_.enemies()[static_cast<size_t>(enemy)];
    if (e.raised) return;   // relevé par le Sonneur : déjà compté
    announceReady(quests_.onKill(e.camp, e.chief));
    if (e.chief) {   // il reviendra comme les autres, sans prime
        e.chief = false;
        e.move = world::Enemy::Move::None;
        e.healthMax = world::EnemyCamps::info(e.kind).health;
    }
}

int App::chiefOf(int camp) const {
    const auto& all = enemies_.enemies();
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].camp == camp) return static_cast<int>(i);
    }
    return -1;
}

void App::markChief(const Quest& q, bool on) {
    // Le chef : le premier ennemi du camp ; plus de vie, coups une fois et
    // demie plus forts (EnemyCamps::update) et, dans l'histoire, le sien.
    const int i = chiefOf(q.camp);
    if (i < 0) return;
    world::Enemy& e = enemies_.enemies()[static_cast<size_t>(i)];
    const int base = world::EnemyCamps::info(e.kind).health;
    e.chief = on;
    const std::string move = on ? quests_.chiefMove(q) : std::string();
    e.move = move == "glas" ? world::Enemy::Move::Knell : move == "sermon" ? world::Enemy::Move::Sermon : move == "voix" ? world::Enemy::Move::Voice : world::Enemy::Move::None;
    e.healthMax = on ? quests_.chiefHealth(q, base) : base;
    e.health = on && e.alive() ? e.healthMax : std::min(e.health, e.healthMax);
}

std::uint32_t App::questChestId(const Quest& q) {
    return world::hash32(q.target ^ (q.giver * 0x9e3779b9U) ^ 0x9e57U);
}

void App::placeQuestChest(const Quest& q, Vector2 near) {
    // Coffre de l'objet à rapporter : sur une place libre près du centre du
    // lieu (le décor du lieu y est), la même à chaque chargement. Celui de la
    // même quête déjà faite n'a pas bougé : il laisse sa place.
    pickups_.removeChest(questChestId(q));
    float x = near.x + 3.0f, z = near.y;
    bool found = false;
    for (int ring = 0; ring < 4 && !found; ++ring) {
        const float r = 4.0f + 3.0f * static_cast<float>(ring);
        for (int k = 0; k < 8 && !found; ++k) {
            const float a = 0.785398f * static_cast<float>(k) + 0.4f * static_cast<float>(ring);
            const float cx = near.x + r * std::cos(a), cz = near.y + r * std::sin(a);
            if (!world::clearSpot(*island_, grid_.get(), cx, cz, 0.8f)) continue;
            x = cx;
            z = cz;
            found = true;
        }
    }
    pickups_.addChest(x, z, 0, {{q.want, 1}}, questChestId(q));
    TraceLog(LOG_INFO, "QUEST: chest with %s at %.1f,%.1f (%s)", q.want.c_str(), static_cast<double>(x), static_cast<double>(z), q.targetTown.c_str());
}

void App::beginFetch(Quest& q) {
    const Trial trial = quests_.trial(q);
    q.stage = q.count = 0;
    if (trial != Trial::None) {
        trialAt_ = Vector2{q.targetX, q.targetZ};
        trialTime_ = trialRing_ = 0.0f;
    }
    if (trial == Trial::Riddle) return;   // caché : la pierre dira où
    if (trial != Trial::Runner && trial != Trial::Keeper) {
        placeQuestChest(q, Vector2{q.targetX, q.targetZ});
        return;
    }
    const auto& bags = pickups_.all();   // le porteur est déjà tombé
    if (std::any_of(bags.begin(), bags.end(), [&](const world::Pickup& p) { return p.kind == world::Pickup::Kind::Loot && p.holds(q.want); })) return;
    const int i = chiefOf(q.camp);
    if (i < 0) return;
    enemies_.rise(i);   // tombé avant l'heure
    if (trial == Trial::Keeper) markChief(q, true);
    world::Enemy& e = enemies_.enemies()[static_cast<size_t>(i)];
    e.carrier = true;
    if (e.mode == world::Enemy::Mode::Flee) e.mode = world::Enemy::Mode::Return;   // chapitre abandonné en pleine poursuite, puis repris
}

void App::endFetch(const Quest& q) {
    pickups_.removeChest(questChestId(q));
    if (quests_.trial(q) != Trial::None) {
        pickups_.removeLoot(q.want);
        if (!enemies_.enemies().empty() && enemies_.enemies().back().camp < 0) dismissSummoned();
        if (const int i = chiefOf(q.camp); i >= 0) {
            enemies_.enemies()[static_cast<size_t>(i)].carrier = false;
            if (!q.ready()) markChief(q, false);
        }
    }
    pickupHere_ = -1;   // les numéros ont changé
}

Quest* App::trialQuest() {
    const int i = quests_.storyActive();
    if (i < 0) return nullptr;
    Quest& q = quests_.active[static_cast<size_t>(i)];
    return quests_.trial(q) == Trial::None || q.ready() ? nullptr : &q;
}

void App::ringShard(float x, float z) {
    // La même onde dorée que la cloche à main, sans effet sur les morts.
    audio_.playAt(Sfx::Bell, x, z, 0.9f, 60.0f, 3.0f);
    if (bellTime_ * kBellSpeed < bellRange()) return;   // celle du joueur n'est pas finie
    bellAt_ = Vector2{x, z};
    bellTime_ = 0.0f;
    bellHeard_.clear();
}

void App::startTrial(Quest& q) {
    const std::vector<int> waves = quests_.trialWaves(q);
    const int count = waves.empty() ? 0 : waves[0];
    const Vector2 me{player_.x(), player_.z()};
    q.stage = 1;
    trialTime_ = 0.0f;
    switch (quests_.trial(q)) {
        case Trial::Riddle:   // cent pas au sud de la pierre
            placeQuestChest(q, Vector2{trialAt_.x, trialAt_.y + 72.0f});
            trialRing_ = 3.0f;
            break;
        case Trial::Waking:
            ringShard(me.x, me.y);
            summonAround(world::EnemyKind::Minion, count, me, 4.5f);
            break;
        case Trial::Siege: ringShard(me.x, me.y); break;
        case Trial::Unquiet: {
            auto& all = enemies_.enemies();
            for (size_t i = 0; i < all.size(); ++i) {   // ceux du lieu, s'ils sont déjà tombés
                if (world::isUndead(all[i].kind) && !all[i].alive() && std::hypot(all[i].homeX - trialAt_.x, all[i].homeZ - trialAt_.y) < kTrialGround) {
                    all[i].laid = false;
                    enemies_.raise(static_cast<int>(i));
                }
            }
            summonAround(world::EnemyKind::Warrior, count, trialAt_, 6.0f);   // debout, ils résistent à la cloche : l'épée d'abord
            lessons_ |= kBell;   // la touche de la cloche, rappelée au combat
            break;
        }
        case Trial::Keeper: {
            const world::Enemy& chief = enemies_.enemies()[static_cast<size_t>(chiefOf(q.camp))];
            summonAround(world::EnemyKind::Minion, count, Vector2{chief.x, chief.z}, 3.5f);
            break;
        }
        case Trial::Runner:
        case Trial::None: break;
    }
    hud_.showQuest(quests_.title(q), quests_.trialStart(q));
    TraceLog(LOG_INFO, "TRIAL: \"%s\" starts", quests_.title(q).c_str());
}

bool App::sealed(const world::Pickup& p) {
    if (p.kind != world::Pickup::Kind::Chest || p.opened) return false;
    const Quest* q = trialQuest();
    if (q == nullptr || q->stage == 2 || p.id != questChestId(*q)) return false;
    return quests_.trial(*q) == Trial::Siege || quests_.trial(*q) == Trial::Unquiet;
}

void App::summonAround(world::EnemyKind kind, int count, Vector2 at, float radius) {
    // Tout autour, sur des places libres d'où l'on vient à pied sec.
    if (trainee_ >= 0) dismissSummoned();   // l'exercice s'arrête là
    const float turn = 2.0f * PI * world::unitFloat(world::hash32(static_cast<std::uint32_t>(time_ * 1000.0f)));
    int risen = 0;
    for (int k = 0; k < 6 * count && risen < count; ++k) {
        const float a = turn + 2.0f * PI * (static_cast<float>(k) + 0.3f * static_cast<float>(k / count)) / static_cast<float>(count);
        const float r = radius * (1.0f - 0.08f * static_cast<float>(k / count));
        const float x = at.x + r * std::sin(a), z = at.y + r * std::cos(a);
        bool way = world::clearSpot(*island_, grid_.get(), x, z, 0.5f);
        for (float t = 0.1f; t < 1.0f && way; t += 0.1f) way = world::clearSpot(*island_, nullptr, at.x + t * (x - at.x), at.y + t * (z - at.y), 0.0f);
        if (!way) continue;
        enemies_.summon(kind, x, z, player_.x(), player_.z());
        ++risen;
    }
    TraceLog(LOG_INFO, "TRIAL: %d of %d come", risen, count);
}

void App::updateTrial(float dt) {
    auto& all = enemies_.enemies();
    // Ceux qui se sont relevés : enlevés une fois tous disparus, ou loin derrière le joueur.
    int standing = 0;
    bool near = false;
    for (size_t i = all.size(); i > 0 && all[i - 1].camp < 0; --i) {
        const world::Enemy& e = all[i - 1];
        if (e.alive()) ++standing;
        near = near || ((e.alive() || e.stateTime < world::EnemyCamps::kCorpseTime) && std::hypot(e.x - player_.x(), e.z - player_.z()) < 80.0f);
    }
    if (!near && trainee_ < 0 && bellHeard_.empty() && !all.empty() && all.back().camp < 0) dismissSummoned();
    Quest* q = trialQuest();
    if (q == nullptr || playerDead_) return;
    trialTime_ += dt;
    const float away = std::hypot(player_.x() - trialAt_.x, player_.z() - trialAt_.y);
    const auto won = [&](float x, float z) {
        q->stage = 2;
        ringShard(x, z);
        hud_.showQuest(quests_.title(*q), quests_.objective(*q));
        TraceLog(LOG_INFO, "TRIAL: \"%s\" won", quests_.title(*q).c_str());
    };
    const auto giveUp = [&] {
        dismissSummoned();
        q->stage = q->count = 0;
        hud_.notify("Vous vous êtes éloigné : tout est à refaire");
        TraceLog(LOG_INFO, "TRIAL: \"%s\" left", quests_.title(*q).c_str());
    };
    const auto chest = [&]() -> const world::Pickup* {
        for (const world::Pickup& p : pickups_.all()) {
            if (p.kind == world::Pickup::Kind::Chest && p.id == questChestId(*q)) return &p;
        }
        return nullptr;
    };
    switch (quests_.trial(*q)) {
        case Trial::Riddle: {
            const world::Pickup* c = q->stage > 0 ? chest() : nullptr;
            if (c == nullptr) break;
            if ((trialRing_ -= dt) <= 0.0f && std::hypot(player_.x() - c->x, player_.z() - c->z) < 45.0f) {
                ringShard(c->x, c->z);
                trialRing_ = 3.5f;
            }
            if (q->stage == 1 && trialTime_ > kRiddleTime) {   // il tourne en rond : l'indice, et la marque sur le coffre
                q->stage = 2;
                q->targetX = c->x;
                q->targetZ = c->z;
                hud_.notify(quests_.objective(*q));
            }
            break;
        }
        case Trial::Runner:
        case Trial::Keeper: {
            // La marque suit le porteur, puis l'éclat tombé.
            Vector2 at{q->targetX, q->targetZ};
            const auto bag = std::find_if(pickups_.all().begin(), pickups_.all().end(),
                                          [&](const world::Pickup& p) { return p.kind == world::Pickup::Kind::Loot && p.holds(q->want); });
            if (bag != pickups_.all().end()) {
                at = Vector2{bag->x, bag->z};
                if (q->stage != 2) won(at.x, at.y);
            } else if (const int i = chiefOf(q->camp); i >= 0) {
                const world::Enemy& e = all[static_cast<size_t>(i)];
                at = Vector2{e.x, e.z};
                const bool keeper = e.chief;
                if (q->stage == 0 && (keeper ? 2 * e.health < e.healthMax : e.mode == world::Enemy::Mode::Flee)) startTrial(*q);
                else if (q->stage == 1 && (!keeper || standing == 0) && (e.mode == world::Enemy::Mode::Idle || e.mode == world::Enemy::Mode::Wander)) q->stage = 0;   // rentré au camp
            }
            if (std::hypot(at.x - q->targetX, at.y - q->targetZ) > (q->stage == 2 ? 0.5f : 8.0f)) {   // pas à chaque pas : l'itinéraire est recalculé
                q->targetX = at.x;
                q->targetZ = at.y;
            }
            break;
        }
        case Trial::Siege: {
            if (q->stage != 1) break;
            if (away > kTrialLeave) {
                giveUp();
                break;
            }
            if (standing > 0) trialTime_ = 0.0f;
            if (trialTime_ < 2.5f) break;   // un souffle entre deux vagues
            const std::vector<int> waves = quests_.trialWaves(*q);
            if (q->count >= static_cast<int>(waves.size())) {
                const world::Pickup* c = chest();
                won(c != nullptr ? c->x : trialAt_.x, c != nullptr ? c->z : trialAt_.y);
                break;
            }
            const size_t before = all.size();
            summonAround(world::EnemyKind::Cultist, waves[static_cast<size_t>(q->count)], trialAt_, 24.0f);
            for (size_t i = before; i < all.size(); ++i) {   // des vivants : ils accourent, sans se relever
                all[i].mode = world::Enemy::Mode::Chase;
                all[i].homeX = trialAt_.x;
                all[i].homeZ = trialAt_.y;
            }
            trialTime_ = 0.0f;
            if (++q->count > 1) hud_.showQuest(quests_.title(*q), quests_.objective(*q));
            break;
        }
        case Trial::Unquiet: {
            if (q->stage == 0 && away < 14.0f) startTrial(*q);
            if (q->stage != 1) break;
            if (away > kTrialLeave) {
                giveUp();
                break;
            }
            q->count = 0;
            for (size_t i = 0; i < all.size(); ++i) {
                const world::Enemy& e = all[i];
                if (!world::isUndead(e.kind) || std::hypot(e.homeX - trialAt_.x, e.homeZ - trialAt_.y) > kTrialGround) continue;
                // Abattu, il se relève avant que son corps ne s'enfonce, sauf si la cloche l'a couché.
                constexpr float kLies = world::EnemyCamps::kCorpseTime - world::EnemyCamps::kSinkTime;
                if (!e.alive() && (e.laid || e.stateTime > kLies + 1.0f)) continue;
                ++q->count;
                if (!e.alive() && e.stateTime >= kLies) enemies_.raise(static_cast<int>(i));
            }
            if (q->count == 0) {
                const world::Pickup* c = chest();
                won(c != nullptr ? c->x : trialAt_.x, c != nullptr ? c->z : trialAt_.y);
            }
            break;
        }
        case Trial::Waking:
        case Trial::None: break;
    }
}

void App::takeQuestItem(const Quest& q) {
    if (q.kind == Quest::Kind::Courier || q.kind == Quest::Kind::Fetch) inventory_.take(items_.find(q.want.empty() ? quests_.courierItem : q.want), 1);
}

void App::abandonQuest(int index) {
    if (index < 0 || static_cast<size_t>(index) >= quests_.active.size()) return;
    const Quest q = quests_.active[static_cast<size_t>(index)];
    quests_.active.erase(quests_.active.begin() + index);
    // La lettre ou l'objet trouvé est rendu, son coffre s'en va ; le chef
    // redevient ordinaire (sauf pour une autre prime sur sa tête).
    takeQuestItem(q);
    if (q.kind == Quest::Kind::Fetch) endFetch(q);
    if (q.kind == Quest::Kind::Bounty && !q.ready()) {
        markChief(q, false);
        for (const Quest& o : quests_.active) {
            if (o.kind == Quest::Kind::Bounty && o.camp == q.camp && !o.ready()) markChief(o, true);
        }
    }
    TraceLog(LOG_INFO, "QUEST: abandoned \"%s\"", quests_.title(q).c_str());
}

void App::openJournal() {
    lessons_ &= ~kJournal;
    journal_.open();
    audio_.play(Sfx::UiOpen, 0.55f);
}

std::vector<Vector2> App::questMarks() const {
    // Camp, destinataire, lieu de l'objet ; quête remplie : le donneur. Une
    // récolte pas finie n'a pas de lieu.
    std::vector<Vector2> marks;
    for (const Quest& q : quests_.active) {
        if (q.marked()) marks.push_back(q.ready() ? Vector2{q.giverX, q.giverZ} : Vector2{q.targetX, q.targetZ});
    }
    QuestGiver next;   // histoire : le donneur du chapitre suivant
    if (quests_.storyActive() < 0 && quests_.storyGiver(quests_.storyChapter, questWorld(), next)) marks.push_back(Vector2{next.x, next.z});
    return marks;
}

namespace {

std::string lengthText(float meters) {   // « 25 m », « 3,5 km »
    std::string text = meters < 1000.0f ? TextFormat("%d m", static_cast<int>(std::lround(meters / 5.0f)) * 5)
                                        : TextFormat("%.1f km", static_cast<double>(meters / 1000.0f));
    std::replace(text.begin(), text.end(), '.', ',');
    return text;
}

}  // namespace

std::string App::whereFrom(Vector2 goal) const {
    const float dx = goal.x - player_.x(), dz = goal.y - player_.z(), d = std::hypot(dx, dz);
    return d < 8.0f ? "Tout près" : "À " + lengthText(d) + " " + Dialogue::direction(dx, dz);
}

int App::followed() const {
    for (size_t i = 0; i < quests_.active.size(); ++i) {
        if (quests_.active[i].tracked) return static_cast<int>(i);
    }
    QuestGiver next;
    if (const int story = quests_.storyActive(); story >= 0) return story;
    return quests_.active.empty() || quests_.storyGiver(quests_.storyChapter, questWorld(), next) ? -1 : 0;
}

void App::followQuest(int index) {
    // L'histoire (chapitre en cours ou à venir) est suivie quand rien d'autre ne l'est.
    for (size_t i = 0; i < quests_.active.size(); ++i) {
        Quest& q = quests_.active[i];
        q.tracked = static_cast<int>(i) == index && q.chapter < 0;
    }
    routeOn_ = false;   // son chemin remplace l'itinéraire choisi sur la carte
    audio_.play(Sfx::UiSelect, 0.5f);
}

App::Goal App::currentGoal() const {
    Goal g;
    QuestGiver next;
    if (const int i = followed(); i >= 0) {
        const Quest& q = quests_.active[static_cast<size_t>(i)];
        g.objective = quests_.objective(q);
        g.where = quests_.where(q);
        g.marked = q.marked();
        g.at = q.ready() ? Vector2{q.giverX, q.giverZ} : Vector2{q.targetX, q.targetZ};
    } else if (quests_.storyGiver(quests_.storyChapter, questWorld(), next)) {
        g.objective = quests_.storyNext(next);
        g.marked = true;
        g.at = Vector2{next.x, next.z};
    }
    if (g.marked) g.ferry = merchants_.ferryToward(player_.x(), player_.z(), g.at.x, g.at.y, g.quay);
    return g;
}

std::string App::goalWhere() const {
    if (!goal_.marked) return goal_.where;
    const std::vector<world::Merchant>& m = merchants_.all();
    const Vector2 to = goal_.ferry >= 0 ? Vector2{m[static_cast<size_t>(goal_.ferry)].x, m[static_cast<size_t>(goal_.ferry)].z} : goal_.at;
    std::string where = whereFrom(to);
    if (routeOn_ && routeQuest_ && route_.size() > 1) where = "À " + lengthText(routeLeft()) + " de route, " + Dialogue::direction(to.x - player_.x(), to.y - player_.z());
    if (goal_.ferry >= 0) where += " : passeur de " + m[static_cast<size_t>(goal_.ferry)].place + ", pour " + m[static_cast<size_t>(goal_.quay)].place;
    return where;
}

bool App::toSee(std::uint32_t seed) const {
    if (goal_.ferry >= 0 && merchants_.all()[static_cast<size_t>(goal_.ferry)].seed == seed) return true;
    for (const Quest& q : quests_.active) {
        if ((q.ready() && q.giver == seed) || (q.kind == Quest::Kind::Courier && q.target == seed)) return true;
    }
    QuestGiver next;
    return quests_.storyActive() < 0 && quests_.storyGiver(quests_.storyChapter, questWorld(), next) && next.seed == seed;
}

void App::drawQuestMarks() const {
    const float sx = static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(GetRenderWidth(), 1));
    const float sy = static_cast<float>(GetScreenHeight()) / static_cast<float>(std::max(GetRenderHeight(), 1));
    const auto mark = [&](float x, float z) {
        const Vector2 head = view2d_.toScreen(Vector3{x, island_->heightAt(x, z) + 2.0f, z});
        hud_.drawMark(Vector2{head.x * sx, head.y * sy});
    };
    for (const int i : merchantsShown_) {
        const world::Merchant& m = merchants_.all()[static_cast<size_t>(i)];
        if (toSee(m.seed)) mark(m.x, m.z);
    }
    for (const int i : villagersShown_) {
        const world::Villager& v = villagers_.all()[static_cast<size_t>(i)];
        if (v.role == world::VillagerRole::Guard && toSee(v.seed)) mark(v.x, v.z);
    }
    for (const int i : enemiesShown_) {   // celui qui s'enfuit avec l'éclat
        const world::Enemy& e = enemies_.enemies()[static_cast<size_t>(i)];
        if (e.carrier && !e.chief && e.alive()) mark(e.x, e.z);
    }
}

void App::playStep(float volume) {
    float pitch = 1.0f;
    const Sfx sfx = stepSound(player_.x(), player_.z(), player_.y(), volume, pitch);
    audio_.play(sfx, volume, 0.0f, pitch);
}

Sfx App::stepSound(float x, float z, float y, float& volume, float& pitch) const {
    // Sol sous les pieds : pont (bois), eau (on y marche), chemin (terre
    // battue), neige, sable (terre battue plus sourde et plus grave), herbe.
    Sfx sfx = Sfx::StepGrass;
    float deck = 0.0f;
    if (island_->bridgeAt(x, z, &deck) && y > deck - 0.3f) {
        sfx = Sfx::StepWood;
    } else if (y < island_->waterLevelAt(x, z) - 0.05f) {
        sfx = Sfx::StepWater;
        volume *= 0.8f;
    } else if (island_->pathAt(x, z) > 0.4f) {
        sfx = island_->pavedAt(x, z) ? Sfx::StepStone : Sfx::StepDirt;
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
    enemyModes_.resize(list.size(), Mode::Idle);   // un nouveau venu part du repos : on l'entend se lever
    enemyStrides_.resize(list.size(), 0.0f);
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
        const bool undead = world::isUndead(e.kind);
        if (undead && strode >= 1.2f) {   // squelette qui marche
            audio_.playAt(Sfx::SkeletonRattle, e.x, e.z, 0.35f, 20.0f);
            enemyStrides_[i] = e.stride;
        } else if (strode < 0.0f || !undead) {
            enemyStrides_[i] = e.stride;
        }
        // La lame part juste avant de porter (l'élan, lui, ne fait que cliqueter).
        const float strike = world::EnemyCamps::strikeIn(e);
        if (e.mode == Mode::Attack && !world::isBeast(e.kind) && strike >= 0.0f && strike < 0.12f && strike + dt >= 0.12f) {
            audio_.playAt(Sfx::Swing, e.x, e.z, 0.25f, 30.0f, 0.85f);
        }
        // Le corps touche le sol (les os et l'araignée ont leur propre bruit de fin).
        const float lands = e.kind == Kind::Cultist || e.kind == Kind::Boar ? 0.7f : 0.55f;   // s après la mort, selon l'animation
        if (e.mode == Mode::Dead && !undead && e.kind != Kind::Spider && e.stateTime >= lands && e.stateTime - dt < lands) {
            audio_.playAt(Sfx::Punch, e.x, e.z, 1.0f, 30.0f, 0.5f);
        }
        if (e.mode == before) continue;
        const EnemyVoice& v = voiceOf(e.kind);
        const float deep = e.chief ? 0.86f : 1.0f;   // un chef a la voix plus grave
        switch (e.mode) {
            case Mode::Chase:
                if (before == Mode::Idle || before == Mode::Wander || before == Mode::Return) {   // il a vu le joueur
                    audio_.playAt(v.shout, e.x, e.z, v.seen, 30.0f, deep);
                }
                break;
            case Mode::Attack:
            case Mode::Charge: audio_.playAt(v.shout, e.x, e.z, v.strike, 30.0f, deep); break;
            case Mode::Hurt: audio_.playAt(v.cry, e.x, e.z, v.hurt, 30.0f, deep); break;
            case Mode::Leap: audio_.playAt(e.kind == Kind::Spider ? Sfx::SpiderLeap : v.shout, e.x, e.z, 0.8f, 30.0f, deep); break;
            case Mode::Flee: audio_.playAt(e.kind == Kind::Wolf ? Sfx::WolfHurt : v.cry, e.x, e.z, 0.6f, 30.0f, 1.15f); break;   // jappement, cri en fuyant
            case Mode::Evade: audio_.playAt(Sfx::Swing, e.x, e.z, 0.18f, 30.0f, 1.2f); break;
            case Mode::Rise: audio_.playAt(Sfx::SkeletonRattle, e.x, e.z, 0.9f, 30.0f, 0.8f); break;
            case Mode::Dead:
                if (e.stateTime > 1.0f) break;   // patrouille absente hors du crépuscule : personne ne vient de mourir
                audio_.playAt(v.last, e.x, e.z, v.dying, 30.0f, v.fall * deep);
                if (undead) audio_.playAt(Sfx::SkeletonRattle, e.x, e.z, 0.7f);
                break;
            default: break;
        }
    }
    // Coups des chefs : le glas (la grande cloche, un peu plus aiguë), le cri de
    // la Voix (celui d'un homme, deux fois plus grave), un seul pour ses deux ou trois
    // ondes ; un cercle qui s'allume, puis qui éclate.
    for (const world::Shock& w : enemies_.shocks()) {
        if (w.radius > 1.01f * world::EnemyCamps::kShockSpeed * dt) continue;
        const world::Enemy& from = list[static_cast<size_t>(w.from)];
        const bool knell = from.move == world::Enemy::Move::Knell;
        if (!knell && from.stateTime > world::EnemyCamps::kCastTime + 0.4f) continue;
        audio_.playAt(knell ? Sfx::Bell : Sfx::CultistDeath, w.x, w.z, 1.0f, 60.0f, knell ? 1.5f : 0.55f);
    }
    for (const world::Omen& o : enemies_.omens()) {
        if (o.left > world::EnemyCamps::kOmenTime - 1.01f * dt) audio_.playAt(Sfx::SpiderHiss, o.x, o.z, 0.6f, 40.0f, 0.6f);
        else if (o.left <= 0.0f && o.left > -dt) audio_.playAt(Sfx::Burst, o.x, o.z, 0.9f, 40.0f);
    }
    // Hurlement : toutes les 25 à 60 s, si une meute est là (entendu jusqu'à 120 m).
    howlTimer_ -= dt;
    if (howlTimer_ <= 0.0f) {
        howlTimer_ = 25.0f + 35.0f * world::unitFloat(world::hash32(static_cast<std::uint32_t>(time_ * 1000.0f)));
        if (packWolf != nullptr) audio_.playAt(Sfx::WolfHowl, packWolf->x, packWolf->z, 1.0f, 120.0f);
    }
    // Vaches et moutons : une bête du troupeau proche appelle toutes les 6 à 18 s.
    farmTimer_ -= dt;
    if (farmTimer_ <= 0.0f) {
        const std::uint32_t h = world::hash32(static_cast<std::uint32_t>(time_ * 1000.0f) + 7U);
        farmTimer_ = 6.0f + 12.0f * world::unitFloat(h);
        std::vector<ShownAnimal> callers;
        for (size_t k = 0; k < wildlife_.size(); ++k) {
            if (materials_.animals[k].name != "cow" && materials_.animals[k].name != "sheep") continue;
            const auto& herd = wildlife_[k]->herds.horses();
            for (size_t i = 0; i < herd.size(); ++i) {
                if (std::hypot(herd[i].x - px, herd[i].z - pz) < 40.0f) callers.push_back(ShownAnimal{static_cast<int>(k), static_cast<int>(i)});
            }
        }
        if (!callers.empty()) {
            const ShownAnimal a = callers[h % callers.size()];
            const world::Horse& caller = animalAt(a);
            const render::Coat* coat = coatOf(a);
            const float young = coat != nullptr && coat->size < 0.8f ? 1.35f : 1.0f;   // un petit a la voix plus haute
            audio_.playAt(materials_.animals[static_cast<size_t>(a.kind)].name == "cow" ? Sfx::CowMoo : Sfx::SheepBleat, caller.x, caller.z, 0.5f, 45.0f, young);
        }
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
                const Sfx sfx = stepSound(v.x, v.z, footing(v.x, v.z).y, volume, pitch);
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
    audio_.setAmbience(Ambience::Wind, 0.12f + 0.88f * std::max(wind, gust_));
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

void App::dropItem(const core::ItemStack& stack) {
    // Jeté depuis l'inventaire : dans le sac à ses pieds, ou dans un nouveau.
    std::pair<std::string, int> what{items_[stack.item].id, stack.count};
    const int near = pickups_.nearest(player_.x(), player_.z(), 1.0f);
    if (near >= 0 && pickups_.at(near).kind == world::Pickup::Kind::Loot) {
        world::Pickup& bag = pickups_.at(near);
        bag.items.push_back(std::move(what));
        bag.until = std::max(bag.until, time_ + kDropTime);
    } else {
        pickups_.addLoot(player_.x(), player_.z(), 0, {std::move(what)}, time_, kDropTime);
    }
    audio_.play(Sfx::Pickup, 0.6f, 0.0f, 0.8f);
}

void App::dropLoot(world::Enemy& e) {
    if (e.raised) return;   // relevé par le Sonneur, venu pour une épreuve : rien de plus
    // Posé à côté du corps, du côté du joueur : pas caché sous lui, et à portée.
    float x = e.x, z = e.z;
    const float dx = player_.x() - e.x, dz = player_.z() - e.z, gap = std::hypot(dx, dz);
    if (gap > 0.9f) {
        x += dx / gap * 0.7f;
        z += dz / gap * 0.7f;
    }
    if (const Quest* q = e.carrier ? trialQuest() : nullptr; q != nullptr) {
        // L'éclat attend, à part et devant : un sac trop lourd pour le reste ne le cache pas.
        pickups_.addLoot(x, z, 0, {{q->want, 1}}, time_, 1.0e9f);
        x = e.x;
        z = e.z;
    }
    e.carrier = false;
    // Table de butin de sa sorte ([loot] d'items.ini).
    const ItemCatalog::LootTable* t = items_.loot(world::EnemyCamps::info(e.kind).key);
    if (t == nullptr) return;
    int gold = 0;
    std::vector<std::pair<std::string, int>> found;
    rollLoot(*t, world::hash32(e.seed ^ static_cast<std::uint32_t>(time_ * 1000.0f)), gold, found);
    if (const ItemCatalog::LootTable* chief = e.chief ? items_.loot("chief") : nullptr) {
        for (const ItemCatalog::Drop& d : chief->drops) found.emplace_back(d.item, d.count);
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
    if (sealed(p)) {
        Quest& q = *trialQuest();
        if (quests_.trial(q) == Trial::Siege && q.stage == 0) startTrial(q);
        else hud_.notify("Le coffre est scellé");
        audio_.play(Sfx::ChestLock, 0.7f);
        return;
    }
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
    vitals_.health = std::max(vitals_.health - damage, trainee_ >= 0 && s.enemy == trainee_ ? 1.0f : 0.0f);   // l'exercice ne tue pas
    hud_.flashHurt(damage / 8.0f);
    // Cri selon la gravité du coup (mortel : celui de killPlayer), au plus un
    // toutes les 0,4 s, et l'armure qui encaisse (plus fort avec plus d'armure).
    if (vitals_.health > 0.0f && time_ - lastCry_ > 0.4f) {
        const bool heavy = damage >= 0.14f * vitals_.healthMax || vitals_.health < 0.2f * vitals_.healthMax;
        audio_.play(heavy ? Sfx::HeroPain : Sfx::HeroHurt, heavy ? 0.6f : 0.65f);
        lastCry_ = time_;
    }
    if (armor > 0.0f) audio_.play(Sfx::Armor, std::clamp(armor / 35.0f, 0.15f, 0.5f));
    if (riddenHorse_ < 0) {
        // Sursaut : pas pendant un coup (on finit son geste) ni bouclier levé, et au plus une
        // fois par seconde (une meute ne cloue pas le joueur sur place).
        // Un coup qui se charge est perdu.
        if ((!hero_.attacking() || hero_.charging()) && !guarding_ && time_ - lastFlinch_ > 1.0f) {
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
    if (std::floor(before) != std::floor(poison_)) {
        vitals_.health = std::max(vitals_.health - kPoisonDamage, 0.0f);
        hud_.flashHurt(0.3f);
        if (vitals_.health <= 0.0f) killPlayer();
    }
}

void App::killPlayer() {
    if (riddenHorse_ >= 0 || boardedBoat_ >= 0) interact();   // tombe de cheval ou de la barque : à côté
    playerDead_ = true;
    deathTime_ = 0.0f;
    tamingHorse_ = -1;
    tameProgress_ = 0.0f;
    hero_.die();
    audio_.play(Sfx::HeroDeath, 0.7f);
    poison_ = 0.0f;
    const int slot = savesEnabled_ ? lastSave_ : -1;
    deathNote_ = slot >= 0 ? "Retour à la dernière sauvegarde (" + saveSlotName(slot) + ")" : "Retour au point de départ";
    TraceLog(LOG_INFO, "COMBAT: player killed");
}

void App::respawnPlayer() {
    playerDead_ = false;
    deathTime_ = 0.0f;
    hero_.revive();
    // La dernière sauvegarde de cette partie (jamais à moins de la moitié de la vie).
    const int slot = savesEnabled_ ? lastSave_ : -1;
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

bool App::enemyFighting(float within, bool undead) const {
    for (const world::Enemy& e : enemies_.enemies()) {
        if (undead && !world::isUndead(e.kind)) continue;
        if (e.fighting() && std::hypot(e.x - player_.x(), e.z - player_.z()) < within) return true;
    }
    return false;
}

void App::poseEnemy(const world::Enemy& e) {
    using Act = render::CharacterModel::Act;
    Act act = Act::None;
    float progress = 0.0f;
    if (e.mode == world::Enemy::Mode::Attack) {
        act = Act::Attack;
        progress = world::EnemyCamps::attackProgress(e);
    } else if (e.mode == world::Enemy::Mode::Hurt) {
        act = Act::Hurt;
        progress = e.stateTime / world::EnemyCamps::kHurtTime;
        if (e.stun > 0.0f) progress = std::min(progress, 0.45f);   // sonné : plié en deux
    } else if (e.mode == world::Enemy::Mode::Dead) {
        act = Act::Death;
        progress = e.stateTime / world::EnemyCamps::kDeathTime;
    } else if (e.mode == world::Enemy::Mode::Rise) {   // la chute à l'envers
        act = Act::Death;
        progress = 1.0f - e.stateTime / world::EnemyCamps::kDeathTime;
    } else if (e.mode == world::Enemy::Mode::Evade) {
        act = Act::Jump;
    }
    const world::EnemySettings& s = enemies_.settings();
    const float run = s.runSpeed * world::EnemyCamps::info(e.kind).speed;
    if (world::isBeast(e.kind)) {
        // Bête : allure pas / galop ; la foulée en cycles (m parcourus / longueur d'un cycle).
        render::AnimalModel& m = beastModels_[static_cast<size_t>(e.kind) - world::kHumanoidKinds];
        const float speed = std::fabs(e.speed);
        if (e.mode == world::Enemy::Mode::Leap) {
            m.poseAction(render::AnimalModel::Act::Leap, e.stateTime / world::EnemyCamps::kLeapTime, 0.0f, s.walkSpeed, run, e.idleTime, e.gait);
            return;
        }
        if (e.mode == world::Enemy::Mode::Charge && e.stateTime < world::EnemyCamps::kChargeWarn) {   // tête basse, il gratte le sol
            m.pose(0.0f, s.walkSpeed, run, render::AnimalModel::Rest::HeadLow, 3.0f * e.stateTime, e.gait);
            return;
        }
        m.poseAction(static_cast<render::AnimalModel::Act>(act), progress, speed, s.walkSpeed, run, e.idleTime, e.gait);
        return;
    }
    render::CharacterModel& m = enemyModels_[static_cast<size_t>(e.kind)];
    m.posedGuard = e.guard;
    // Chef : la cloche levée, puis qui se balance ; ou les bras au ciel.
    const bool casts = e.mode == world::Enemy::Mode::Cast, knell = e.move == world::Enemy::Move::Knell;
    constexpr float kCast = world::EnemyCamps::kCastTime;
    m.posedBell = casts && knell ? (e.stateTime < kCast ? std::min(0.5f * e.stateTime, 0.15f) : 0.15f + 1.5f * (e.stateTime - kCast)) : -1.0f;
    m.posedCall = casts && !knell ? std::min(e.stateTime / 0.3f, 1.0f) : 0.0f;
    m.pose(std::fabs(e.speed), s.walkSpeed, s.runSpeed, e.idleTime, e.gait, act, progress);
}

void App::drawEnemyBars() {
    // Barre de vie au-dessus d'un ennemi blessé ces 5 dernières secondes.
    const float k = static_cast<float>(GetScreenHeight()) / 720.0f;
    const float sx = static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(GetRenderWidth(), 1));
    const float sy = static_cast<float>(GetScreenHeight()) / static_cast<float>(std::max(GetRenderHeight(), 1));
    for (int i : enemiesShown_) {
        const world::Enemy& e = enemies_.enemies()[static_cast<size_t>(i)];
        // Coup annoncé : « ! » orange, puis clair et plus grand quand c'est le moment de lever le bouclier.
        // Coup d'un chef : orange seulement, il ne se pare pas.
        const bool cast = e.mode == world::Enemy::Mode::Cast && e.stateTime < world::EnemyCamps::kCastTime;
        if (const float strike = world::EnemyCamps::strikeIn(e); strike >= 0.0f || cast) {
            const Vector2 top = view2d_.toScreen(Vector3{e.x, island_->heightAt(e.x, e.z) + (e.chief ? 1.0f : 0.88f) * world::EnemyCamps::info(e.kind).height, e.z});
            hud_.drawWarning(Vector2{top.x * sx, top.y * sy - (e.chief ? 32.0f : 6.0f) * k}, !cast && strike <= kParryTime);
        }
        // Chef mis à prix : son nom et sa barre, toujours.
        if (!e.alive() || (!e.chief && (e.health >= e.healthMax || time_ - e.lastHit > 5.0f))) continue;
        const Vector2 head = view2d_.toScreen(Vector3{e.x, island_->heightAt(e.x, e.z) + world::EnemyCamps::info(e.kind).height, e.z});
        if (e.chief) {
            const Quest* bounty = nullptr;   // deux primes sur sa tête : son nom dans l'histoire
            for (const Quest& q : quests_.active) {
                if (q.kind != Quest::Kind::Camp && q.camp == e.camp && (bounty == nullptr || q.chapter >= 0)) bounty = &q;
            }
            if (bounty != nullptr) {
                std::string name = quests_.chiefName(*bounty);   // « le Sonneur » -> « Le Sonneur »
                if (!name.empty()) name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
                hud_.drawLabel(name, Vector2{head.x * sx, head.y * sy - 8.0f * k}, Color{240, 200, 110, 255});
            }
        }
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
        if (d.heal > 0) {
            lessons_ &= ~kHeal;
            drilled(kHealDrill);
        }
        hud_.flashQuick(i);
    }
}

void App::updatePlace() {
    // Lieu où l'on entre : ville, à moins de 40 m de son bord ; ailleurs, à
    // moins de ~2,5 fois le rayon de sa clairière ; on en sort à 1,4 fois
    // cette distance (pas de clignotement à la limite).
    const render::MapStyle& ms = materials_.map;
    auto reach = [&](const world::Place& p) {
        if (p.radius > 0.0f) return p.radius + 40.0f;   // ville
        return std::max(2.5f * ms.remarkable(world::siteOf(p.kind)).radius, 25.0f);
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
            {"merchant-houses", "Maison de marchands"}, {"guild-halls", "Guilde"}, {"customs-houses", "Douane"},
            {"libraries", "Bibliothèque"}, {"dungeons", "Donjon"}, {"sacred-forests", "Bois sacré"},
            {"sacred-palm-groves", "Palmeraie sacrée"}, {"necropolises", "Nécropole"}, {"battlefields", "Champ de bataille"},
            {"mines", "Mine"}, {"caves", "Grotte"}, {"statues", "Statue"},
        };
        std::string kind;
        for (const auto& [id, label] : kKinds) {
            if (p.kind == id) kind = label;
        }
        hud_.showPlace(p.name, kind);
        for (const int e : lore_.about(p.realm, p.faith, p.name)) learn(e);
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
    } else if (merchantHere_ >= 0) {
        const world::Merchant& m = merchants_.all()[static_cast<size_t>(merchantHere_)];
        what = quests_.deliveryFor(m.seed) >= 0 ? "remettre ce qu'on lui envoie" : m.talk.c_str();
    }
    else if (villagerHere_ >= 0) {
        const world::VillagerRole role = villagers_.all()[static_cast<size_t>(villagerHere_)].role;
        what = role == world::VillagerRole::Guard ? "parler au garde" : role == world::VillagerRole::Traveler ? "parler au voyageur" : "parler à l'habitant";
    }
    else if (inscriptionHere_ >= 0) what = inscriptionHere_ == 1 ? "lire l'inscription" : "lire la tombe";
    else if (boardedBoat_ >= 0) what = "descendre de la barque";
    else if (riddenHorse_ >= 0) what = "descendre de cheval";
    else if (!player_.airborne() && !player_.swimming() && horse >= 0 &&
             herds_.horses()[static_cast<size_t>(horse)].mode != world::Horse::Mode::Flee) {
        what = herds_.horses()[static_cast<size_t>(horse)].tamed ? "monter sur le cheval" : "apprivoiser le cheval (appuyer plusieurs fois)";
    } else if (!player_.airborne() && boats_.nearest(player_.x(), player_.z(), kBoardReach) >= 0) {
        what = "monter dans la barque";
    }
    if (what == nullptr) return {};
    return settings_.controls.keyName(Action::Interact) + " : " + what;
}

std::string App::keysOf(Action a) const {
    std::string s;
    for (const int key : settings_.controls.keys[static_cast<size_t>(a)]) {
        if (key != 0) s += (s.empty() ? "" : " / ") + Controls::keyName(key);
    }
    return s;
}

int App::healingSlot() const {
    for (int i = 0; i < 4; ++i) {
        const ItemStack& s = inventory_.slots[static_cast<size_t>(Slot::Quick1) + static_cast<size_t>(i)];
        if (!s.empty() && items_[s.item].heal > 0) return i;
    }
    return -1;
}

std::string App::combatHint() const {
    const auto heal = [this] { return settings_.controls.keyName(static_cast<Action>(static_cast<int>(Action::Quick1) + healingSlot())) + " : se soigner"; };
    if (trainee_ >= 0) {
        const auto count = [this] { return "  ·  " + std::to_string(std::min(drillCount_, kDrillTimes[drill_])) + " / " + std::to_string(kDrillTimes[drill_]); };
        switch (drill_) {
            case kStrikeDrill: return keysOf(Action::Attack) + " : frapper" + count();
            case kBlockDrill: return keysOf(Action::Block) + " (tenu) : parer, dès le « ! »" + count();
            case kDodgeDrill: return keysOf(Action::Dodge) + " : esquiver, au « ! »";
            case kHealDrill: return healingSlot() >= 0 ? heal() : std::string();
            case kFinishDrill: return "Achevez-le";
            default: return {};
        }
    }
    if (!enemyFighting()) return {};
    if ((lessons_ & kBreath) != 0U && vitals_.exhausted) return "À bout de souffle : reculez, bouclier baissé, il revient seul";
    if ((lessons_ & kHeal) != 0U && vitals_.health < 0.5f * vitals_.healthMax && healingSlot() >= 0) return heal();
    // La cloche à main, dès que des morts approchent.
    if ((lessons_ & kBell) != 0U && quests_.handBell() && enemyFighting(bellRange(), true)) {
        return keysOf(Action::Bell) + " : sonner la cloche à main, les morts se recouchent";
    }
    // Au premier combat : frapper, puis esquiver et parer (même dans une partie reprise).
    if (lessons_ & kAttack) return keysOf(Action::Attack) + " : frapper";
    if (lessons_ & (kDodge | kBlock)) {
        std::string s;
        if (lessons_ & kDodge) s = keysOf(Action::Dodge) + " : esquiver";
        if (lessons_ & kBlock) s += (s.empty() ? "" : "   ·   ") + keysOf(Action::Block) + " (tenu) : parer";
        return s;
    }
    // Les coups appris des gardes.
    if ((lessons_ & kCharge) != 0U && knows(kCharged)) return keysOf(Action::Attack) + " (tenu) : coup chargé";
    if ((lessons_ & kRiposte) != 0U && knows(kRiposteId)) return "Parer juste à temps, puis " + keysOf(Action::Attack) + " : riposter";
    return {};
}

std::string App::lessonHint() const {
    const auto key = [this](Action a) { return settings_.controls.keyName(a); };
    if (lessons_ & kWalk) return key(Action::Forward) + " " + key(Action::Left) + " " + key(Action::Back) + " " + key(Action::Right) + " : marcher";
    if (lessons_ & kGuide) return key(Action::Guide) + " : le vent souffle vers la quête";
    if (lessons_ & kTalk) return key(Action::Interact) + " : parler, tout près de quelqu'un";
    if (lessons_ & kJournal) return key(Action::Journal) + " : journal des quêtes";
    if (lessons_ & kMap) return key(Action::Map) + " : grande carte";
    if (lessons_ & kRun) return key(Action::Run) + " : courir";
    return {};
}

void App::drawGameHud() {
    Hud::Frame f;
    f.vitals = &vitals_;
    f.inventory = &inventory_;
    f.catalog = &items_;
    f.icons = &inventoryScreen_;
    f.controls = &settings_.controls;
    if (!playerDead_) {
        f.hint = combatHint();
        if (f.hint.empty() && !(lessons_ & kWalk)) f.hint = interactHint();   // d'abord marcher : au marché, il y a toujours quelqu'un à portée
        if (f.hint.empty()) f.hint = lessonHint();
    }
    f.objective = goal_.objective;
    f.where = goalWhere();
    f.progress = tamingHorse_ >= 0 ? tameProgress_ : -1.0f;
    // Heure (par 10 min : une seconde réelle fait une minute) et moment (la
    // nuit, ou le crépuscule vers midi, dès que tout rougit) ; temps qu'il
    // fait (en transition : celui qui vient).
    const int minutes = static_cast<int>(hour_ * 6.0f) * 10;
    f.clock = TextFormat("%d h %02d  ·  %s", minutes / 60 % 24, minutes % 60, duskAmount() > 0.1f ? "Crépuscule" : "Nuit");
    f.weather = world::Weather::name(weather_.inTransition() ? weather_.target() : weather_.current());
    if (f.weather == "tempete") f.weather = "tempête";
    if (settings_.showMinimap && island_ && island_->hasMap() && worldMap_.ready()) {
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

void App::updateWake(float x, float z, float speed) {
    // Le point 0 suit ; un nouveau point fixe dès qu'on s'est éloigné du
    // dernier (les plus anciens glissent vers la fin). Écart selon la
    // vitesse : les 15 segments couvrent tout le sillage visible.
    auto& w = water_.wake;
    const float spacing = std::clamp(speed * render::WaterSurface::kWakeLife / 15.0f, 0.4f, 1.2f);
    if (std::hypot(x - w[1].x, z - w[1].y) > spacing) {
        for (size_t i = w.size() - 1; i > 0; --i) w[i] = w[i - 1];
    }
    w[0] = Vector4{x, z, time_, speed};
}

void App::updateWaterRings(float dt) {
    if (boardedBoat_ >= 0) return;   // dans la barque : ses propres remous (updateBoating)
    const render::WaterStyle& style = materials_.water;
    // Dans l'eau = les pieds dans l'eau : en l'air (saut), on n'y est plus.
    const bool overWater = player_.distanceIntoWater(*island_) > 0.05f;
    const bool inWater = overWater && !player_.airborne();
    const float speed = player_.speed();
    // Sillage du nageur (ou de qui marche dans l'eau, aussi pendant un saut) ;
    // rien hors de l'eau.
    water_.wakeWidth = 0.3f;
    updateWake(player_.x(), player_.z(), overWater ? speed : 0.0f);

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
    // Celle du joueur se resserre quand il saute.
    const float jump = player_.airborne() ? player_.y() - (island_->heightAt(player_.x(), player_.z()) - player_.sink(*island_)) : 0.0f;
    casters.push_back({player_.x(), player_.z(), 0.35f * (1.0f - 0.4f * std::clamp(jump, 0.0f, 1.0f))});
    // Météo : nuages (lune plus faible), brouillard plus ou moins épais,
    // éclairs (la scène s'illumine d'un coup en blanc bleuté).
    const world::WeatherParams& weather = weather_.params();
    const render::LightStyle light = skyLight();
    frame_ = render::buildFrameLighting(light, materials_.fire, lights_, lanternOn_, lanternPos, casters,
                                        Vector3{player_.x(), 0.0f, player_.z()}, eye, time_);
    frame_.fogDrift = fogDrift_;
    const auto ring = [this](float x, float z, float radius, float force, Vector3 color, float width) {
        if (frame_.ringCount >= render::FrameLighting::kMaxRings) return;
        const auto i = static_cast<size_t>(frame_.ringCount++);
        frame_.rings[i] = Vector4{x, z, radius, force};
        frame_.ringColors[i] = Vector4{color.x, color.y, color.z, width};
    };
    // Onde de la cloche à main : elle s'éteint au bord de sa portée.
    if (const float part = bellTime_ * kBellSpeed / bellRange(); part >= 0.0f && part < 1.0f) {
        ring(bellAt_.x, bellAt_.y, bellTime_ * kBellSpeed, 2.2f * (1.0f - part * part * part), Vector3{1.0f, 0.72f, 0.3f}, 0.7f);
    }
    // Coup fort du joueur : un cercle doré se resserre sur lui à mesure que
    // le coup se charge, puis brille ; il brille aussi tant qu'il peut riposter.
    if (const float force = riposteTime_ > 0.0f ? 1.0f : hero_.charging() ? hero_.charge() : 0.0f; force > 0.0f) {
        ring(player_.x(), player_.z(), 1.8f - 1.1f * force, force >= 1.0f ? 2.4f : 0.4f + 0.8f * force, Vector3{1.0f, 0.72f, 0.3f}, 0.3f);
    }
    // Celles des chefs : glas pâle du Sonneur, rouges des fidèles de
    // l'Oracle ; cercles de feu, de plus en plus vifs jusqu'à l'éclat.
    constexpr Vector3 kKnellColor{0.6f, 0.9f, 1.0f}, kOracleColor{1.0f, 0.16f, 0.08f};
    using Camps = world::EnemyCamps;
    for (const world::Shock& w : enemies_.shocks()) {
        const float gone = w.radius / Camps::kShockRange;
        const bool knell = enemies_.enemies()[static_cast<size_t>(w.from)].move == world::Enemy::Move::Knell;
        ring(w.x, w.z, w.radius, (knell ? 2.6f : 6.0f) * (1.0f - gone * gone * gone), knell ? kKnellColor : kOracleColor, 0.55f);
    }
    for (const world::Omen& o : enemies_.omens()) {
        const float force = o.left > 0.0f ? 0.7f + 1.6f * (1.0f - o.left / Camps::kOmenTime) : 14.0f * (1.0f + o.left / Camps::kOmenGlow);
        ring(o.x, o.z, Camps::kOmenRadius, force, kOracleColor, 0.0f);
    }
    // Carte de lumière : fenêtres et lanternes du monde, autour du point
    // regardé (vue 2D : le centre de l'écran, carré qui couvre l'écran).
    {
        const Vector3 c = config_.view3d ? cameraRig_.target() : view2d_.center();
        const float aspect = static_cast<float>(GetRenderWidth()) / static_cast<float>(std::max(GetRenderHeight(), 1));
        const float size = config_.view3d ? 160.0f : std::clamp(view2d_.viewHeight() * std::max(2.4f, 1.1f * aspect), 64.0f, 400.0f);
        lightMap_.render(grid_->lights(), Vector2{c.x, c.z}, size, materials_.fire, time_);
        frame_.lightMapRect = lightMap_.rect();
    }
    water_.moonLight = 0.299f * frame_.moonColor.x + 0.587f * frame_.moonColor.y + 0.114f * frame_.moonColor.z;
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

float App::duskAmount() const {
    // 0 la nuit, 1 en pleine lueur ; plus de crépuscule une fois l'aube revenue.
    const render::DuskStyle& d = materials_.dusk;
    return (1.0f - dawn_) * hourWindow(hour_, d.from, d.to, d.fade);
}

float App::dayAmount() const {
    const render::DawnStyle& d = materials_.dawn;
    return dawn_ * hourWindow(hour_, d.from, d.to, d.fade);
}

render::LightStyle App::skyLight() const {
    const world::WeatherParams& weather = weather_.params();
    const render::DuskStyle& d = materials_.dusk;
    render::LightStyle l = materials_.light;
    const float t = duskAmount();
    const auto mix = [](Color a, Color b, float k) {
        const auto c = [k](unsigned char x, unsigned char y) {
            return static_cast<unsigned char>(std::lround(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * k));
        };
        return Color{c(a.r, b.r), c(a.g, b.g), c(a.b, b.b), 255};
    };
    l.moonDirection = Vector3Lerp(Vector3Normalize(l.moonDirection), Vector3Normalize(d.direction), t);
    l.moonColor = mix(l.moonColor, d.color, t);
    l.moonIntensity = (l.moonIntensity + (d.intensity - l.moonIntensity) * t) * weather.moon;
    l.ambient = mix(l.ambient, d.ambient, t);
    l.fogColor = mix(l.fogColor, d.fogColor, t);
    l.fogDensity *= weather.fog;
    l.shadowLength += (d.shadowLength - l.shadowLength) * t;
    // Après l'aube : le soleil, de l'est (lever) à l'ouest (coucher), chaud quand il est bas.
    if (const float day = dayAmount(); day > 0.0f) {
        const render::DawnStyle& s = materials_.dawn;
        const float course = PI * std::clamp((hour_ - (s.from - s.fade)) / (s.to - s.from + 2.0f * s.fade), 0.0f, 1.0f);
        const float high = std::sin(course);
        l.moonDirection = Vector3Lerp(l.moonDirection, Vector3Normalize(Vector3{std::cos(course), 0.15f + high, 0.35f}), day);
        l.moonColor = mix(l.moonColor, mix(s.colorLow, s.color, high), day);
        l.moonIntensity += (s.intensity * weather.moon - l.moonIntensity) * day;
        l.ambient = mix(l.ambient, s.ambient, day);
        l.fogColor = mix(l.fogColor, s.fogColor, day);
        l.fogDensity += (s.fogDensity * weather.fog - l.fogDensity) * day;
        l.shadowLength += (s.shadowLength - l.shadowLength) * day;
    }
    return l;
}

Color App::backgroundColor() const {
    // Fond = couleur du brouillard (le lointain s'y fond sans couture),
    // éclairci pendant un éclair.
    const float flash = weather_.flash();
    const Color fog = skyLight().fogColor;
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
    const bool screen = inventoryScreen_.isOpen() || tradeScreen_.isOpen() || dialog_.isOpen() || journal_.isOpen();   // écran par-dessus le jeu
    const bool scene = cinema_.playing();   // cinématique : rien que l'image et ses bandes noires
    // Crépuscule : la lueur rouge monte du bas de l'écran (le sud, vu de
    // dessus), plus faible sous les nuages.
    if (const float dusk = duskAmount() * weather_.params().moon; dusk > 0.0f && !titleScreen && !showOverview_ && !config_.overview) {
        const render::DuskStyle& d = materials_.dusk;
        const int sw = GetScreenWidth(), sh = GetScreenHeight(), bh = static_cast<int>(d.bandHeight * static_cast<float>(sh));
        const auto alpha = static_cast<unsigned char>(std::clamp(255.0f * d.band * dusk, 0.0f, 255.0f));
        DrawRectangleGradientV(0, sh - bh, sw, bh, Color{d.color.r, d.color.g, d.color.b, 0}, Color{d.color.r, d.color.g, d.color.b, alpha});
    }
    if (!config_.view3d && !showOverview_ && !screen && !titleScreen && !scene) {
        drawWind();
        drawEnemyBars();
        drawQuestMarks();
        // Bulle de parole au-dessus de la tête de l'habitant (fondu en fin de bulle).
        if (speaker_ >= 0 && static_cast<size_t>(speaker_) < villagers_.all().size()) {
            const world::Villager& v = villagers_.all()[static_cast<size_t>(speaker_)];
            const Vector2 head = view2d_.toScreen(Vector3Add(footing(v.x, v.z), Vector3{0.0f, 2.0f, 0.0f}));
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
    if (!titleScreen && !scene) {
        drawHud();
        drawMaps();
    }
    if (!showOverview_ && !config_.overview && !screen && !titleScreen && !scene) drawGameHud();
    if (scene) hud_.drawCinema(cinema_.black(), cinema_.bars(), cinema_.inShot() ? cinema_.shot().text : std::string(), cinema_.typed(), cinema_.textAlpha());
    hud_.drawHurt();
    if (playerDead_) hud_.drawCurtain(std::clamp((deathTime_ - 0.8f) / 2.2f, 0.0f, 1.0f), "Vous êtes mort", deathNote_);
    if (inventoryScreen_.isOpen()) {
        const std::string bell = quests_.handBell() ? std::to_string(static_cast<int>(bellMana())) + " mana, " + std::to_string(static_cast<int>(bellRange())) + " m" : std::string();
        inventoryScreen_.draw(inventory_, items_, vitals_, bell);
        drawInventoryCharacter();
    }
    if (tradeScreen_.isOpen() && trading_ >= 0) {
        tradeScreen_.draw(inventory_, items_, merchants_.all()[static_cast<size_t>(trading_)], items_.merchant.sellRate, inventoryScreen_);
    }
    dialog_.draw();
    if (journal_.isOpen()) {
        std::vector<JournalScreen::Entry> entries;
        const int follow = followed();
        for (const Quest& q : quests_.active) {
            JournalScreen::Entry e;
            e.title = quests_.title(q);
            e.giver = q.giverTitle + "  ·  " + q.giverTown;
            if (q.chapter >= 0) e.chapter = quests_.storyLabel + "  ·  " + quests_.storyTitle;
            e.objective = quests_.objective(q);
            const Vector2 goal = q.ready() ? Vector2{q.giverX, q.giverZ} : Vector2{q.targetX, q.targetZ};
            e.where = q.marked() ? whereFrom(goal) : quests_.where(q);   // récolte : où en trouver
            e.marked = q.marked();
            e.reward = quests_.reward(q, items_);
            e.ready = q.ready();
            e.followed = static_cast<int>(entries.size()) == follow;
            entries.push_back(std::move(e));
        }
        // Histoire : le chapitre suivant, pas encore demandé (à la fin : on
        // ne l'abandonne pas).
        if (QuestGiver next; quests_.storyActive() < 0 && quests_.storyGiver(quests_.storyChapter, questWorld(), next)) {
            JournalScreen::Entry e;
            e.title = quests_.chapterTitle(quests_.storyChapter);
            e.chapter = quests_.storyLabel + "  ·  " + quests_.storyTitle;
            e.giver = next.title + "  ·  " + next.town;
            e.objective = quests_.storyNext(next);
            e.where = whereFrom(Vector2{next.x, next.z});
            e.reward = quests_.chapterReward(quests_.storyChapter, items_);
            e.followed = follow < 0;
            e.taken = false;
            entries.push_back(std::move(e));
        }
        std::vector<JournalScreen::Note> notes;
        for (size_t i = 0; i < lore_.entries.size(); ++i) {
            const Lore::Entry& e = lore_.entries[i];
            if (lore_.known[i]) notes.push_back(JournalScreen::Note{e.group, e.title, e.text});
        }
        journal_.draw(entries, quests_.finished, notes, static_cast<int>(lore_.entries.size()));
    }
    if (travelFade_ > 0.0f) DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, travelFade_));   // après un voyage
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

    // Lieu découvert sous le curseur (à moins de 12 px de son repère, sur 720 lignes).
    const Vector2 at{mapCenter_.x + (mouse.x - 0.5f * sw) * mapMpp_, mapCenter_.y + (mouse.y - 0.5f * sh) * mapMpp_};
    hoveredPlace_ = -1;
    const float reach = 12.0f * std::max(1.0f, sh / 720.0f);
    float nearest = reach;
    for (size_t i = 0; i < places_.size(); ++i) {
        const world::Place& p = places_[i];
        const float d = std::hypot(p.x - at.x, p.z - at.y) / mapMpp_;
        if (d < nearest && exploration_.valueAt(p.x, p.z) >= 0.5f) {
            nearest = d;
            hoveredPlace_ = static_cast<int>(i);
        }
    }
    // Clic droit : itinéraire vers ce point (ou ce lieu) ; sur l'arrivée
    // de l'itinéraire en cours : l'effacer.
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        if (routeOn_ && !routeQuest_ && std::hypot(at.x - routeGoal_.x, at.y - routeGoal_.y) / mapMpp_ < reach) {
            routeOn_ = false;
            route_.clear();
            hud_.notify("Itinéraire effacé");
        } else if (hoveredPlace_ >= 0) {
            const world::Place& p = places_[static_cast<size_t>(hoveredPlace_)];
            setRoute(Vector2{p.x, p.z});
        } else {
            setRoute(at);
        }
    }
    // Entrée sur une ville découverte : y voyager (Alt+Entrée : plein écran).
    const bool alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
    if (hoveredPlace_ >= 0 && !alt && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) {
        const world::Place& p = places_[static_cast<size_t>(hoveredPlace_)];
        std::string why;
        if (world::siteOf(p.kind) != world::Site::Town) hud_.notify("On ne voyage que de ville en ville");
        else if (std::hypot(p.x - player_.x(), p.z - player_.z()) < 60.0f) hud_.notify("Vous y êtes déjà");
        else if (!canTravel(why)) hud_.notify(why);
        else travelTo(p);
    }
}

std::vector<world::RoadGraph::Point> App::findPath(world::RoadGraph::Point a, world::RoadGraph::Point b, bool* onRoads) const {
    std::vector<world::RoadGraph::Point> path = roadGraph_.find(a, b, onRoads);
    if (*onRoads) return path;
    const float d = std::hypot(b.x - a.x, b.z - a.z);
    for (float t = 0.0f; t < d; t += 3.0f) {
        if (island_->coastDistance(a.x + (b.x - a.x) * t / d, a.z + (b.z - a.z) * t / d) > 0.0f) return roadGraph_.find(a, b, onRoads, false);
    }
    return path;
}

float App::routeLeft() const {
    float left = 0.0f;
    Vector2 at{player_.x(), player_.z()};
    for (const Vector2& p : route_) {
        left += std::hypot(p.x - at.x, p.y - at.y);
        at = p;
    }
    return left;
}

void App::setRoute(Vector2 goal, bool announce) {
    bool onRoads = false;
    const double start = GetTime();
    const std::vector<world::RoadGraph::Point> path =
        findPath(world::RoadGraph::Point{player_.x(), player_.z()}, world::RoadGraph::Point{goal.x, goal.y}, &onRoads);
    const double ms = (GetTime() - start) * 1000.0;
    route_.clear();
    for (size_t i = 1; i < path.size(); ++i) route_.push_back(Vector2{path[i].x, path[i].z});   // sans le départ (le joueur)
    routeOn_ = true;
    routeGoal_ = goal;
    float length = 0.0f;
    for (size_t i = 1; i < path.size(); ++i) length += std::hypot(path[i].x - path[i - 1].x, path[i].z - path[i - 1].z);
    routeRetry_ = onRoads || length < 400.0f ? 3.0f : 30.0f;   // aucune route n'y mène : inutile d'en chercher sans cesse
    TraceLog(LOG_INFO, "ROUTE: to %.0f,%.0f, %.0f m, %d points, %s (%.1f ms)", static_cast<double>(goal.x), static_cast<double>(goal.y),
             static_cast<double>(length), static_cast<int>(path.size()), onRoads ? "by the roads" : "straight", ms);
    if (!announce) return;
    routeQuest_ = false;   // choisi sur la carte : passe avant celui de la quête
    hud_.notify("Itinéraire : " + lengthText(length) +
                (onRoads ? " par les routes" : length < 400.0f ? ", tout droit" : ", tout droit (aucune route n'y mène)"));
}

void App::updateRoute(float dt) {
    // La quête suivie trace son chemin, sauf itinéraire choisi sur la carte.
    goal_ = currentGoal();
    if (!routeOn_ || routeQuest_) {
        Vector2 to = goal_.at;
        if (goal_.ferry >= 0) to = Vector2{merchants_.all()[static_cast<size_t>(goal_.ferry)].x, merchants_.all()[static_cast<size_t>(goal_.ferry)].z};
        routeQuest_ = true;
        if (!goal_.marked) {
            routeOn_ = false;
            route_.clear();
        } else if (!routeOn_ || std::hypot(to.x - routeGoal_.x, to.y - routeGoal_.y) > 1.0f) {
            setRoute(to, false);
        }
    }
    if (!routeOn_) return;
    const Vector2 me{player_.x(), player_.z()};
    if (std::hypot(me.x - routeGoal_.x, me.y - routeGoal_.y) < 12.0f) {
        route_.clear();
        if (routeQuest_) return;   // il reste à parler, ou à fouiller : si l'on s'éloigne, le chemin revient
        routeOn_ = false;
        hud_.notify("Vous êtes arrivé");
        return;
    }
    // Points dépassés : le plus proche des 40 suivants (~240 m) devient le
    // premier. On s'arrête quand le tracé s'éloigne : après un pont, il
    // repasse près d'ici, sur l'autre rive.
    size_t best = 0;
    float bestD = 1e9f;
    for (size_t i = 0; i < route_.size() && i < 40; ++i) {
        const float d = std::hypot(route_[i].x - me.x, route_[i].y - me.y);
        if (d < bestD) {
            bestD = d;
            best = i;
        } else if (d > bestD + 20.0f) {
            break;
        }
    }
    if (bestD < 30.0f) {
        route_.erase(route_.begin(), route_.begin() + static_cast<std::ptrdiff_t>(best));
        routeRetry_ = 3.0f;
        return;
    }
    // Itinéraire quitté : recalculé depuis ici (au plus toutes les 3 s, ou 30 : setRoute).
    routeRetry_ -= dt;
    if (routeRetry_ <= 0.0f) setRoute(routeGoal_, false);
}

void App::callWind() {
    lessons_ &= ~kGuide;
    if (!routeOn_) {
        hud_.notify(goal_.objective.empty() ? "Aucune quête à suivre" : "Cette quête n'a pas de lieu précis");
        return;
    }
    if (gustTime_ < kGustTime) return;   // la précédente souffle encore
    if (std::hypot(routeGoal_.x - player_.x(), routeGoal_.y - player_.z()) < 3.0f) return;   // on y est
    gustTime_ = 0.0f;
    streaks_.clear();
}

void App::updateWind(float dt) {
    // Monte en 0,6 s, retombe sur les 1,5 dernières.
    const float before = gustTime_;
    gustTime_ += dt;
    gust_ = std::clamp(gustTime_ / 0.6f, 0.0f, 1.0f) * std::clamp((kGustTime - gustTime_) / 1.5f, 0.0f, 1.0f);
    for (Streak& s : streaks_) {
        s.age += dt;
        s.along += s.speed * dt;
    }
    streaks_.erase(std::remove_if(streaks_.begin(), streaks_.end(), [](const Streak& s) { return s.age >= kStreakLife; }), streaks_.end());
    if (gust_ <= 0.0f) return;
    // Droit sur l'arrivée, d'où que l'on soit ; le vent tourne en douceur.
    const Vector2 me{player_.x(), player_.z()};
    const Vector2 to = Vector2Subtract(routeGoal_, me);
    const float left = Vector2Length(to);
    if (left > 1.0f) {
        Vector2& d = glyphRenderer_.windDirection;
        const float turn = std::remainder(std::atan2(to.y, to.x) - std::atan2(d.y, d.x), 2.0f * PI);
        d = Vector2Rotate(d, turn * std::min(4.0f * dt, 1.0f));
    }
    // Un trait tous les 0,07 s, d'un peu derrière soi.
    constexpr float kEvery = 0.07f;
    if (left < 3.0f || gustTime_ > kGustTime - 1.5f || std::floor(gustTime_ / kEvery) == std::floor(before / kEvery)) return;
    std::uint32_t h = world::hash32(static_cast<std::uint32_t>(time_ * 1000.0f));
    const auto random = [&h](float a, float b) {
        h = world::hash32(h + 1U);
        return a + (b - a) * world::unitFloat(h);
    };
    streaks_.push_back(Streak{me, Vector2Scale(to, 1.0f / left), left, random(-10.0f, 4.0f), random(-4.0f, 4.0f), random(0.3f, 1.8f), random(10.0f, 14.0f),
                              random(0.0f, 6.28f), 0.0f, random(0.0f, 1.0f) < 0.3f});
}

void App::drawWind() const {
    const float sx = static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(GetRenderWidth(), 1));
    const float sy = static_cast<float>(GetScreenHeight()) / static_cast<float>(std::max(GetRenderHeight(), 1));
    const float size = std::max(12.0f, 0.5f * view2d_.pixelsPerMeter() * sy);
    for (const Streak& s : streaks_) {
        const auto at = [&](float along) {
            const float side = s.side + 0.5f * std::sin(0.5f * along + s.phase);
            const Vector2 g = Vector2Add(s.from, Vector2Add(Vector2Scale(s.dir, along), Vector2{-s.dir.y * side, s.dir.x * side}));
            const Vector2 v = view2d_.toScreen(Vector3{g.x, island_->heightAt(g.x, g.y) + s.height + 0.2f * std::sin(0.8f * along + s.phase), g.y});
            return Vector2{v.x * sx, v.y * sy};
        };
        const float fade = std::min({1.0f, s.age / 0.3f, (kStreakLife - s.age) / 0.7f});
        Vector2 ahead = at(s.along + 0.4f);
        for (float d = 0.0f; d < kStreakLength; d += 0.45f) {
            const float along = s.along - d;
            if (along > s.left) continue;   // le but passé : plus rien
            const Vector2 p = at(along);
            const float k = fade * (1.0f - d / kStreakLength);
            const float angle = std::atan2(ahead.y - p.y, ahead.x - p.x) * RAD2DEG;
            const bool spark = s.gold && d == 0.0f;
            hud_.drawSymbol(spark ? "*" : "~", p, angle, spark ? 1.5f * size : size,
                            spark ? Color{255, 206, 110, static_cast<unsigned char>(255.0f * fade)}
                                  : Color{214, 226, 240, static_cast<unsigned char>(225.0f * k)});
            ahead = p;
        }
    }
}

bool App::canTravel(std::string& why) const {
    if (playerDead_) return false;
    if (boardedBoat_ >= 0) why = "Pas de voyage en barque";
    else if (player_.swimming()) why = "Pas de voyage à la nage";
    else if (enemyFighting()) why = "Pas de voyage pendant un combat";
    else return true;
    return false;
}

void App::travelTo(const world::Place& place) {
    // À côté de la pierre centrale (6 m au sud, comme --goto, sinon autour,
    // à 6 puis 10 m), au sec et hors des maisons ; avec son cheval s'il est
    // monté ou à moins de 40 m.
    float x = place.x, z = place.z + 6.0f;
    for (int i = 0; i < 16 && (island_->coastDistance(x, z) > -1.0f || grid_->inside(x, z)); ++i) {
        const float a = static_cast<float>(i % 8) * 0.785398f, r = i < 8 ? 6.0f : 10.0f;
        x = place.x + std::sin(a) * r;
        z = place.z + std::cos(a) * r;
    }
    const int horse = riddenHorse_ >= 0 ? riddenHorse_ : myHorse_;
    if (horse >= 0 && static_cast<size_t>(horse) < herds_.horses().size()) {
        world::Horse& h = herds_.horses()[static_cast<size_t>(horse)];
        if (horse == riddenHorse_ || std::hypot(h.x - player_.x(), h.z - player_.z()) < 40.0f) {
            h.x = horse == riddenHorse_ ? x : x + 2.0f;   // mené : à côté
            h.z = z;
            h.speed = 0.0f;
        }
    }
    player_.spawn(x, z);
    currentPlace_ = -1;   // le nom du lieu s'affiche en arrivant
    for (TrailPoint& t : trail_) t = TrailPoint{};
    water_.wake.fill(Vector4{});
    cameraRig_.setTarget(Vector3{x, island_->heightAt(x, z) + 0.8f, z});
    chunks_.update(detailCamera(), true);
    showOverview_ = false;
    travelFade_ = 1.0f;
    if (routeOn_) setRoute(routeGoal_, false);
    TraceLog(LOG_INFO, "TRAVEL: to %s (%.0f, %.0f)", place.name.c_str(), static_cast<double>(x), static_cast<double>(z));
}

void App::openBigMap() {
    // À l'ouverture : toute la carte visible.
    lessons_ &= ~kMap;
    showOverview_ = true;
    if (!island_) return;
    const world::Bounds b = island_->bounds();
    const float sw = static_cast<float>(GetScreenWidth()), sh = static_cast<float>(GetScreenHeight()), k = std::max(1.0f, sh / 720.0f);
    mapMpp_ = std::max((b.x1 - b.x0) / (sw - 80.0f * k), (b.z1 - b.z0) / (sh - 120.0f * k));   // marges de drawMaps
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
    if (routeOn_) {
        scene.route = &route_;
        scene.goal = routeGoal_;
    }
    scene.quests = questMarks();
    scene.font = &hud_.font();
    for (const world::Horse& h : herds_.horses()) {
        if (h.tamed) scene.tamed.push_back(Vector2{h.x, h.z});
        else if (std::hypot(h.x - player_.x(), h.z - player_.z()) < 300.0f) scene.wild.push_back(Vector2{h.x, h.z});
    }
    if (showOverview_ || config_.overview) {
        // Grande carte : tout l'écran (marges), zone vue à l'écran.
        if (config_.overview && !showOverview_) {
            // --overview / --map-zoom : ouverte dès le départ.
            openBigMap();
            if (config_.mapZoom > 0.0f) {
                mapMpp_ = config_.mapZoom;
                mapCenter_ = Vector2{player_.x(), player_.z()};
            }
        }
        DrawRectangle(0, 0, static_cast<int>(sw), static_cast<int>(sh), Color{6, 8, 12, 235});
        const float viewH = cameraRig_.viewHeight(), viewW = viewH * sw / sh;
        scene.cameraView = Rectangle{cameraRig_.target().x - 0.5f * viewW, cameraRig_.target().z - 0.5f * viewH, viewW, viewH};
        render::WorldMap::View view;
        const float k = std::max(1.0f, sh / 720.0f);   // textes et marges : à la taille de l'écran
        view.screen = Rectangle{40.0f * k, 60.0f * k, sw - 80.0f * k, sh - 120.0f * k};
        view.center = mapCenter_;
        view.metersPerPixel = mapMpp_;
        worldMap_.draw(view, scene);
        DrawRectangleLinesEx(view.screen, 2.0f, Color{200, 176, 120, 255});
        const Color gold{240, 220, 170, 255};
        const std::string help = "Molette : zoom  ·  glisser : déplacer  ·  clic droit : itinéraire  ·  Entrée sur une ville : voyager  ·  " +
                                 settings_.controls.keyName(Action::MapCenter) + " : sur moi  ·  " + settings_.controls.keyName(Action::Map) + " : fermer";
        hud_.text("Carte de Tivia", Vector2{44.0f * k, 20.0f * k}, 28.0f * k, gold);
        hud_.text(help, Vector2{44.0f * k, sh - 44.0f * k}, std::min(17.0f * k, 17.0f * (sw - 88.0f * k) / hud_.measure(help, 17.0f)), Color{200, 190, 170, 255});
        // Lieu sous le curseur : ce qu'on peut y faire.
        if (hoveredPlace_ >= 0 && static_cast<size_t>(hoveredPlace_) < places_.size()) {
            const world::Place& p = places_[static_cast<size_t>(hoveredPlace_)];
            const float away = std::hypot(p.x - player_.x(), p.z - player_.z());
            std::string why, line = "Clic droit : itinéraire (" + lengthText(away) + " à vol d'oiseau)";
            if (world::siteOf(p.kind) == world::Site::Town) {
                if (away < 60.0f) line += "  ·  vous êtes ici";
                else if (canTravel(why)) line += "  ·  Entrée : voyager";
                else line += "  ·  " + why;
            }
            const Vector2 mouse = GetMousePosition();
            const float tw = hud_.measure(line, 16.0f * k), tx = std::min(mouse.x + 16.0f * k, sw - 50.0f * k - tw), ty = mouse.y + 14.0f * k;
            DrawRectangleRec(Rectangle{tx - 6.0f * k, ty - 4.0f * k, tw + 12.0f * k, 24.0f * k}, Color{20, 16, 12, 230});
            hud_.text(line, Vector2{tx, ty}, 16.0f * k, gold);
        }
        if (routeOn_) {
            const std::string text = (routeQuest_ ? "Quête suivie : " : "Itinéraire : ") + lengthText(routeLeft()) +
                                     (routeQuest_ ? "   (clic droit : autre itinéraire)" : "   (clic droit sur l'arrivée : effacer)");
            hud_.text(text, Vector2{sw - 44.0f * k - hud_.measure(text, 18.0f * k), 27.0f * k}, 18.0f * k, Color{255, 214, 110, 255});
        }
        // Échelle.
        const float barMeters = mapMpp_ > 8.0f ? 1000.0f : (mapMpp_ > 2.0f ? 200.0f : 50.0f);
        const float barPx = barMeters / mapMpp_;
        const float bx = sw - 60.0f * k - barPx, by = sh - 80.0f * k;
        DrawRectangleRec(Rectangle{bx, by, barPx, 4.0f * k}, gold);
        hud_.text(TextFormat("%.0f m", static_cast<double>(barMeters)), Vector2{bx, by - 18.0f * k}, 16.0f * k, gold);
        hud_.drawNotices(sh - 96.0f * k);
        return;
    }
    if (!settings_.showMinimap) return;
    // Mini-carte : ronde, en haut à droite, centrée sur le joueur, nord en
    // haut, 100 m de rayon.
    const float diameter = std::round(0.34f * sh);
    render::WorldMap::View view;
    view.screen = Rectangle{sw - diameter - 24.0f, 24.0f, diameter, diameter};
    view.center = scene.player;
    view.metersPerPixel = 100.0f / (0.5f * diameter);
    view.circle = true;
    worldMap_.draw(view, scene);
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
    // ~1,5 m en vue 2D : tout le personnage). À cheval : autour du cheval.
    const Matrix mvp = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    auto ndc = [&](Vector3 p) {
        const float x = mvp.m0 * p.x + mvp.m4 * p.y + mvp.m8 * p.z + mvp.m12;
        const float y = mvp.m1 * p.x + mvp.m5 * p.y + mvp.m9 * p.z + mvp.m13;
        const float z = mvp.m2 * p.x + mvp.m6 * p.y + mvp.m10 * p.z + mvp.m14;
        const float w = mvp.m3 * p.x + mvp.m7 * p.y + mvp.m11 * p.z + mvp.m15;
        return std::fabs(w) > 1e-6f ? Vector3{x / w, y / w, z / w} : Vector3{0.0f, 0.0f, 1.0f};
    };
    const bool riding = riddenHorse_ >= 0;
    const Vector3 at = riding ? horseFeet(herds_.horses()[static_cast<size_t>(riddenHorse_)]) : Vector3{player_.x(), player_.y(), player_.z()};
    const Vector3 center{at.x, at.y + 0.9f, at.z};
    const Vector3 c = ndc(center);
    const Vector3 top = ndc(Vector3{center.x, center.y + (riding ? 2.8f : 2.0f), center.z});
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

void App::drawTreeFill(const Camera3D& camera, float part, bool reflection) {
    if (treeFillShader_.id != 0) {
        const Vector4 hole = reflection ? Vector4{} : seeThrough();
        const float aspect = static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(GetScreenHeight(), 1));
        const Vector2 windDir = Vector2Normalize(glyphRenderer_.windDirection);
        auto set = [this](const char* name, const void* value, int type) {
            SetShaderValue(treeFillShader_, GetShaderLocation(treeFillShader_, name), value, type);
        };
        set("seeThrough", &hole, SHADER_UNIFORM_VEC4);
        set("viewAspect", &aspect, SHADER_UNIFORM_FLOAT);
        set("part", &part, SHADER_UNIFORM_FLOAT);
        set("windDir", &windDir, SHADER_UNIFORM_VEC2);
        set("windStrength", &glyphRenderer_.windStrength, SHADER_UNIFORM_FLOAT);
        set("windOffset", &glyphRenderer_.windOffset, SHADER_UNIFORM_VEC2);
        set("treeSway", &materials_.treeSway, SHADER_UNIFORM_FLOAT);
        set("time", &time_, SHADER_UNIFORM_FLOAT);
    }
    chunks_.drawTreeFill(camera, treeFillShader_);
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
    shadows_.render(view2d_, chunks_, cull, frame_.moonDir, skyLight().shadowLength, pointLight, width, height);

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
        // Chevaux (hors celui qu'on monte) et autres bêtes paisibles visibles :
        // les plus proches du centre de l'écran, une passe ASCII chacun.
        animalsShown_.clear();
        std::vector<std::pair<float, ShownAnimal>> seen;
        for (int kind = -1; kind < static_cast<int>(wildlife_.size()); ++kind) {
            const auto& animals = (kind < 0 ? herds_ : wildlife_[static_cast<size_t>(kind)]->herds).horses();
            for (size_t i = 0; i < animals.size(); ++i) {
                const world::Horse& h = animals[i];
                if ((kind < 0 && static_cast<int>(i) == riddenHorse_) || h.x < area.x - 3.0f || h.x > area.x + area.width + 3.0f || h.z < area.y - 3.0f ||
                    h.z > area.y + area.height + 3.0f) continue;
                seen.emplace_back(std::hypot(h.x - center.x, h.z - center.z), ShownAnimal{kind, static_cast<int>(i)});
            }
        }
        std::sort(seen.begin(), seen.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (size_t k = 0; k < seen.size() && k < animalPasses_.size(); ++k) animalsShown_.push_back(seen[k].second);
        // Ennemis visibles, de même ; ceux qui sont à terre depuis peu passent après ceux qui sont debout.
        enemiesShown_.clear();
        std::vector<std::pair<float, int>> foes;
        const auto& list = enemies_.enemies();
        for (size_t i = 0; i < list.size(); ++i) {
            const world::Enemy& e = list[i];
            if (!e.alive() && e.stateTime > world::EnemyCamps::kCorpseTime) continue;
            if (e.x < area.x - 2.0f || e.x > area.x + area.width + 2.0f || e.z < area.y - 2.0f || e.z > area.y + area.height + 2.0f) continue;
            foes.emplace_back(std::hypot(e.x - center.x, e.z - center.z) + (e.alive() ? 0.0f : 1000.0f), static_cast<int>(i));
        }
        std::sort(foes.begin(), foes.end());
        for (size_t k = 0; k < foes.size() && k < enemyPasses_.size(); ++k) enemiesShown_.push_back(foes[k].second);
        // Marchands visibles, de même.
        merchantsShown_.clear();
        std::vector<std::pair<float, int>> sellers;
        const auto& merchants = merchants_.all();
        for (size_t i = 0; i < merchants.size(); ++i) {
            const world::Merchant& m = merchants[i];
            if (m.walker >= 0) continue;   // colporteur : dessiné comme habitant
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
        // Les marchands visibles prennent leurs passes sur celles des habitants
        // (réglage « Habitants affichés ») : même coût en tout.
        const size_t folkPasses = villagerPasses_.size() - std::min(merchantsShown_.size(), villagerPasses_.size());
        for (size_t k = 0; k < folk.size() && k < folkPasses; ++k) villagersShown_.push_back(folk[k].second);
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
    drawTreeFill(cull, 2.0f, true);
    drawBoats();
    chunks_.drawStone(stone_, atlas_, cull, true);
    chunks_.drawMoss(glyphRenderer_, atlas_, cull, time_, true);
    // Reflet du personnage : seulement ce qui sort de l'eau (en nageant ou
    // en marchant dans l'eau, le reste est sous la surface).
    const auto waterCut = [this](Vector3 at) {   // la surface de l'eau si les pieds sont dessous, sinon rien à couper
        const float level = island_->waterLevelAt(at.x, at.z);
        return at.y < level - 0.01f ? level : -1.0e6f;
    };
    hero_.clipBelow = waterCut(feet);
    hero_.draw(feet, player_.facing(), Vector3Subtract(feet, Vector3Scale(forward, 8.0f)));
    {
        std::vector<ShownAnimal> reflected = animalsShown_;
        if (riddenHorse_ >= 0) reflected.push_back(ShownAnimal{-1, riddenHorse_});
        for (const ShownAnimal& a : reflected) {
            const Vector3 hf = horseFeet(animalAt(a));
            drawAnimal(a, hf, Vector3Subtract(hf, Vector3Scale(forward, 8.0f)), waterCut(hf));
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
    // cheval de profil ou de dos (sous les pieds du cavalier), un corps
    // couché. Seule cette zone est traitée.
    const auto spriteRegion = [ppm](Vector2 at) { return Rectangle{at.x - 2.2f * ppm, at.y - 3.0f * ppm, 4.4f * ppm, 5.0f * ppm}; };
    // Les autres (bêtes, ennemis, habitants, marchands) : chacun son image,
    // même caméra, placée pour que ses pieds tombent à leur place sur la carte.
    const auto beginSprite = [&](render::AsciiPass& pass, Vector3 at) {
        const Vector2 foot = view2d_.toScreen(at);
        const float x = (foot.x - 0.5f * static_cast<float>(width)) / ppm, y = (0.5f * static_cast<float>(height) - foot.y) / ppm;
        Camera3D cam = sprite;
        cam.target = Vector3Subtract(at, Vector3Add(Vector3{x, 0.0f, 0.0f}, Vector3Scale(screenUp, y)));
        cam.position = Vector3Subtract(cam.target, Vector3Scale(forward, 30.0f));
        pass.region = spriteRegion(foot);
        pass.begin(width, height);
        BeginMode3D(cam);
    };
    // Héros et chevaux dans l'eau : sous la surface, le corps s'efface peu à
    // peu (character.fs, soak) ; la présence est dans l'alpha : pas de mélange.
    const int locSoak = GetShaderLocation(hero_.shader(), "soak");
    Vector2 soak{0.6f, time_};
    SetShaderValue(hero_.shader(), locSoak, &soak, SHADER_UNIFORM_VEC2);
    rlDisableColorBlend();
    ascii_.region = spriteRegion(anchor);
    ascii_.begin(width, height);
    BeginMode3D(sprite);
    hero_.draw(feet, player_.facing(), Vector3Subtract(feet, Vector3Scale(forward, 8.0f)));
    if (riddenHorse_ >= 0) {   // le cheval monté, dans le même sprite que son cavalier
        const ShownAnimal horse{-1, riddenHorse_};
        const Vector3 hf = horseFeet(animalAt(horse));
        drawAnimal(horse, hf, Vector3Subtract(hf, Vector3Scale(forward, 8.0f)), waterCut(hf));
    }
    EndMode3D();
    ascii_.end();
    hero_.clipBelow = -1.0e6f;
    // Bêtes visibles.
    for (size_t k = 0; k < animalsShown_.size(); ++k) {
        const Vector3 hf = horseFeet(animalAt(animalsShown_[k]));
        beginSprite(*animalPasses_[k], hf);
        drawAnimal(animalsShown_[k], hf, Vector3Subtract(hf, Vector3Scale(forward, 8.0f)), waterCut(hf));
        EndMode3D();
        animalPasses_[k]->end();
    }
    rlEnableColorBlend();
    soak = Vector2{};
    SetShaderValue(hero_.shader(), locSoak, &soak, SHADER_UNIFORM_VEC2);
    // Squelettes : de même, chacun son sprite. Mort : couché, puis il
    // s'enfonce dans le sol (rien n'est dessiné sous le sol) et disparaît.
    for (size_t k = 0; k < enemiesShown_.size(); ++k) {
        const world::Enemy& e = enemies_.enemies()[static_cast<size_t>(enemiesShown_[k])];
        const Vector3 ef{e.x, island_->heightAt(e.x, e.z), e.z};
        constexpr float kSinkStart = world::EnemyCamps::kCorpseTime - world::EnemyCamps::kSinkTime;
        const float sink = e.alive() ? 0.0f : 0.9f * std::clamp((e.stateTime - kSinkStart) / world::EnemyCamps::kSinkTime, 0.0f, 1.0f);
        const float clip = e.alive() ? -1.0e6f : ef.y - 0.02f;
        // Bond : un arc au-dessus du sol (jusqu'à 0,5 m au milieu).
        const float lift = e.mode == world::Enemy::Mode::Leap
                               ? 0.5f * std::sin(PI * std::clamp(e.stateTime / world::EnemyCamps::kLeapTime, 0.0f, 1.0f))
                           : e.mode == world::Enemy::Mode::Evade
                               ? 0.25f * std::sin(PI * std::clamp(e.stateTime / world::EnemyCamps::kEvadeTime, 0.0f, 1.0f))
                               : 0.0f;
        const Vector3 drawn{ef.x, ef.y - sink + lift, ef.z}, view = Vector3Subtract(ef, Vector3Scale(forward, 8.0f));
        beginSprite(*enemyPasses_[k], ef);
        if (world::isUndead(e.kind)) {   // morts : dos voûté, pas saccadés
            render::CharacterModel& model = enemyModels_[static_cast<size_t>(e.kind)];
            model.hunch = materials_.enemies.undeadHunch;
            const float* eyes = materials_.enemies.undeadEyes;
            model.glowColor = Vector3{eyes[0] / 255.0f, eyes[1] / 255.0f, eyes[2] / 255.0f};
            model.jerkSteps = materials_.enemies.undeadSteps;
        }
        poseEnemy(e);
        if (world::isBeast(e.kind)) {
            render::AnimalModel& beast = beastModels_[static_cast<size_t>(e.kind) - world::kHumanoidKinds];
            beast.selfLight = materials_.enemies.selfLight;
            beast.draw(drawn, e.heading, view, clip, coatOf(world::EnemyCamps::info(e.kind).key, e.seed, island_->biomeAt(e.homeX, e.homeZ)), e.seed);
        } else {
            render::CharacterModel& model = enemyModels_[static_cast<size_t>(e.kind)];
            model.selfLight = world::isUndead(e.kind) ? materials_.enemies.undeadLight : materials_.enemies.cultLight;
            if (e.kind == world::EnemyKind::Cultist) {
                const float* t = materials_.enemies.cultTint;
                model.tint(Color{static_cast<unsigned char>(std::clamp(t[0], 0.0f, 255.0f)), static_cast<unsigned char>(std::clamp(t[1], 0.0f, 255.0f)),
                                 static_cast<unsigned char>(std::clamp(t[2], 0.0f, 255.0f)), 255});
            }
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
        const Vector3 vf = footing(v.x, v.z);
        beginSprite(*villagerPasses_[k], vf);
        // Ce qu'il tient : le garde son épée (chargée une fois) ; un voyageur
        // une chope (pas le colporteur), un mage son bâton, les autres rien.
        if (v.role != world::VillagerRole::Guard) {
            model.hold(0, v.role == world::VillagerRole::Traveler && !v.pedlar ? "mug" : (v.look == 3 ? "staff" : ""));
        }
        const bool swinging = v.swing >= 0.0f;
        model.pose(v.speed, world::Player::kWalkSpeed, world::Player::kRunSpeed, v.idleTime, v.gait,
                   swinging ? render::CharacterModel::Act::Attack : render::CharacterModel::Act::None,
                   swinging ? v.swing / world::Villagers::kSwingTime : 0.0f);
        const render::Dyes dyes = render::folkDyes(materials_.folk, static_cast<render::FolkLook>(static_cast<size_t>(v.look) % villagerModels_.size()), v.seed, true,
                                                   static_cast<std::uint32_t>(v.place + 1));
        model.dyes = &dyes;
        model.draw(vf, v.heading, Vector3Subtract(vf, Vector3Scale(forward, 8.0f)));
        model.dyes = nullptr;
        EndMode3D();
        villagerPasses_[k]->end();
    }
    // Marchands : de même, au repos, face au sud, les mains vides.
    for (size_t k = 0; k < merchantsShown_.size(); ++k) {
        const world::Merchant& m = merchants_.all()[static_cast<size_t>(merchantsShown_[k])];
        static constexpr render::FolkLook kLooks[4] = {render::FolkLook::Ranger, render::FolkLook::Barbarian, render::FolkLook::Mage, render::FolkLook::Rogue};
        const render::FolkLook look = kLooks[static_cast<size_t>(m.look) % std::size(kLooks)];
        render::CharacterModel& model = villagerModels_[static_cast<size_t>(look)];
        model.hold(0, "");
        const Vector3 mf = footing(m.x, m.z);
        beginSprite(*merchantPasses_[k], mf);
        model.pose(0.0f, world::Player::kWalkSpeed, world::Player::kRunSpeed, time_ + 7.0f * world::unitFloat(m.seed), 0.0f,
                   render::CharacterModel::Act::None, 0.0f);
        // Le forgeron et le prêtre gardent la tenue de leur métier.
        const render::Dyes dyes = render::folkDyes(materials_.folk, look, m.seed, m.trade != world::Trade::Forge && m.trade != world::Trade::Chapel, 0);
        model.dyes = &dyes;
        model.draw(mf, m.heading, Vector3Subtract(mf, Vector3Scale(forward, 8.0f)));
        model.dyes = nullptr;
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
    stoneText_.end();
    // Feuillages : de même, dans leur propre image (d'autres symboles).
    treeText_.begin(width, height);
    view2d_.begin();
    drawTreeFill(cull, 1.0f, false);
    view2d_.end();
    treeText_.end();
    rlEnableColorBlend();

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
    drawTreeFill(cull, 0.0f, false);
    view2d_.end();
    view2d_.begin();
    glyphRenderer_.shadowMap = 0;   // la mousse et la suite : pas d'ombre portée
    glyphRenderer_.shadowLight = -1;
    // Pierre : grille de texte accrochée à la carte (ancre = origine du
    // monde à l'écran), cases de taille fixe sur la carte ([stone] text_cell).
    stoneText_.drawCells(atlas_, view2d_.toScreen(Vector3{0.0f, 0.0f, 0.0f}),
                         Vector2Scale(materials_.stone.textCell, ppm));
    treeText_.drawCells(atlas_, view2d_.toScreen(Vector3{0.0f, 0.0f, 0.0f}), Vector2Scale(materials_.stone.textCell, ppm));
    chunks_.drawMoss(glyphRenderer_, atlas_, cull, time_, false);
    // Personnage : sprite à la profondeur de ses pieds (l'herbe plus au sud
    // passe devant ses jambes, celle plus au nord derrière lui), ou plutôt du
    // bout du corps le plus proche de la caméra : sinon le sol et l'herbe
    // devant son milieu coupent l'arrière d'un cheval vu de dos. half : m du
    // milieu à ce bout ; + 20 cm : la largeur des appuis.
    const auto bodyDepth = [this](Vector3 at, float heading, float half) {
        at.z += 0.2f + half * std::fabs(std::cos(heading));
        return view2d_.depthOf(at);
    };
    constexpr float kLying = 1.4f;       // corps couché
    constexpr float kFourLegs = 0.32f;   // x longueur : moitié du corps, vue inclinée de 40°
    ascii_.forcedDepth = bodyDepth(feet, player_.facing(), hero_.dead() ? kLying : 0.0f);
    if (riddenHorse_ >= 0) {
        const world::Horse& h = herds_.horses()[static_cast<size_t>(riddenHorse_)];
        ascii_.forcedDepth = bodyDepth(horseFeet(h), h.heading, kFourLegs * horseModel_.length());
    }
    // Taille des cases : le personnage garde ~22 lignes de symboles quelle
    // que soit la distance (de loin, cases plus petites, jusqu'à 4 px de
    // haut), sans dépasser la taille normale (8 px pour 720 lignes) de près.
    // Petites cases : fond plus clair, la silhouette reste lisible.
    const float screenScale = static_cast<float>(height) / 720.0f;
    const float spritePx = ppm * 1.4f;   // hauteur du personnage à l'écran
    const float normalCell = ascii_.cellPixels.y * screenScale;
    const float cellH = std::clamp(spritePx / 22.0f, std::min(4.0f, normalCell), normalCell);
    const float small = std::clamp((normalCell - cellH) / std::max(normalCell - 4.0f, 1.0f), 0.0f, 1.0f);
    const auto putSprite = [&](render::AsciiPass& pass, Vector3 at, float depth) {
        const Vector2 foot = view2d_.toScreen(at);
        pass.forcedDepth = depth;
        pass.backgroundScale = 0.16f + 0.3f * small;
        pass.drawCells(atlas_, Vector2{std::floor(foot.x + 0.5f), std::floor(foot.y + 0.5f)}, Vector2{cellH * pass.cellPixels.x / pass.cellPixels.y, cellH});
    };
    putSprite(ascii_, feet, ascii_.forcedDepth);
    ascii_.backgroundScale = 0.16f;
    ascii_.forcedDepth = -1.0f;
    // Bêtes : même taille de cases, chacune à la profondeur de ses sabots.
    for (size_t k = 0; k < animalsShown_.size(); ++k) {
        const world::Horse& h = animalAt(animalsShown_[k]);
        const Vector3 hf = horseFeet(h);
        putSprite(*animalPasses_[k], hf, bodyDepth(hf, h.heading, kFourLegs * lengthOf(animalsShown_[k])));
    }
    // Squelettes : même taille de cases, à la profondeur de leurs pieds.
    // Couché : à celle du bout du corps le plus proche de la caméra (sinon
    // l'herbe devant ses pieds recouvre le reste du corps).
    for (size_t k = 0; k < enemiesShown_.size(); ++k) {
        const world::Enemy& e = enemies_.enemies()[static_cast<size_t>(enemiesShown_[k])];
        const Vector3 ef{e.x, island_->heightAt(e.x, e.z), e.z};
        const float half = world::isBeast(e.kind) ? kFourLegs * beastModels_[static_cast<size_t>(e.kind) - world::kHumanoidKinds].length() : 0.0f;
        putSprite(*enemyPasses_[k], ef, bodyDepth(ef, e.heading, e.alive() ? half : kLying));
    }
    // Habitants : à la profondeur de leurs pieds.
    for (size_t k = 0; k < villagersShown_.size(); ++k) {
        const world::Villager& v = villagers_.all()[static_cast<size_t>(villagersShown_[k])];
        const Vector3 vf = footing(v.x, v.z);
        putSprite(*villagerPasses_[k], vf, bodyDepth(vf, v.heading, 0.0f));
    }
    // Marchands : à la profondeur de leurs pieds.
    for (size_t k = 0; k < merchantsShown_.size(); ++k) {
        const world::Merchant& m = merchants_.all()[static_cast<size_t>(merchantsShown_[k])];
        const Vector3 mf = footing(m.x, m.z);
        putSprite(*merchantPasses_[k], mf, bodyDepth(mf, m.heading, 0.0f));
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
