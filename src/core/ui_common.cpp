#include "core/ui_common.h"

#include <algorithm>

namespace core {

Color rarityColor(int rarity) {
    switch (rarity) {
        case 1: return Color{110, 170, 100, 255};
        case 2: return Color{96, 146, 214, 255};
        case 3: return Color{176, 110, 214, 255};
        default: return Color{92, 86, 76, 255};
    }
}

Font loadUiFont(const std::string& path, const std::string& extra) {
    std::vector<int> codepoints;
    for (int c = 32; c < 127; ++c) codepoints.push_back(c);
    for (int c = 160; c < 256; ++c) codepoints.push_back(c);
    // La fin : langue du jour (inscriptions des monuments, lore.ini [inscriptions] runes).
    int count = 0;
    int* signs = LoadCodepoints(("Œœ–—’…←↑→↓─▲▸▼◂◆♥ϟψλΩ∴╳┼├┤┬┴△▽◊⌒" + extra).c_str(), &count);
    for (int i = 0; i < count; ++i) {
        if (std::find(codepoints.begin(), codepoints.end(), signs[i]) == codepoints.end()) codepoints.push_back(signs[i]);
    }
    UnloadCodepoints(signs);
    Font font = LoadFontEx(path.c_str(), 48, codepoints.data(), static_cast<int>(codepoints.size()));
    if (font.texture.id != 0) {
        GenTextureMipmaps(&font.texture);
        SetTextureFilter(font.texture, TEXTURE_FILTER_TRILINEAR);
    }
    return font;
}

std::vector<std::string> wrap(const Font& font, const std::string& s, float size, float width) {
    std::vector<std::string> lines;
    std::string line, word;
    for (size_t i = 0; i <= s.size(); ++i) {
        const char c = i < s.size() ? s[i] : ' ';
        if (c != ' ' && c != '\n') {
            word += c;
            continue;
        }
        if (!word.empty()) {
            const std::string candidate = line.empty() ? word : line + " " + word;
            if (MeasureTextEx(font, candidate.c_str(), size, 0.0f).x > width && !line.empty()) {
                lines.push_back(line);
                line = word;
            } else {
                line = candidate;
            }
            word.clear();
        }
        if (c == '\n') {   // saut de ligne (une ligne vide si deux de suite)
            lines.push_back(line);
            line.clear();
        }
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

void frameBox(Rectangle r, float k) {
    DrawRectangleRec(r, Color{10, 12, 17, 246});
    DrawRectangleLinesEx(r, std::max(1.0f, 2.0f * k), kGold);
    DrawRectangleLinesEx(Rectangle{r.x + 6.0f * k, r.y + 6.0f * k, r.width - 12.0f * k, r.height - 12.0f * k}, 1.0f, Color{200, 176, 120, 60});
}

}  // namespace core
