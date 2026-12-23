#include "render/materials.h"

#include "core/ini_file.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace render {

namespace {

Color readColor(const core::IniFile& ini, const std::string& section, const std::string& key, Color fallback) {
    float v[3];
    if (ini.numbers(section, key, v, 3) < 3) return fallback;
    auto channel = [](float c) { return static_cast<unsigned char>(std::clamp(std::lround(c), 0L, 255L)); };
    return Color{channel(v[0]), channel(v[1]), channel(v[2]), 255};
}

void readPair(const core::IniFile& ini, const std::string& section, const std::string& key, float& a, float& b) {
    float v[2];
    if (ini.numbers(section, key, v, 2) == 2) {
        a = v[0];
        b = v[1];
    }
}

Vector3 readVector(const core::IniFile& ini, const std::string& section, const std::string& key, Vector3 fallback) {
    float v[3];
    if (ini.numbers(section, key, v, 3) < 3) return fallback;
    return Vector3{std::max(v[0], 0.0f), std::max(v[1], 0.0f), std::max(v[2], 0.0f)};
}

// Liste de couleurs « r g b  r g b ... » (12 au plus).
std::vector<Color> readColors(const core::IniFile& ini, const std::string& section, const std::string& key) {
    std::vector<Color> out;
    float v[36];
    const int n = ini.numbers(section, key, v, 36);
    auto channel = [](float c) { return static_cast<unsigned char>(std::clamp(c, 0.0f, 255.0f)); };
    for (int i = 0; i + 2 < n; i += 3) out.push_back(Color{channel(v[i]), channel(v[i + 1]), channel(v[i + 2]), 255});
    return out;
}

bool isNumber(const std::string& word) {
    return !word.empty() && std::all_of(word.begin(), word.end(), [](char c) { return c >= '0' && c <= '9'; });
}

void readRecipe(const core::IniFile& ini, const std::string& s, GroundRecipe& r) {
    r.symbols = ini.text(s, "symbols", r.symbols);
    r.dark = readColor(ini, s, "dark", r.dark);
    r.light = readColor(ini, s, "light", r.light);
    r.spacing = std::max(ini.number(s, "spacing", r.spacing), 0.01f);   // garde-fou : pas trop fin
    r.density = ini.number(s, "density", r.density);
    readPair(ini, s, "size", r.sizeMin, r.sizeMax);
    r.jitter = ini.number(s, "jitter", r.jitter);
    r.yawRange = ini.number(s, "yaw", r.yawRange);
    r.colorScale = ini.number(s, "patches", r.colorScale);
    r.layer = ini.number(s, "layer", r.layer);
    readPair(ini, s, "flow", r.flowScale, r.flowStrength);
    r.upright = ini.flag(s, "upright", r.upright);
    r.flex = ini.number(s, "flex", r.flex);
    r.minNormalY = ini.number(s, "min_normal_y", r.minNormalY);
    r.patchThreshold = ini.number(s, "patch_threshold", r.patchThreshold);
}

}  // namespace

MaterialLibrary defaultMaterials() {
    MaterialLibrary m;

    m.sand.symbols = ".·:∙";
    m.sand.dark = {64, 58, 46, 255};
    m.sand.light = {176, 164, 124, 255};
    m.sand.spacing = 0.06f;
    m.sand.density = 0.8f;
    m.sand.sizeMin = 0.09f;
    m.sand.sizeMax = 0.13f;
    m.sand.colorScale = 0.45f;
    m.sand.layer = 0.002f;

    m.grass.symbols = ".,'`|/\\|";
    m.grass.dark = {8, 24, 19, 255};
    m.grass.light = {58, 118, 68, 255};
    m.grass.spacing = 0.05f;
    m.grass.density = 0.95f;
    m.grass.sizeMin = 0.11f;
    m.grass.sizeMax = 0.15f;
    m.grass.yawRange = 12.0f;
    m.grass.colorScale = 0.22f;
    m.grass.layer = 0.004f;
    m.grass.flowScale = 0.15f;
    m.grass.flowStrength = 1.0f;
    m.grass.flex = 0.35f;

    m.blades.symbols = "`',(|)/|\\|";
    m.blades.dark = {12, 40, 28, 255};
    m.blades.light = {88, 158, 92, 255};
    m.blades.spacing = 0.066f;
    m.blades.density = 0.65f;
    m.blades.sizeMin = 0.19f;
    m.blades.sizeMax = 0.31f;
    m.blades.jitter = 1.0f;
    m.blades.yawRange = 35.0f;
    m.blades.colorScale = 0.22f;
    m.blades.upright = true;
    m.blades.flex = 1.0f;

    m.snow.symbols = ".·˙'˚∙:*";
    m.snow.dark = {110, 118, 140, 255};
    m.snow.light = {226, 232, 244, 255};
    m.snow.spacing = 0.06f;
    m.snow.density = 0.8f;
    m.snow.sizeMin = 0.09f;
    m.snow.sizeMax = 0.13f;
    m.snow.colorScale = 0.3f;
    m.snow.layer = 0.002f;

    m.moss.symbols = ".,'`\"|";
    m.moss.dark = {20, 46, 30, 255};
    m.moss.light = {96, 150, 84, 255};
    m.moss.spacing = 0.045f;
    m.moss.density = 0.9f;
    m.moss.sizeMin = 0.08f;
    m.moss.sizeMax = 0.14f;
    m.moss.jitter = 1.0f;
    m.moss.yawRange = 40.0f;
    m.moss.colorScale = 0.8f;
    m.moss.upright = true;
    m.moss.flex = 1.0f;
    m.moss.minNormalY = 0.6f;
    m.moss.patchThreshold = 0.45f;

    m.stone.ramp = " .,:;-=+*ox%$&8Q#@";
    return m;
}

bool loadMaterials(const std::string& path, MaterialLibrary& out) {
    out = defaultMaterials();
    core::IniFile ini;
    if (!ini.load(path)) return false;

    // Bâtiments de métier des villes : towns.ini, à côté de materials.ini.
    core::IniFile towns;
    const size_t slash = path.find_last_of("/\\");
    if (towns.load((slash == std::string::npos ? std::string{} : path.substr(0, slash + 1)) + "towns.ini")) {
        const char* const sections[4] = {"hamlet", "town", "city", "fort"};
        for (int i = 0; i < 4; ++i) {
            world::PropSettings::TownBuildings& b = out.props.townBuildings[i];
            auto count = [&](const char* key, int& v) { v = std::clamp(static_cast<int>(towns.number(sections[i], key, static_cast<float>(v))), 0, 12); };
            count("inns", b.inns);
            count("forges", b.forges);
            count("chapels", b.chapels);
            count("stables", b.stables);
            count("stalls", b.stalls);
            auto people = [&](const char* key, int& v) { v = std::clamp(static_cast<int>(towns.number(sections[i], key, static_cast<float>(v))), 0, 40); };
            people("folk_min", b.folkMin);
            people("folk_max", b.folkMax);
            people("guards", b.guards);
            b.folkMax = std::max(b.folkMax, b.folkMin);
        }
    }

    readRecipe(ini, "sand", out.sand);
    readRecipe(ini, "grass", out.grass);
    readRecipe(ini, "blades", out.blades);
    readRecipe(ini, "snow", out.snow);
    readRecipe(ini, "moss", out.moss);

    StoneStyle& st = out.stone;
    st.ramp = ini.text("stone", "symbols", st.ramp);
    st.dark = readColor(ini, "stone", "dark", st.dark);
    st.light = readColor(ini, "stone", "light", st.light);
    st.background = readColor(ini, "stone", "background", st.background);
    readPair(ini, "stone", "cell", st.cellSize.x, st.cellSize.y);
    st.cellSize.x = std::max(st.cellSize.x, 0.01f);
    st.cellSize.y = std::max(st.cellSize.y, 0.01f);
    st.exposure = ini.number("stone", "exposure", st.exposure);
    st.textExposure = ini.number("stone", "text_exposure", st.textExposure);
    st.textRamp = ini.text("stone", "text_symbols", st.textRamp);
    readPair(ini, "stone", "text_cell", st.textCell.x, st.textCell.y);
    st.textCell.x = std::max(st.textCell.x, 0.02f);
    st.textCell.y = std::max(st.textCell.y, 0.02f);
    st.textBold = std::clamp(ini.number("stone", "text_bold", st.textBold), 0.0f, 0.3f);
    st.textDark = readColor(ini, "stone", "text_dark", st.textDark);
    st.textBackground = std::clamp(ini.number("stone", "text_background", st.textBackground), 0.0f, 1.0f);
    readPair(ini, "stone", "text_glyph_box", st.textGlyphBox.x, st.textGlyphBox.y);
    st.textGlyphBox.x = std::clamp(st.textGlyphBox.x, 0.3f, 1.0f);
    st.textGlyphBox.y = std::clamp(st.textGlyphBox.y, 0.3f, 1.0f);
    st.rockTint = readColor(ini, "stone", "rock_tint", st.rockTint);
    st.columnTint = readColor(ini, "stone", "column_tint", st.columnTint);
    st.mossTint = readColor(ini, "stone", "moss_tint", st.mossTint);

    WaterStyle& wa = out.water;
    readPair(ini, "water", "cell", wa.cellSize.x, wa.cellSize.y);
    wa.cellSize.x = std::max(wa.cellSize.x, 0.02f);
    wa.cellSize.y = std::max(wa.cellSize.y, 0.02f);
    wa.cellPixels = std::max(ini.number("water", "cell_pixels", wa.cellPixels), 2.0f);
    wa.exposure = ini.number("water", "exposure", wa.exposure);
    wa.waveStrength = ini.number("water", "wave_strength", wa.waveStrength);
    wa.reflection = ini.number("water", "reflection", wa.reflection);
    wa.wadeDistance = std::max(ini.number("water", "wade_distance", wa.wadeDistance), 0.0f);
    wa.sinkMax = ini.number("water", "sink_max", wa.sinkMax);
    wa.ringSpeed = ini.number("water", "ring_speed", wa.ringSpeed);
    wa.ringLife = std::max(ini.number("water", "ring_life", wa.ringLife), 0.1f);
    readPair(ini, "water", "ring_interval", wa.ringIntervalMoving, wa.ringIntervalIdle);
    wa.ringStrength = ini.number("water", "ring_strength", wa.ringStrength);
    wa.ringWavelength = std::max(ini.number("water", "ring_wavelength", wa.ringWavelength), 0.05f);
    wa.ringWidth = std::max(ini.number("water", "ring_width", wa.ringWidth), 0.05f);
    wa.ringBrightness = ini.number("water", "ring_brightness", wa.ringBrightness);
    wa.splashStrength = ini.number("water", "splash_strength", wa.splashStrength);
    wa.ringSymbols = ini.text("water", "ring_symbols", wa.ringSymbols);

    LightStyle& li = out.light;
    float v3[3];
    if (ini.numbers("light", "moon_direction", v3, 3) == 3) li.moonDirection = Vector3{v3[0], v3[1], v3[2]};
    li.moonColor = readColor(ini, "light", "moon_color", li.moonColor);
    li.moonIntensity = ini.number("light", "moon_intensity", li.moonIntensity);
    li.ambient = readColor(ini, "light", "ambient", li.ambient);
    li.fogColor = readColor(ini, "light", "fog_color", li.fogColor);
    li.fogDensity = std::max(ini.number("light", "fog_density", li.fogDensity), 0.0f);
    li.fogHeight = ini.number("light", "fog_height", li.fogHeight);
    li.shadowStrength = ini.number("light", "shadow_strength", li.shadowStrength);
    li.shadowLength = std::max(ini.number("light", "shadow_length", li.shadowLength), 0.0f);

    DuskStyle& du = out.dusk;
    du.dayMinutes = std::max(ini.number("dusk", "day_minutes", du.dayMinutes), 0.1f);
    du.startHour = ini.number("dusk", "start_hour", du.startHour);
    readPair(ini, "dusk", "hours", du.from, du.to);
    du.fade = std::max(ini.number("dusk", "fade", du.fade), 0.01f);
    if (ini.numbers("dusk", "direction", v3, 3) == 3) du.direction = Vector3{v3[0], v3[1], v3[2]};
    du.color = readColor(ini, "dusk", "color", du.color);
    du.intensity = ini.number("dusk", "intensity", du.intensity);
    du.ambient = readColor(ini, "dusk", "ambient", du.ambient);
    du.fogColor = readColor(ini, "dusk", "fog_color", du.fogColor);
    du.shadowLength = std::max(ini.number("dusk", "shadow_length", du.shadowLength), 0.0f);
    du.band = std::clamp(ini.number("dusk", "band", du.band), 0.0f, 1.0f);
    du.bandHeight = std::clamp(ini.number("dusk", "band_height", du.bandHeight), 0.0f, 1.0f);

    DawnStyle& da = out.dawn;
    da.rise = std::max(ini.number("dawn", "rise", da.rise), 0.1f);
    readPair(ini, "dawn", "hours", da.from, da.to);
    da.fade = std::max(ini.number("dawn", "fade", da.fade), 0.01f);
    da.color = readColor(ini, "dawn", "color", da.color);
    da.colorLow = readColor(ini, "dawn", "color_low", da.colorLow);
    da.intensity = ini.number("dawn", "intensity", da.intensity);
    da.ambient = readColor(ini, "dawn", "ambient", da.ambient);
    da.fogColor = readColor(ini, "dawn", "fog_color", da.fogColor);
    da.fogDensity = std::max(ini.number("dawn", "fog_density", da.fogDensity), 0.0f);
    da.shadowLength = std::max(ini.number("dawn", "shadow_length", da.shadowLength), 0.0f);

    // Endurance ([stamina]) : coût par seconde de la course et du galop.
    out.stamina.run = std::clamp(ini.number("stamina", "run", out.stamina.run), 0.0f, 100.0f);
    out.stamina.gallop = std::clamp(ini.number("stamina", "gallop", out.stamina.gallop), 0.0f, 100.0f);
    out.combat.dodge = std::clamp(ini.number("combat", "dodge", out.combat.dodge), 0.0f, 100.0f);
    out.combat.block = std::clamp(ini.number("combat", "block", out.combat.block), 0.0f, 100.0f);
    out.combat.bellMana = std::clamp(ini.number("combat", "bell_mana", out.combat.bellMana), 0.0f, 100.0f);
    out.combat.bellRange = std::clamp(ini.number("combat", "bell_range", out.combat.bellRange), 1.0f, 30.0f);

    BellStyle& be = out.bells;
    be.chapelRange = std::max(ini.number("bells", "chapel_range", be.chapelRange), 0.0f);
    be.chapelHearing = std::max(ini.number("bells", "chapel_hearing", be.chapelHearing), 1.0f);
    be.great = ini.text("bells", "great", be.great);
    be.greatRange = std::max(ini.number("bells", "great_range", be.greatRange), 0.0f);
    be.greatHearing = std::max(ini.number("bells", "great_hearing", be.greatHearing), 1.0f);
    be.tolls = std::clamp(static_cast<int>(ini.number("bells", "tolls", static_cast<float>(be.tolls))), 0, 40);
    be.tollInterval = std::max(ini.number("bells", "toll_interval", be.tollInterval), 0.2f);
    be.restless = std::clamp(ini.number("bells", "restless", be.restless), 1.0f, 5.0f);

    FireStyle& fi = out.fire;
    fi.brazierColor = readColor(ini, "fire", "brazier_color", fi.brazierColor);
    fi.brazierIntensity = ini.number("fire", "brazier_intensity", fi.brazierIntensity);
    fi.brazierRadius = std::max(ini.number("fire", "brazier_radius", fi.brazierRadius), 0.5f);
    fi.candles = static_cast<int>(ini.number("fire", "candles", static_cast<float>(fi.candles)));
    fi.candleColor = readColor(ini, "fire", "candle_color", fi.candleColor);
    fi.candleIntensity = ini.number("fire", "candle_intensity", fi.candleIntensity);
    fi.candleRadius = std::max(ini.number("fire", "candle_radius", fi.candleRadius), 0.5f);
    fi.flicker = ini.number("fire", "flicker", fi.flicker);
    fi.lanternColor = readColor(ini, "fire", "lantern_color", fi.lanternColor);
    fi.lanternIntensity = ini.number("fire", "lantern_intensity", fi.lanternIntensity);
    fi.lanternRadius = std::max(ini.number("fire", "lantern_radius", fi.lanternRadius), 0.5f);
    fi.haloSize = ini.number("fire", "halo_size", fi.haloSize);
    fi.haloStrength = ini.number("fire", "halo_strength", fi.haloStrength);
    fi.flameSymbols = ini.text("fire", "flame_symbols", fi.flameSymbols);
    fi.emberSymbols = ini.text("fire", "ember_symbols", fi.emberSymbols);
    fi.windowColor = readColor(ini, "fire", "window_color", fi.windowColor);
    fi.windowIntensity = std::max(ini.number("fire", "window_intensity", fi.windowIntensity), 0.0f);
    fi.lampColor = readColor(ini, "fire", "lamp_color", fi.lampColor);
    fi.lampIntensity = std::max(ini.number("fire", "lamp_intensity", fi.lampIntensity), 0.0f);
    out.props.lampTown = std::max(ini.number("fire", "lamp_town", out.props.lampTown), 0.0f);
    out.props.lampRoad = std::max(ini.number("fire", "lamp_road", out.props.lampRoad), 0.0f);
    out.props.lampTrail = std::max(ini.number("fire", "lamp_trail", out.props.lampTrail), 0.0f);
    out.props.lampRegions = std::clamp(ini.number("fire", "lamp_regions", out.props.lampRegions), 0.0f, 1.0f);

    RainStyle& ra = out.rain;
    ra.enabled = ini.flag("rain", "enabled", ra.enabled);
    ra.drops = std::clamp(static_cast<int>(ini.number("rain", "drops", static_cast<float>(ra.drops))), 0, 200000);
    ra.speed = ini.number("rain", "speed", ra.speed);
    readPair(ini, "rain", "size", ra.sizeMin, ra.sizeMax);
    readPair(ini, "rain", "area", ra.areaWidth, ra.areaHeight);
    ra.color = readColor(ini, "rain", "color", ra.color);
    ra.wind = ini.number("rain", "wind", ra.wind);
    ra.splash = ini.number("rain", "splash", ra.splash);
    ra.symbols = ini.text("rain", "symbols", ra.symbols);
    ra.splashSymbols = ini.text("rain", "splash_symbols", ra.splashSymbols);
    ra.splashes = std::clamp(static_cast<int>(ini.number("rain", "splashes", static_cast<float>(ra.splashes))), 0, 50000);
    ra.stretch2d = std::max(ini.number("rain", "stretch_2d", ra.stretch2d), 0.1f);

    world::WeatherSettings& we = out.weather;
    we.enabled = ini.flag("weather", "enabled", we.enabled);
    we.seed = static_cast<unsigned int>(ini.number("weather", "seed", static_cast<float>(we.seed)));
    we.transition = ini.number("weather", "transition", we.transition);
    ini.numbers("weather", "weights", we.weights.data(), world::kWeatherKinds);

    world::PropSettings& w = out.props;
    w.seed = static_cast<unsigned int>(ini.number("world", "seed", static_cast<float>(w.seed)));
    w.rockDensity = ini.number("world", "rock_density", w.rockDensity);
    out.islandRadius = std::clamp(ini.number("world", "island_radius", out.islandRadius), 8.0f, 2000.0f);
    readPair(ini, "world", "rock_size", w.rockSizeMin, w.rockSizeMax);
    w.columns = static_cast<int>(ini.number("world", "columns", static_cast<float>(w.columns)));
    readPair(ini, "world", "column_height", w.columnHeightMin, w.columnHeightMax);
    w.columnRadius = ini.number("world", "column_radius", w.columnRadius);
    w.ringRadius = ini.number("world", "ring_radius", w.ringRadius);
    w.brokenChance = ini.number("world", "broken_chance", w.brokenChance);
    w.modelRockDensity = ini.number("world", "model_rock_density", w.modelRockDensity);
    readPair(ini, "world", "model_rock_scale", w.modelScaleMin, w.modelScaleMax);
    w.forestRocks = std::clamp(ini.number("world", "forest_rocks", w.forestRocks), 0.0f, 1.0f);

    // Relief.
    TerrainStyle& te = out.terrain;
    world::HillSettings& h = te.hill;
    h.enabled = ini.flag("terrain", "hill", h.enabled);
    readPair(ini, "terrain", "hill_offset", h.offsetX, h.offsetZ);
    h.radius = std::max(ini.number("terrain", "hill_radius", h.radius), 0.0f);
    h.height = std::max(ini.number("terrain", "hill_height", h.height), 0.0f);
    h.rampDirection = ini.number("terrain", "ramp_direction", h.rampDirection);
    h.rampSpread = std::clamp(ini.number("terrain", "ramp_spread", h.rampSpread), 5.0f, 180.0f);
    h.rampLength = std::max(ini.number("terrain", "ramp_length", h.rampLength), 1.0f);
    h.cliffWidth = std::max(ini.number("terrain", "cliff_width", h.cliffWidth), 0.1f);
    h.roughness = std::clamp(ini.number("terrain", "roughness", h.roughness), 0.0f, 0.5f);
    te.cliffSlope = std::max(ini.number("terrain", "cliff_slope", te.cliffSlope), world::kMaxWalkSlope);
    te.cliffTint = readColor(ini, "terrain", "cliff_tint", te.cliffTint);

    // Carte importée.
    MapStyle& ma = out.map;
    ma.enabled = ini.flag("map", "enabled", ma.enabled);
    ma.folder = ini.text("map", "folder", ma.folder);
    ma.spawn = ini.text("map", "spawn", ma.spawn);
    ma.settings.verticalScale = std::max(ini.number("map", "vertical_scale", ma.settings.verticalScale), 0.0f);
    ma.settings.heightCurve = std::clamp(ini.number("map", "height_curve", ma.settings.heightCurve), 0.2f, 5.0f);
    ma.settings.detail = std::max(ini.number("map", "detail", ma.settings.detail), 0.0f);
    ma.settings.beach = std::max(ini.number("map", "beach", ma.settings.beach), 0.0f);
    ma.settings.lakeShore = std::max(ini.number("map", "lake_shore", ma.settings.lakeShore), 0.0f);
    ma.settings.lakeBeach = std::clamp(ini.number("map", "lake_beach", ma.settings.lakeBeach), 0.0f, 2.0f);
    ma.settings.shoreNoise = std::clamp(ini.number("map", "shore_noise", ma.settings.shoreNoise), 0.0f, 40.0f);
    ma.revealRadius = std::clamp(ini.number("map", "reveal_radius", ma.revealRadius), 10.0f, 2000.0f);
    ma.mapDarkness = std::clamp(ini.number("map", "darkness", ma.mapDarkness), 0.0f, 1.0f);
    ma.roads.roadWidth = std::max(ini.number("roads", "road_width", ma.roads.roadWidth), 0.0f);
    ma.roads.trailWidth = std::max(ini.number("roads", "trail_width", ma.roads.trailWidth), 0.0f);
    ma.roads.wiggle = std::clamp(ini.number("roads", "wiggle", ma.roads.wiggle), 0.0f, 30.0f);
    world::RiverSettings& ri = ma.rivers;
    ri.enabled = ini.flag("rivers", "enabled", ri.enabled);
    readPair(ini, "rivers", "source_width", ri.sourceMin, ri.sourceScale);
    readPair(ini, "rivers", "mouth_width", ri.mouthMin, ri.mouthScale);
    ri.widthMax = std::clamp(ini.number("rivers", "width_max", ri.widthMax), 1.0f, 60.0f);
    ri.meander = std::clamp(ini.number("rivers", "meander", ri.meander), 0.0f, 60.0f);
    ri.bank = std::clamp(ini.number("rivers", "bank", ri.bank), 0.5f, 40.0f);
    ri.drop = std::clamp(ini.number("rivers", "drop", ri.drop), 0.0f, 5.0f);
    ri.flow = std::clamp(ini.number("rivers", "flow", ri.flow), 0.0f, 5.0f);
    auto placeKind = [&](const char* key, MapStyle::PlaceKind& k) {
        float v[4];
        const int n = ini.numbers("places", key, v, 4);
        if (n >= 3) {
            k = MapStyle::PlaceKind{std::max(v[0], 1.0f), std::max(v[1], 0.0f), std::max(v[2], 0.0f),
                                    n >= 4 ? std::clamp(static_cast<int>(v[3]), 0, 120) : 0};
        }
    };
    ma.houseStyle = ini.text("places", "house_style", "glyphs") == "text" ? MapStyle::HouseStyle::Text
                                                                           : MapStyle::HouseStyle::Glyphs;
    placeKind("hamlet", ma.tiers[0]);
    placeKind("town", ma.tiers[1]);
    placeKind("city", ma.tiers[2]);
    placeKind("fort", ma.fort);
    placeKind("other", ma.other);
    placeKind("hall", ma.hall);
    placeKind("lighthouse", ma.lighthouse);
    placeKind("ruin", ma.ruin);
    placeKind("graves", ma.graves);
    placeKind("necropolis", ma.necropolis);
    placeKind("camp", ma.camp);
    placeKind("mine", ma.mine);
    placeKind("cave", ma.cave);
    placeKind("statue", ma.statue);
    world::TownSettings& to = ma.towns;
    readPair(ini, "towns", "population", to.populationTown, to.populationCity);
    to.spacing = std::clamp(ini.number("towns", "spacing", to.spacing), 0.1f, 1.0f);
    {
        float v[3];
        if (ini.numbers("towns", "main_streets", v, 3) == 3) {
            for (int i = 0; i < 3; ++i) to.mainStreets[i] = std::clamp(static_cast<int>(v[i]), 0, 8);
        }
        if (ini.numbers("towns", "lanes", v, 3) == 3) {
            to.laneEvery = std::max(v[0], 6.0f);
            to.laneMin = std::max(v[1], 4.0f);
            to.laneMax = std::max(v[2], to.laneMin);
        }
    }
    to.pavedCapitals = ini.flag("towns", "paved_capitals", to.pavedCapitals);
    to.walls = ini.flag("towns", "walls", to.walls);
    to.piers = ini.flag("towns", "piers", to.piers);
    to.roadTravelers = std::clamp(ini.number("towns", "road_travelers", to.roadTravelers), 0.0f, 10.0f);
    to.roadPedlars = std::clamp(ini.number("towns", "road_pedlars", to.roadPedlars), 0.0f, 1.0f);

    // Sentiers : tracé (monde) et terre battue (rendu).
    PathStyle& pa = out.path;
    pa.paths.enabled = ini.flag("paths", "enabled", pa.paths.enabled);
    pa.paths.scale = std::max(ini.number("paths", "scale", pa.paths.scale), 0.001f);
    pa.paths.width = std::max(ini.number("paths", "width", pa.paths.width), 0.0f);
    readRecipe(ini, "paths", pa.ground);
    readRecipe(ini, "paving", pa.paving);

    // Bois mort.
    WoodStyle& wo = out.wood;
    w.woodDensity = std::max(ini.number("wood", "density", w.woodDensity), 0.0f);
    w.loneWoodDensity = std::max(ini.number("wood", "lone_density", w.loneWoodDensity), 0.0f);
    wo.barkSymbols = ini.text("wood", "bark_symbols", wo.barkSymbols);
    wo.ringSymbols = ini.text("wood", "ring_symbols", wo.ringSymbols);
    wo.logSymbols = ini.text("wood", "log_symbols", wo.logSymbols);
    wo.dark = readColor(ini, "wood", "dark", wo.dark);
    wo.light = readColor(ini, "wood", "light", wo.light);
    wo.glyphSize = std::max(ini.number("wood", "size", wo.glyphSize), 0.04f);

    // Décor : [decor] types = liste de noms, une section par nom.
    out.decor.clear();
    {
        std::string list = ini.text("decor", "types", "");
        size_t start = 0;
        while (start < list.size()) {
            size_t end = list.find(' ', start);
            if (end == std::string::npos) end = list.size();
            const std::string name = list.substr(start, end - start);
            start = end + 1;
            if (name.empty()) continue;
            DecorRecipe d;
            d.name = name;
            const std::string shape = ini.text(name, "shape", "tuft");
            d.shape = shape == "dome" ? DecorRecipe::Shape::Dome
                      : shape == "fan" ? DecorRecipe::Shape::Fan
                      : shape == "flat" ? DecorRecipe::Shape::Flat
                                        : DecorRecipe::Shape::Tuft;
            const std::string habitat = " " + ini.text(name, "habitat", "grass") + " ";
            d.onGrass = habitat.find(" grass ") != std::string::npos;
            d.onSand = habitat.find(" sand ") != std::string::npos;
            d.onShore = habitat.find(" shore ") != std::string::npos;
            d.inForest = habitat.find(" forest ") != std::string::npos;
            d.inMeadow = habitat.find(" meadow ") != std::string::npos;
            d.onPath = habitat.find(" path ") != std::string::npos;
            for (const std::string& word : core::splitWords(habitat)) {
                if (isNumber(word)) d.habitatBiomes.push_back(std::stoi(word));
            }
            // « test » = l'île de test (pas de carte, biome -1).
            for (const std::string& word : core::splitWords(ini.text(name, "biomes", ""))) {
                if (isNumber(word)) d.onlyBiomes.push_back(std::stoi(word));
                else if (word == "test") d.onlyBiomes.push_back(-1);
            }
            d.density = std::max(ini.number(name, "density", d.density), 0.0f);
            d.patches = std::max(ini.number(name, "patches", d.patches), 0.001f);
            d.patchThreshold = std::clamp(ini.number(name, "patch_threshold", d.patchThreshold), 0.0f, 0.95f);
            readPair(ini, name, "radius", d.radiusMin, d.radiusMax);
            float counts[2] = {static_cast<float>(d.countMin), static_cast<float>(d.countMax)};
            readPair(ini, name, "count", counts[0], counts[1]);
            d.countMin = std::max(static_cast<int>(counts[0]), 1);
            d.countMax = std::max(static_cast<int>(counts[1]), d.countMin);
            readPair(ini, name, "size", d.sizeMin, d.sizeMax);
            d.height = std::max(ini.number(name, "height", d.height), 0.0f);
            d.symbols = ini.text(name, "symbols", ".");
            d.dark = readColor(ini, name, "dark", d.dark);
            d.light = readColor(ini, name, "light", d.light);
            d.flex = std::clamp(ini.number(name, "flex", d.flex), 0.0f, 1.0f);
            d.accentSymbols = ini.text(name, "accent_symbols", "");
            d.accentColors = readColors(ini, name, "accent_colors");
            d.maxLod = std::clamp(static_cast<int>(ini.number(name, "lod", static_cast<float>(d.maxLod))), 0, 2);
            out.decor.push_back(d);
        }
    }

    // Arbres : placement (monde) et recette (rendu).
    w.treeDensity = std::max(ini.number("trees", "density", w.treeDensity), 0.0f);
    w.loneTreeDensity = std::max(ini.number("trees", "lone_density", w.loneTreeDensity), 0.0f);
    w.forestCover = std::clamp(ini.number("trees", "forest_cover", w.forestCover), 0.0f, 1.0f);
    w.forestScale = std::max(ini.number("trees", "forest_scale", w.forestScale), 0.001f);
    out.treeSway = ini.number("trees", "sway", out.treeSway);
    out.treeTextRamp = ini.text("trees", "text_symbols", out.treeTextRamp);
    out.treeNeedleRamps = ini.text("trees", "needle_symbols", out.treeNeedleRamps);
    out.treeTextBackground = std::clamp(ini.number("trees", "text_background", out.treeTextBackground), 0.0f, 1.0f);

    // Barques ([boats]) : placement sur les rives, conduite.
    world::BoatSettings& bo = out.boats;
    bo.shoreSpacing = std::max(ini.number("boats", "shore_spacing", bo.shoreSpacing), 20.0f);
    bo.portFactor = std::max(ini.number("boats", "port_factor", bo.portFactor), 0.0f);
    bo.portRadius = std::max(ini.number("boats", "port_radius", bo.portRadius), 0.0f);
    bo.minSpacing = std::max(ini.number("boats", "min_spacing", bo.minSpacing), 5.0f);
    bo.speed = std::clamp(ini.number("boats", "speed", bo.speed), 0.5f, 10.0f);
    bo.fastSpeed = std::clamp(ini.number("boats", "fast_speed", bo.fastSpeed), bo.speed, 12.0f);
    bo.turnRate = std::clamp(ini.number("boats", "turn_rate", bo.turnRate), 0.1f, 4.0f);
    bo.ferryBase = std::max(ini.number("boats", "ferry_base", bo.ferryBase), 0.0f);
    bo.ferryPerKm = std::max(ini.number("boats", "ferry_per_km", bo.ferryPerKm), 0.0f);

    // Chevaux ([horses]), autres bêtes paisibles ([animal.<nom>]) : troupeaux, allures, fuite.
    const auto readHerds = [&ini](const std::string& s, world::HorseSettings& ho) {
        ho.herdsPerKm2 = std::clamp(ini.number(s, "herds_per_km2", ho.herdsPerKm2), 0.0f, 20.0f);
        ho.clearingHerds = std::clamp(ini.number(s, "clearing_herds", ho.clearingHerds), 0.0f, 1.0f);
        ho.herdMin = std::clamp(static_cast<int>(ini.number(s, "herd_min", static_cast<float>(ho.herdMin))), 1, 20);
        ho.herdMax = std::clamp(static_cast<int>(ini.number(s, "herd_max", static_cast<float>(ho.herdMax))), ho.herdMin, 30);
        ho.walkSpeed = std::clamp(ini.number(s, "walk_speed", ho.walkSpeed), 0.3f, 5.0f);
        ho.trotSpeed = std::max(std::clamp(ini.number(s, "trot_speed", ho.trotSpeed), 0.3f, 10.0f), ho.walkSpeed);
        ho.gallopSpeed = std::clamp(ini.number(s, "gallop_speed", ho.gallopSpeed), ho.walkSpeed, 20.0f);
        ho.fleeDistance = std::clamp(ini.number(s, "flee_distance", ho.fleeDistance), 0.0f, 60.0f);
        ho.startleDistance = std::clamp(ini.number(s, "startle_distance", ho.startleDistance), 0.0f, 20.0f);
        ho.length = std::clamp(ini.number(s, "length", ho.length), 0.3f, 4.0f);
        ho.clearing = std::clamp(ini.number(s, "clearing", ho.clearing), 0.0f, 60.0f);
        ho.farms = std::clamp(ini.number(s, "farms", ho.farms), 0.0f, 10.0f);
        ho.biomes.clear();
        for (const std::string& id : core::splitWords(ini.text(s, "biomes", ""))) ho.biomes.push_back(std::atoi(id.c_str()));
    };
    readHerds("horses", out.horses);
    out.animals.clear();
    for (const std::string& s : ini.sections("animal.")) {
        AnimalStyle a;
        a.name = s.substr(7);
        a.model = ini.text(s, "model", "");
        readHerds(s, a.herds);
        for (const char c : a.name) a.herds.salt = a.herds.salt * 31U + static_cast<unsigned char>(c);   // tirages propres à chaque sorte
        out.animals.push_back(a);
    }

    // Ennemis ([enemies]) : camps de squelettes, vue, retour au camp.
    world::EnemySettings& en = out.enemies;
    en.enabled = ini.flag("enemies", "enabled", en.enabled);
    en.campsPerKm2 = std::clamp(ini.number("enemies", "camps_per_km2", en.campsPerKm2), 0.0f, 10.0f);
    en.groupMin = std::clamp(static_cast<int>(ini.number("enemies", "group_min", static_cast<float>(en.groupMin))), 1, 10);
    en.groupMax = std::clamp(static_cast<int>(ini.number("enemies", "group_max", static_cast<float>(en.groupMax))), en.groupMin, 12);
    en.placeDistance = std::clamp(ini.number("enemies", "place_distance", en.placeDistance), 0.0f, 3000.0f);
    en.sightDistance = std::clamp(ini.number("enemies", "sight_distance", en.sightDistance), 1.0f, 60.0f);
    en.leashDistance = std::clamp(ini.number("enemies", "leash_distance", en.leashDistance), 5.0f, 200.0f);
    en.walkSpeed = std::clamp(ini.number("enemies", "walk_speed", en.walkSpeed), 0.3f, 5.0f);
    en.runSpeed = std::clamp(ini.number("enemies", "run_speed", en.runSpeed), en.walkSpeed, 10.0f);
    en.respawnTime = std::clamp(ini.number("enemies", "respawn_time", en.respawnTime), 10.0f, 7200.0f);
    en.selfLight = std::clamp(ini.number("enemies", "self_light", en.selfLight), 0.0f, 2.0f);
    en.undeadLight = std::clamp(ini.number("enemies", "undead_light", en.undeadLight), 0.0f, 2.0f);
    ini.numbers("enemies", "undead_eyes", en.undeadEyes, 3);
    en.undeadHunch = std::clamp(ini.number("enemies", "undead_hunch", en.undeadHunch), -10.0f, 45.0f);
    en.undeadSteps = std::clamp(static_cast<int>(ini.number("enemies", "undead_steps", static_cast<float>(en.undeadSteps))), 0, 30);
    en.cultPlaces = core::splitBars(ini.text("enemies", "cult_places", ""));
    ini.numbers("enemies", "cult_tint", en.cultTint, 3);
    en.cultLight = std::clamp(ini.number("enemies", "cult_light", en.cultLight), 0.0f, 2.0f);
    en.cultSize = std::clamp(static_cast<int>(ini.number("enemies", "cult_size", static_cast<float>(en.cultSize))), 1, 10);
    en.roadPatrols = std::clamp(ini.number("enemies", "road_patrols", en.roadPatrols), 0.0f, 5.0f);
    en.duskPatrols = std::clamp(ini.number("enemies", "dusk_patrols", en.duskPatrols), 0.0f, 5.0f);
    en.attackers = std::clamp(static_cast<int>(ini.number("enemies", "attackers", static_cast<float>(en.attackers))), 1, 12);
    en.beastsPerKm2 = std::clamp(ini.number("enemies", "beasts_per_km2", en.beastsPerKm2), 0.0f, 6.0f);
    en.patrolSize = std::clamp(static_cast<int>(ini.number("enemies", "patrol_size", static_cast<float>(en.patrolSize))), 1, 10);

    // Robes : [coat.<bête>.<nom>] ; couleurs des gens : [folk].
    out.coats.clear();
    for (const std::string& s : ini.sections("coat.")) {
        const size_t dot = s.find('.', 5);
        if (dot == std::string::npos) continue;
        Coat c;
        c.share = std::max(ini.number(s, "share", c.share), 0.0f);
        for (const std::string& id : core::splitWords(ini.text(s, "biomes", ""))) c.biomes.push_back(std::atoi(id.c_str()));
        c.body = readColor(ini, s, "body", c.body);
        c.belly = readColor(ini, s, "belly", c.belly);
        c.mane = readColor(ini, s, "mane", c.mane);
        c.muzzle = readColor(ini, s, "muzzle", c.muzzle);
        c.hooves = readColor(ini, s, "hooves", c.hooves);
        c.legs = readColor(ini, s, "legs", c.legs);
        c.legsTop = c.legs.a != 0 ? std::clamp(ini.number(s, "legs_top", 0.0f), 0.0f, 3.0f) : 0.0f;
        c.spots = readColor(ini, s, "spots", c.spots);
        c.spotsShare = c.spots.a != 0 ? std::clamp(ini.number(s, "spots_share", 0.0f), 0.0f, 1.0f) : 0.0f;
        c.spotsSize = std::clamp(ini.number(s, "spots_size", c.spotsSize), 0.02f, 3.0f);
        c.horns = std::clamp(static_cast<int>(ini.number(s, "horns", static_cast<float>(c.horns))), 0, 2);
        c.size = std::clamp(ini.number(s, "size", c.size), 0.2f, 2.0f);
        out.coats[s.substr(5, dot - 5)].push_back(c);
    }
    out.folk = FolkStyle{readColors(ini, "folk", "skins"),    readColors(ini, "folk", "hairs"), readColors(ini, "folk", "cloths"), readColors(ini, "folk", "shirts"),
                         readColors(ini, "folk", "trousers"), readColors(ini, "folk", "furs"),  readColors(ini, "folk", "capes")};

    // Espèces : [trees] types = liste de noms, une section [tree.<nom>] par
    // espèce (rendu et placement, même ordre). Sans liste : une seule espèce,
    // lue dans [trees] (ancien format).
    out.trees.clear();
    w.species.clear();
    std::vector<std::string> types = core::splitWords(ini.text("trees", "types", ""));
    const bool legacy = types.empty();
    if (legacy) types.push_back("pine");
    for (const std::string& name : types) {
        const std::string s = legacy ? "trees" : "tree." + name;
        TreeStyle tr;
        tr.name = name;
        world::TreeSpecies sp;
        const std::string shape = ini.text(s, "shape", "cone");
        tr.shape = shape == "round"  ? TreeStyle::Shape::Round
                   : shape == "palm" ? TreeStyle::Shape::Palm
                   : shape == "bare" ? TreeStyle::Shape::Bare
                                     : TreeStyle::Shape::Cone;
        tr.needleSymbols = ini.text(s, "symbols", tr.needleSymbols);
        tr.trunkSymbols = ini.text(s, "trunk_symbols", tr.trunkSymbols);
        tr.dark = readColor(ini, s, "dark", tr.dark);
        tr.light = readColor(ini, s, "light", tr.light);
        tr.variants = readColors(ini, s, "variants");
        tr.trunk = readColor(ini, s, "trunk", tr.trunk);
        tr.glyphSize = std::max(ini.number(s, "size", tr.glyphSize), 0.05f);
        tr.spacing = std::max(ini.number(s, "spacing", tr.spacing), 0.05f);
        tr.crownStart = std::clamp(ini.number(s, "crown_start", tr.crownStart), 0.0f, 0.9f);
        tr.branches = std::clamp(static_cast<int>(ini.number(s, "branches", static_cast<float>(tr.branches))), 3, 14);
        tr.strands = std::clamp(ini.number(s, "strands", tr.strands), 0.0f, 1.0f);
        tr.fork = ini.flag(s, "fork", tr.fork);
        tr.fronds = std::clamp(static_cast<int>(ini.number(s, "fronds", static_cast<float>(tr.fronds))), 3, 16);
        readPair(ini, s, "height", sp.heightMin, sp.heightMax);
        sp.heightMin = std::max(sp.heightMin, 1.0f);
        sp.heightMax = std::max(sp.heightMax, sp.heightMin);
        sp.crown = std::clamp(ini.number(s, "crown", sp.crown), 0.05f, 1.0f);
        sp.trunk = std::clamp(ini.number(s, "trunk_scale", sp.trunk), 0.2f, 4.0f);
        out.trees.push_back(tr);
        w.species.push_back(sp);
    }

    // Biomes : [biome.N], N = numéro Azgaar (0 à 254). Biome sans section :
    // herbe, forêt de [trees] forest_cover, rien de changé au rendu.
    out.biomes.clear();
    BiomeStyle plain;
    plain.world.forest = w.forestCover;
    for (int id = 0; id < 255; ++id) {
        const std::string s = "biome." + std::to_string(id);
        if (!ini.hasSection(s)) continue;
        if (out.biomes.size() <= static_cast<size_t>(id)) out.biomes.resize(static_cast<size_t>(id) + 1, plain);
        BiomeStyle& b = out.biomes[static_cast<size_t>(id)];
        const std::string ground = ini.text(s, "ground", "grass");
        b.world.ground = ground == "sand" ? world::Ground::Sand : ground == "snow" ? world::Ground::Snow : world::Ground::Grass;
        b.world.forest = std::clamp(ini.number(s, "forest", b.world.forest), 0.0f, 1.0f);
        b.world.trees = std::max(ini.number(s, "trees", b.world.trees), 0.0f);
        b.world.rocks = std::max(ini.number(s, "rocks", b.world.rocks), 0.0f);
        b.world.lone = std::max(ini.number(s, "lone", b.world.lone), 0.0f);
        b.blades = std::clamp(ini.number(s, "blades", b.blades), 0.0f, 1.0f);
        b.grassTint = readVector(ini, s, "grass_tint", b.grassTint);
        b.sandTint = readVector(ini, s, "sand_tint", b.sandTint);
        b.treeTint = readVector(ini, s, "tree_tint", b.treeTint);
        // Espèces d'arbres : « nom poids nom poids ... ».
        const std::vector<std::string> list = core::splitWords(ini.text(s, "species", ""));
        for (size_t k = 0; k + 1 < list.size(); k += 2) {
            const auto it = std::find_if(out.trees.begin(), out.trees.end(),
                                         [&](const TreeStyle& t) { return t.name == list[k]; });
            if (it == out.trees.end()) {
                TraceLog(LOG_WARNING, "MATERIALS: [%s] unknown tree species '%s'", s.c_str(), list[k].c_str());
                continue;
            }
            b.world.species.push_back({static_cast<int>(it - out.trees.begin()), std::strtof(list[k + 1].c_str(), nullptr)});
        }
    }
    return true;
}

}  // namespace render
