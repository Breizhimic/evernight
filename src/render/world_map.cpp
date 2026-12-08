#include "render/world_map.h"

#include "world/rivers.h"
#include "world/roads.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace render {

namespace {

// Couleurs des biomes d'Azgaar : clé "biomes" de map.json, dans l'ordre des
// numéros ("color":"#rrggbb").
std::vector<Color> readBiomeColors(const std::string& path) {
    std::vector<Color> colors;
    std::ifstream in(path);
    if (!in) return colors;
    std::stringstream buffer;
    buffer << in.rdbuf();
    const std::string text = buffer.str();
    size_t at = text.find("\"biomes\":[");
    if (at == std::string::npos) return colors;
    const size_t end = text.find(']', at);
    while (true) {
        at = text.find("\"color\":\"#", at);
        if (at == std::string::npos || at > end) break;
        at += 10;
        const unsigned long v = std::strtoul(text.substr(at, 6).c_str(), nullptr, 16);
        colors.push_back(Color{static_cast<unsigned char>((v >> 16) & 255U), static_cast<unsigned char>((v >> 8) & 255U),
                               static_cast<unsigned char>(v & 255U), 255});
    }
    return colors;
}

Color mixColor(Color a, Color b, float t) {
    return Color{static_cast<unsigned char>(a.r + (b.r - a.r) * t), static_cast<unsigned char>(a.g + (b.g - a.g) * t),
                 static_cast<unsigned char>(a.b + (b.b - a.b) * t), 255};
}

Texture2D makeTexture(void* data, int w, int h, int format, int filter) {
    Image image{};
    image.data = data;
    image.width = w;
    image.height = h;
    image.mipmaps = 1;
    image.format = format;
    Texture2D t = LoadTextureFromImage(image);
    SetTextureFilter(t, filter);
    SetTextureWrap(t, TEXTURE_WRAP_CLAMP);
    return t;
}

}  // namespace

bool WorldMap::load(const std::string& shaderPath) {
    if (shader_.id != 0) UnloadShader(shader_);
    shader_ = LoadShader(nullptr, shaderPath.c_str());
    if (shader_.id == 0) {
        TraceLog(LOG_ERROR, "WORLDMAP: shader failed to load [%s]", shaderPath.c_str());
        return false;
    }
    locMode_ = GetShaderLocation(shader_, "mode");
    locViewRect_ = GetShaderLocation(shader_, "viewRect");
    locMapRect_ = GetShaderLocation(shader_, "mapRect");
    locExploreRect_ = GetShaderLocation(shader_, "exploreRect");
    locMpp_ = GetShaderLocation(shader_, "mpp");
    locCircle_ = GetShaderLocation(shader_, "circle");
    locHeightScale_ = GetShaderLocation(shader_, "heightScale");
    locTexel_ = GetShaderLocation(shader_, "texel");
    locCell_ = GetShaderLocation(shader_, "cellSize");
    locColorMap_ = GetShaderLocation(shader_, "colorMap");
    locCoastMap_ = GetShaderLocation(shader_, "coastMap");
    locBorderMap_ = GetShaderLocation(shader_, "borderMap");
    locExploreMap_ = GetShaderLocation(shader_, "exploreMap");
    locTime_ = GetShaderLocation(shader_, "time");
    locDarkness_ = GetShaderLocation(shader_, "darkness");
    locContentUV_ = GetShaderLocation(shader_, "contentUV");
    locForestMap_ = GetShaderLocation(shader_, "forestMap");
    return true;
}

void WorldMap::unload() {
    for (Texture2D* t : {&colorMap_, &coastMap_, &borderMap_, &exploreMap_, &forestMap_}) {
        if (t->id != 0) UnloadTexture(*t);
        *t = Texture2D{};
    }
    if (content_.id != 0) UnloadRenderTexture(content_);
    content_ = RenderTexture2D{};
    if (shader_.id != 0) UnloadShader(shader_);
    shader_ = Shader{};
}

void WorldMap::build(const world::Island& island, const std::string& mapJson, const world::PropGrid* props) {
    for (Texture2D* t : {&colorMap_, &coastMap_, &borderMap_, &exploreMap_, &forestMap_}) {
        if (t->id != 0) UnloadTexture(*t);
        *t = Texture2D{};
    }
    const world::Island::MapView g = island.mapView();
    if (g.w == 0) return;
    const size_t n = static_cast<size_t>(g.w) * g.h;
    // Couleurs : celles des zones d'Azgaar, adoucies vers un ton parchemin ;
    // alpha = hauteur (le shader en tire le relief et les courbes de niveau).
    const std::vector<Color> biomes = readBiomeColors(mapJson);
    const Color parchment{214, 200, 160, 255}, fallback{150, 170, 110, 255};
    heightScale_ = std::max(island.maxHeight(), 1.0f);
    std::vector<Color> colors(n);
    std::vector<float> coast(n);
    std::vector<unsigned char> borders(n, 0);
    for (size_t i = 0; i < n; ++i) {
        const int b = g.biome[i];
        Color c = b >= 0 && static_cast<size_t>(b) < biomes.size() ? biomes[static_cast<size_t>(b)] : fallback;
        c = mixColor(c, parchment, 0.35f);
        c.a = static_cast<unsigned char>(std::clamp(g.height[i] / heightScale_, 0.0f, 1.0f) * 255.0f);
        colors[i] = c;
        coast[i] = std::clamp(g.distance[i], -400.0f, 400.0f);
    }
    // Côte lissée : la grille de 8 m dessine des marches ; deux flous boîte
    // de 5 cases arrondissent le contour (la carte n'a pas besoin du mètre
    // près, elle a besoin d'un trait propre).
    {
        std::vector<float> tmp(n);
        auto blur = [&](std::vector<float>& src, std::vector<float>& dst, bool horizontal) {
            constexpr int r = 2;
            for (int y = 0; y < g.h; ++y) {
                for (int x = 0; x < g.w; ++x) {
                    float sum = 0.0f;
                    for (int k = -r; k <= r; ++k) {
                        const int xx = horizontal ? std::clamp(x + k, 0, g.w - 1) : x;
                        const int yy = horizontal ? y : std::clamp(y + k, 0, g.h - 1);
                        sum += src[static_cast<size_t>(yy) * g.w + xx];
                    }
                    dst[static_cast<size_t>(y) * g.w + x] = sum / (2 * r + 1);
                }
            }
        };
        for (int pass = 0; pass < 2; ++pass) {
            blur(coast, tmp, true);
            blur(tmp, coast, false);
        }
    }
    // Frontières des zones (biomes) sur la terre.
    for (int y = 0; y + 1 < g.h; ++y) {
        for (int x = 0; x + 1 < g.w; ++x) {
            const size_t k = static_cast<size_t>(y) * g.w + x;
            if (g.water[k] != 0) continue;
            const bool right = g.water[k + 1] == 0 && g.biome[k + 1] != g.biome[k];
            const bool down = g.water[k + g.w] == 0 && g.biome[k + g.w] != g.biome[k];
            if (right || down) borders[k] = 255;
        }
    }
    colorMap_ = makeTexture(colors.data(), g.w, g.h, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, TEXTURE_FILTER_BILINEAR);
    coastMap_ = makeTexture(coast.data(), g.w, g.h, PIXELFORMAT_UNCOMPRESSED_R32, TEXTURE_FILTER_BILINEAR);
    borderMap_ = makeTexture(borders.data(), g.w, g.h, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE, TEXTURE_FILTER_BILINEAR);
    mapRect_ = Vector4{g.x0, g.z0, g.cell * g.w, g.cell * g.h};

    // Forêts : densité (0..1) là où poussent les massifs d'arbres, une case
    // par 32 m sur toute la carte (même rectangle que les autres textures).
    if (props != nullptr) {
        constexpr float kForestCell = 32.0f;
        const int fw = std::max(1, static_cast<int>(std::ceil(g.cell * g.w / kForestCell)));
        const int fh = std::max(1, static_cast<int>(std::ceil(g.cell * g.h / kForestCell)));
        std::vector<unsigned char> forest(static_cast<size_t>(fw) * fh, 0);
        for (int j = 0; j < fh; ++j) {
            for (int i = 0; i < fw; ++i) {
                const float x = g.x0 + (static_cast<float>(i) + 0.5f) * g.cell * g.w / static_cast<float>(fw);
                const float z = g.z0 + (static_cast<float>(j) + 0.5f) * g.cell * g.h / static_cast<float>(fh);
                if (island.coastDistance(x, z) > 0.0f) continue;
                forest[static_cast<size_t>(j) * fw + i] = static_cast<unsigned char>(std::clamp(props->forestAt(x, z), 0.0f, 1.0f) * 255.0f);
            }
        }
        forestMap_ = makeTexture(forest.data(), fw, fh, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE, TEXTURE_FILTER_BILINEAR);
    }
    cellSize_ = g.cell;

    // Boîtes des routes et rivières (pour ne parcourir que les visibles).
    roadBoxes_.clear();
    riverBoxes_.clear();
    auto box = [](const std::vector<float>& xs, const std::vector<float>& zs) {
        const auto [x0, x1] = std::minmax_element(xs.begin(), xs.end());
        const auto [z0, z1] = std::minmax_element(zs.begin(), zs.end());
        return Rectangle{*x0, *z0, *x1 - *x0, *z1 - *z0};
    };
    if (const world::RoadNetwork* roads = island.roads()) {
        for (const auto& r : roads->routes()) roadBoxes_.push_back(r.x.empty() ? Rectangle{} : box(r.x, r.z));
    }
    riverSpans_.clear();
    if (const world::RiverNetwork* rivers = island.rivers()) {
        for (const auto& r : rivers->rivers()) {
            riverBoxes_.push_back(r.x.empty() ? Rectangle{} : box(r.x, r.z));
            // Partie sur la terre : Azgaar fait partir ou finir certaines
            // rivières dans un lac ou la mer ; sur la carte, l'eau les cache.
            size_t first = 0, last = r.x.size();
            while (first < last && island.smoothCoastDistance(r.x[first], r.z[first]) > 2.0f) ++first;
            size_t k = first;
            while (k < last && island.smoothCoastDistance(r.x[k], r.z[k]) <= 2.0f) ++k;
            last = std::min(k + 1, r.x.size());
            riverSpans_.push_back({first, last});
        }
    }
    TraceLog(LOG_INFO, "WORLDMAP: %d x %d, %d zone colors", g.w, g.h, static_cast<int>(biomes.size()));
}

void WorldMap::updateExploration(world::Exploration& exploration, float time) {
    if (exploration.empty()) return;
    const bool sizeChanged = exploreMap_.id == 0 || exploreMap_.width != exploration.width() || exploreMap_.height != exploration.height();
    if (sizeChanged) {
        if (exploreMap_.id != 0) UnloadTexture(exploreMap_);
        std::vector<unsigned char> copy(exploration.data(), exploration.data() + static_cast<size_t>(exploration.width()) * exploration.height());
        exploreMap_ = makeTexture(copy.data(), exploration.width(), exploration.height(), PIXELFORMAT_UNCOMPRESSED_GRAYSCALE,
                                  TEXTURE_FILTER_BILINEAR);
        const world::Bounds b = exploration.bounds();
        exploreRect_ = Vector4{b.x0, b.z0, world::Exploration::kCell * exploration.width(), world::Exploration::kCell * exploration.height()};
        exploration.clearDirty();
        lastUpload_ = time;
        return;
    }
    // Au plus 4 envois par seconde (1,3 Mo).
    if (exploration.dirty() && time - lastUpload_ > 0.25f) {
        UpdateTexture(exploreMap_, exploration.data());
        exploration.clearDirty();
        lastUpload_ = time;
    }
}

void WorldMap::drawOverlays(const View& v, const Scene& s) const {
    // Dans l'image cachée : 1 px = metersPerPixel m, origine au coin
    // nord-ouest de la vue.
    const float mpp = v.metersPerPixel;
    const float w = v.screen.width * mpp, h = v.screen.height * mpp;
    const Rectangle area{v.center.x - 0.5f * w, v.center.y - 0.5f * h, w, h};
    auto px = [&](float x, float z) { return Vector2{(x - area.x) / mpp, (z - area.y) / mpp}; };
    // Carte de nuit : tracés et maisons assombris comme le terrain (les
    // lanternes, elles, restent vives).
    const float shade = 1.0f - 0.5f * darkness_;
    auto dim = [&](Color c) {
        return Color{static_cast<unsigned char>(c.r * shade * 0.92f), static_cast<unsigned char>(c.g * shade * 0.97f),
                     static_cast<unsigned char>(c.b * shade), c.a};
    };
    auto visible = [&](const Rectangle& r, float margin) {
        return r.x - margin < area.x + area.width && r.x + r.width + margin > area.x && r.y - margin < area.y + area.height &&
               r.y + r.height + margin > area.y;
    };
    // Pas entre deux points d'un tracé : ~1,5 px (les tracés ont un point
    // tous les 6 m).
    const size_t step = static_cast<size_t>(std::max(1.0f, mpp * 1.5f / 6.0f));
    auto polyline = [&](const std::vector<float>& xs, const std::vector<float>& zs, size_t first, size_t last, float width, Color c) {
        for (size_t i = first; i + 1 < last; i += step) {
            const size_t j = std::min(i + step, last - 1);
            DrawLineEx(px(xs[i], zs[i]), px(xs[j], zs[j]), width, c);
        }
    };
    if (const world::RiverNetwork* rivers = s.island->rivers()) {
        const auto& list = rivers->rivers();
        for (size_t r = 0; r < list.size() && r < riverBoxes_.size(); ++r) {
            if (!visible(riverBoxes_[r], 20.0f)) continue;
            // Largeur de chaque tronçon : la rivière s'élargit vers l'aval
            // et naît d'un trait fin (filet d'eau à la source).
            const auto& line = list[r];
            const Color color = dim(Color{70, 118, 166, 255});
            for (size_t i = riverSpans_[r].first; i + 1 < riverSpans_[r].second; i += step) {
                const size_t j = std::min(i + step, riverSpans_[r].second - 1);
                const float half = 0.5f * (line.halfWidth[i] + line.halfWidth[j]);
                const float width = std::max(2.0f * half / mpp, 1.3f * std::clamp(half / 0.75f, 0.35f, 1.0f));
                DrawLineEx(px(line.x[i], line.z[i]), px(line.x[j], line.z[j]), width, color);
            }
        }
    }
    if (const world::RoadNetwork* roads = s.island->roads()) {
        const auto& list = roads->routes();
        for (size_t r = 0; r < list.size() && r < roadBoxes_.size(); ++r) {
            if (!visible(roadBoxes_[r], 10.0f)) continue;
            const bool main = list[r].kind == 1;
            if (!main && mpp > 20.0f) continue;   // très loin : les grandes routes seulement
            const float width = std::max(2.0f * list[r].halfWidth / mpp, main ? 2.0f : 1.2f);
            polyline(list[r].x, list[r].z, 0, list[r].x.size(), width + 1.0f, dim(Color{70, 54, 36, 200}));
            polyline(list[r].x, list[r].z, 0, list[r].x.size(), width, dim(main ? Color{222, 196, 140, 255} : Color{196, 172, 126, 255}));
        }
    }
    for (const world::Bridge& b : s.island->bridges()) {
        if (!visible(Rectangle{std::min(b.ax, b.bx), std::min(b.az, b.bz), std::fabs(b.bx - b.ax), std::fabs(b.bz - b.az)}, 5.0f)) continue;
        DrawLineEx(px(b.ax, b.az), px(b.bx, b.bz), std::max(2.0f * b.halfWidth / mpp, 2.0f), dim(Color{120, 86, 52, 255}));
    }
    // De près : maisons, lanternes.
    if (s.props && mpp < 4.0f) {
        const float radius = 0.5f * std::hypot(w, h);
        // Arbres (de près) : couronne sombre, plus claire du côté nord-ouest.
        if (mpp < 1.6f) {
            s.props->forEachNear(v.center.x, v.center.y, radius, [&](const world::Prop& p) {
                if (p.kind != world::PropKind::Tree) return;
                const Vector2 c = px(p.x, p.z);
                const float r = std::max(p.radius / mpp, 1.5f);
                // Peu de segments : des milliers d'arbres sur la mini-carte.
                DrawCircleSector(c, r, 0.0f, 360.0f, 8, dim(Color{30, 52, 32, 235}));
                if (r > 3.0f) DrawCircleSector(Vector2{c.x - 0.25f * r, c.y - 0.25f * r}, 0.6f * r, 0.0f, 360.0f, 6, dim(Color{52, 84, 50, 235}));
            });
        }
        s.props->forEachNear(v.center.x, v.center.y, radius, [&](const world::Prop& p) {
            if (p.kind != world::PropKind::Building) return;
            const Vector2 a = px(p.x - p.halfX, p.z - p.halfZ);
            const Vector2 size{2.0f * p.halfX / mpp, 2.0f * p.halfZ / mpp};
            if (p.building == world::BuildingType::Tower) {
                DrawCircleV(px(p.x, p.z), p.halfX / mpp, dim(Color{92, 88, 84, 255}));
                DrawCircleLinesV(px(p.x, p.z), p.halfX / mpp, dim(Color{40, 34, 30, 255}));
                return;
            }
            DrawRectangleV(a, size, dim(Color{150, 76, 56, 255}));
            DrawRectangleLinesEx(Rectangle{a.x, a.y, size.x, size.y}, 1.0f, dim(Color{60, 36, 28, 255}));
            // Faîte du toit.
            if (p.building == world::BuildingType::Townhouse) DrawLineV(px(p.x, p.z - p.halfZ), px(p.x, p.z + p.halfZ), dim(Color{90, 46, 34, 255}));
            else DrawLineV(px(p.x - p.halfX, p.z), px(p.x + p.halfX, p.z), dim(Color{90, 46, 34, 255}));
        });
        for (const world::LightPoint& l : s.props->lights()) {
            if (l.kind != world::LightPoint::Kind::Lantern) continue;
            if (l.x < area.x || l.x > area.x + area.width || l.z < area.y || l.z > area.y + area.height) continue;
            DrawCircleV(px(l.x, l.z), std::max(1.5f, 0.35f / mpp), Color{255, 206, 120, 255});
        }
    }
}

void WorldMap::draw(const View& v, const Scene& s, float time) {
    if (!ready() || s.island == nullptr) return;
    const int w = std::max(1, static_cast<int>(v.screen.width)), h = std::max(1, static_cast<int>(v.screen.height));
    const float mpp = v.metersPerPixel;
    const Vector4 viewRect{v.center.x - 0.5f * w * mpp, v.center.y - 0.5f * h * mpp, w * mpp, h * mpp};
    // Image du contenu : la vue plus une marge d'un quart de côté.
    const int pad = std::max(w, h) / 4;
    const int cw = w + 2 * pad, ch = h + 2 * pad;
    if (content_.id == 0 || content_.texture.width != cw || content_.texture.height != ch) {
        if (content_.id != 0) UnloadRenderTexture(content_);
        content_ = LoadRenderTexture(cw, ch);
        SetTextureFilter(content_.texture, TEXTURE_FILTER_POINT);
        contentMpp_ = 0.0f;   // à redessiner
    }
    const float shiftX = (v.center.x - contentCenter_.x) / mpp, shiftY = (v.center.y - contentCenter_.y) / mpp;
    // L'eau animée (time) bouge trop lentement pour justifier un rafraîchissement.
    const bool redraw = contentMpp_ != mpp || contentW_ != w || contentH_ != h || std::fabs(contentDarkness_ - darkness_) > 0.02f ||
                        std::fabs(shiftX) > 0.8f * static_cast<float>(pad) || std::fabs(shiftY) > 0.8f * static_cast<float>(pad);
    const Vector2 texel{1.0f / static_cast<float>(colorMap_.width), 1.0f / static_cast<float>(colorMap_.height)};
    const float circle = v.circle ? 1.0f : 0.0f;
    auto setCommon = [&](int mode, const Vector4& rect) {
        SetShaderValue(shader_, locMode_, &mode, SHADER_UNIFORM_INT);
        SetShaderValue(shader_, locViewRect_, &rect, SHADER_UNIFORM_VEC4);
        SetShaderValue(shader_, locMapRect_, &mapRect_, SHADER_UNIFORM_VEC4);
        SetShaderValue(shader_, locExploreRect_, &exploreRect_, SHADER_UNIFORM_VEC4);
        SetShaderValue(shader_, locMpp_, &mpp, SHADER_UNIFORM_FLOAT);
        SetShaderValue(shader_, locCircle_, &circle, SHADER_UNIFORM_FLOAT);
        SetShaderValue(shader_, locHeightScale_, &heightScale_, SHADER_UNIFORM_FLOAT);
        SetShaderValue(shader_, locTexel_, &texel, SHADER_UNIFORM_VEC2);
        SetShaderValue(shader_, locCell_, &cellSize_, SHADER_UNIFORM_FLOAT);
        SetShaderValue(shader_, locTime_, &time, SHADER_UNIFORM_FLOAT);
        SetShaderValue(shader_, locDarkness_, &darkness_, SHADER_UNIFORM_FLOAT);
        SetShaderValueTexture(shader_, locColorMap_, colorMap_);
        SetShaderValueTexture(shader_, locCoastMap_, coastMap_);
        SetShaderValueTexture(shader_, locBorderMap_, borderMap_);
        SetShaderValueTexture(shader_, locExploreMap_, exploreMap_);
    };
    const Texture2D white{rlGetTextureIdDefault(), 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};

    // 1. Contenu exploré : terrain peint, puis tracés (seulement si besoin).
    if (redraw) {
        contentCenter_ = v.center;
        contentMpp_ = mpp;
        contentW_ = w;
        contentH_ = h;
        contentPad_ = pad;
        contentDarkness_ = darkness_;
        const Vector4 contentRect{v.center.x - 0.5f * cw * mpp, v.center.y - 0.5f * ch * mpp, cw * mpp, ch * mpp};
        View big = v;
        big.screen = Rectangle{0.0f, 0.0f, static_cast<float>(cw), static_cast<float>(ch)};
        BeginTextureMode(content_);
        ClearBackground(BLACK);
        BeginShaderMode(shader_);
        setCommon(0, contentRect);
        // Forêts : 5e texture, liée à la main sur l'unité 5 (raylib n'en gère que
        // 4 de plus que texture0).
        const int forestUnit = 5;
        const float hasForest = forestMap_.id != 0 ? 1.0f : 0.0f;
        if (forestMap_.id != 0) {
            rlActiveTextureSlot(forestUnit);
            rlEnableTexture(forestMap_.id);
            rlActiveTextureSlot(0);
        }
        SetShaderValue(shader_, locForestMap_, &forestUnit, SHADER_UNIFORM_INT);
        SetShaderValue(shader_, GetShaderLocation(shader_, "hasForest"), &hasForest, SHADER_UNIFORM_FLOAT);
        DrawTexturePro(white, Rectangle{0, 0, 1, 1}, Rectangle{0, 0, static_cast<float>(cw), static_cast<float>(ch)}, Vector2{}, 0.0f, WHITE);
        rlDrawRenderBatchActive();
        if (forestMap_.id != 0) {
            rlActiveTextureSlot(forestUnit);
            rlDisableTexture();
            rlActiveTextureSlot(0);
        }
        EndShaderMode();
        drawOverlays(big, s);
        EndTextureMode();
    }

    // 2. À l'écran : la partie vue du contenu, mêlée au fond inexploré.
    // L'image cachée est retournée (lignes de bas en haut) : source de
    // hauteur négative ; contentUV donne au shader la place de la vue dans
    // l'image (u gauche, v haut, largeur, hauteur).
    const float W = static_cast<float>(content_.texture.width), H = static_cast<float>(content_.texture.height);
    const float ox = static_cast<float>(contentPad_) + (v.center.x - contentCenter_.x) / mpp;
    const float oy = static_cast<float>(contentPad_) + (v.center.y - contentCenter_.y) / mpp;
    const Vector4 contentUV{ox / W, (H - oy) / H, static_cast<float>(w) / W, static_cast<float>(h) / H};
    BeginShaderMode(shader_);
    setCommon(1, viewRect);
    SetShaderValue(shader_, locContentUV_, &contentUV, SHADER_UNIFORM_VEC4);
    DrawTexturePro(content_.texture, Rectangle{ox, H - oy - static_cast<float>(h), static_cast<float>(w), -static_cast<float>(h)}, v.screen,
                   Vector2{}, 0.0f, WHITE);
    EndShaderMode();

    // 3. Par-dessus : lieux explorés, joueur, zone vue.
    auto toScreen = [&](float x, float z) {
        return Vector2{v.screen.x + (x - viewRect.x) / mpp, v.screen.y + (z - viewRect.y) / mpp};
    };
    const Vector2 middle{v.screen.x + 0.5f * v.screen.width, v.screen.y + 0.5f * v.screen.height};
    const float radius = 0.5f * std::min(v.screen.width, v.screen.height);
    auto inside = [&](Vector2 p, float margin) {
        if (v.circle) return Vector2Distance(p, middle) < radius - margin;
        return p.x > v.screen.x + margin && p.x < v.screen.x + v.screen.width - margin && p.y > v.screen.y + margin &&
               p.y < v.screen.y + v.screen.height - margin;
    };
    if (s.places) {
        for (const world::Place& p : *s.places) {
            const Vector2 at = toScreen(p.x, p.z);
            if (!inside(at, 4.0f)) continue;
            if (s.explored && s.explored->valueAt(p.x, p.z) < 0.5f) continue;   // pas encore découvert
            const bool capital = p.kind == "capital", city = p.kind == "city" || p.kind == "town", fort = p.kind == "fort";
            const Color ink{40, 30, 24, 255}, gold{240, 206, 120, 255};
            if (capital) {
                DrawCircleV(at, 6.0f, ink);
                DrawCircleV(at, 4.0f, gold);
            } else if (city) {
                DrawCircleV(at, 4.0f, ink);
                DrawCircleV(at, 2.5f, Color{230, 220, 200, 255});
            } else if (fort) {
                DrawRectangleV(Vector2{at.x - 4.0f, at.y - 4.0f}, Vector2{8.0f, 8.0f}, ink);
                DrawRectangleV(Vector2{at.x - 2.5f, at.y - 2.5f}, Vector2{5.0f, 5.0f}, Color{200, 90, 70, 255});
            } else {
                DrawPoly(at, 4, 4.0f, 45.0f, ink);
                DrawPoly(at, 4, 2.5f, 45.0f, Color{170, 200, 230, 255});
            }
            // Noms : capitales toujours, villes de moyennement près, le reste de près.
            const bool named = capital || (city && mpp < 14.0f) || mpp < 4.0f;
            if (!named || v.circle) continue;
            const int size = capital ? 18 : 14;
            const int tw = MeasureText(p.name.c_str(), size);
            const Vector2 tp{at.x - 0.5f * static_cast<float>(tw), at.y - 8.0f - static_cast<float>(size)};
            DrawText(p.name.c_str(), static_cast<int>(tp.x) + 1, static_cast<int>(tp.y) + 1, size, Color{0, 0, 0, 200});
            DrawText(p.name.c_str(), static_cast<int>(tp.x), static_cast<int>(tp.y), size, Color{246, 234, 206, 255});
        }
    }
    if (s.cameraView.width > 0.0f) {
        const Vector2 a = toScreen(s.cameraView.x, s.cameraView.y);
        const Vector2 b = toScreen(s.cameraView.x + s.cameraView.width, s.cameraView.y + s.cameraView.height);
        if (b.x - a.x > 6.0f) DrawRectangleLinesEx(Rectangle{a.x, a.y, b.x - a.x, b.y - a.y}, 1.0f, Color{255, 255, 255, 140});
    }
    // Chevaux : sauvages en petits points bruns (de près seulement), le sien
    // en fer à cheval doré (partout où l'on a exploré).
    if (mpp < 4.0f) {
        for (const Vector2& wh : s.wild) {
            const Vector2 at = toScreen(wh.x, wh.y);
            if (inside(at, 3.0f)) DrawCircleV(at, 2.2f, Color{150, 104, 64, 230});
        }
    }
    for (const Vector2& th : s.tamed) {
        const Vector2 at = toScreen(th.x, th.y);
        if (!inside(at, 6.0f)) continue;
        DrawCircleV(at, 7.5f, Color{30, 24, 18, 220});
        DrawRing(at, 2.8f, 5.6f, 150.0f, 390.0f, 18, Color{236, 196, 110, 255});   // fer ouvert vers le haut
    }

    // Joueur : flèche dans le sens de la marche (x = sin, z = cos du cap).
    const Vector2 me = toScreen(s.player.x, s.player.y);
    if (inside(me, 0.0f)) {
        const Vector2 dir{std::sin(s.facing), std::cos(s.facing)};
        const Vector2 side{-dir.y, dir.x};
        const float len = v.circle ? 9.0f : 11.0f;
        const Vector2 tip = Vector2Add(me, Vector2Scale(dir, len));
        const Vector2 l = Vector2Add(Vector2Subtract(me, Vector2Scale(dir, 0.6f * len)), Vector2Scale(side, 0.65f * len));
        const Vector2 r = Vector2Subtract(Vector2Subtract(me, Vector2Scale(dir, 0.6f * len)), Vector2Scale(side, 0.65f * len));
        const Vector2 back = Vector2Subtract(me, Vector2Scale(dir, 0.25f * len));
        DrawTriangle(tip, r, back, Color{255, 248, 220, 255});
        DrawTriangle(tip, back, l, Color{255, 248, 220, 255});
        DrawTriangleLines(tip, r, l, Color{40, 30, 24, 255});
    }
    if (v.circle) {
        // Cadre de la mini-carte, nord.
        DrawRing(middle, radius - 1.0f, radius + 3.0f, 0.0f, 360.0f, 64, Color{40, 34, 30, 255});
        DrawRing(middle, radius + 3.0f, radius + 5.0f, 0.0f, 360.0f, 64, Color{200, 176, 120, 255});
        const Vector2 north{middle.x, middle.y - radius - 4.0f};
        DrawCircleV(north, 10.0f, Color{40, 34, 30, 255});
        DrawCircleLinesV(north, 10.0f, Color{200, 176, 120, 255});
        DrawText("N", static_cast<int>(north.x) - 4, static_cast<int>(north.y) - 7, 14, Color{240, 220, 170, 255});
    }
}

}  // namespace render
