#include "render/glyph_atlas.h"

#include <algorithm>
#include <cstring>

namespace render {

namespace {

// Taille de rendu de la police : une ligne de texte fait 48 px de haut ; avec
// les 8 px de bordure du SDF de chaque côté (FONT_SDF_CHAR_PADDING,
// CMakeLists.txt), elle remplit juste une case de 64 px.
constexpr int kFontSize = GlyphAtlas::kCellSize * 3 / 4;

// Copie l'image SDF d'un glyphe au centre de sa case (rognée si trop grande).
void blitToCell(const Image& glyph, int cell, std::vector<unsigned char>& pixels) {
    const int size = GlyphAtlas::kCellSize;
    const int w = std::min(glyph.width, size);
    const int h = std::min(glyph.height, size);
    const int srcX = (glyph.width - w) / 2;
    const int srcY = (glyph.height - h) / 2;
    const int dstX = (cell % GlyphAtlas::kColumns) * size + (size - w) / 2;
    const int dstY = (cell / GlyphAtlas::kColumns) * size + (size - h) / 2;

    const auto* src = static_cast<const unsigned char*>(glyph.data);
    for (int row = 0; row < h; ++row) {
        std::memcpy(&pixels[static_cast<size_t>(dstY + row) * GlyphAtlas::kTextureSize + dstX],
                    &src[static_cast<size_t>(srcY + row) * glyph.width + srcX],
                    static_cast<size_t>(w));
    }
}

}  // namespace

GlyphAtlas::~GlyphAtlas() { unload(); }

bool GlyphAtlas::build(const std::vector<GlyphSource>& sources) {
    unload();
    std::vector<unsigned char> pixels(static_cast<size_t>(kTextureSize) * kTextureSize, 0);
    bool anyFont = false;

    for (const GlyphSource& source : sources) {
        int fileSize = 0;
        unsigned char* fileData = LoadFileData(source.fontPath.c_str(), &fileSize);
        if (fileData == nullptr) {
            TraceLog(LOG_ERROR, "ATLAS: cannot read font [%s]", source.fontPath.c_str());
            continue;
        }
        anyFont = true;

        // Symboles demandés, sans doublons ni symboles déjà fournis par une
        // police précédente.
        int requested = 0;
        int* codepoints = LoadCodepoints(source.symbols.c_str(), &requested);
        std::vector<int> wanted;
        for (int i = 0; i < requested; ++i) {
            const int cp = codepoints[i];
            if (cp > 32 && indices_.count(cp) == 0 &&
                std::find(wanted.begin(), wanted.end(), cp) == wanted.end()) {
                wanted.push_back(cp);
            }
        }
        UnloadCodepoints(codepoints);
        if (wanted.empty()) {   // LoadFontData chargerait l'ASCII par défaut
            UnloadFileData(fileData);
            continue;
        }

        // raylib rend chaque glyphe en SDF (via stb_truetype) ; seuls les
        // glyphes présents dans la police sont renvoyés.
        int found = 0;
        GlyphInfo* glyphs = LoadFontData(fileData, fileSize, kFontSize, wanted.data(),
                                         static_cast<int>(wanted.size()), FONT_SDF, &found);
        for (int i = 0; i < found; ++i) {
            const GlyphInfo& g = glyphs[i];
            if (g.image.data == nullptr) continue;
            if (glyphCount() >= kMaxGlyphs) {
                TraceLog(LOG_WARNING, "ATLAS: full (%d glyphs), U+%04X dropped", kMaxGlyphs, g.value);
                continue;
            }
            const int cell = glyphCount();
            blitToCell(g.image, cell, pixels);
            indices_[g.value] = cell;
        }
        UnloadFontData(glyphs, found);
        UnloadFileData(fileData);

        for (int cp : wanted) {
            if (indices_.count(cp) == 0) {
                TraceLog(LOG_WARNING, "ATLAS: U+%04X missing in [%s]", cp, source.fontPath.c_str());
            }
        }
    }

    if (!anyFont) return false;

    Image image{};
    image.data = pixels.data();
    image.width = kTextureSize;
    image.height = kTextureSize;
    image.mipmaps = 1;
    image.format = PIXELFORMAT_UNCOMPRESSED_GRAYSCALE;   // 1 octet par pixel

    texture_ = LoadTextureFromImage(image);
    // Mipmaps : versions réduites de l'atlas, utilisées quand un glyphe est
    // petit à l'écran (évite le scintillement au loin).
    GenTextureMipmaps(&texture_);
    SetTextureFilter(texture_, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(texture_, TEXTURE_WRAP_CLAMP);

    TraceLog(LOG_INFO, "ATLAS: %d glyphs in %dx%d texture", glyphCount(), kTextureSize, kTextureSize);
    return texture_.id != 0;
}

void GlyphAtlas::unload() {
    if (texture_.id != 0) UnloadTexture(texture_);
    texture_ = Texture2D{};
    indices_.clear();
}

int GlyphAtlas::indexOf(int codepoint) const {
    const auto it = indices_.find(codepoint);
    return it == indices_.end() ? -1 : it->second;
}

}  // namespace render
