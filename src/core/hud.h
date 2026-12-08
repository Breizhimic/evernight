#pragma once

#include "core/controls.h"
#include "core/inventory.h"
#include "core/vitals.h"

#include <raylib.h>

#include <array>
#include <string>
#include <vector>

namespace core {

class InventoryScreen;

// Interface de jeu (par-dessus la vue) :
//  - en bas à gauche : vie, mana, endurance ;
//  - en bas au centre : les 4 raccourcis de l'inventaire (touches 1 à 4),
//    et au-dessus ce que fait Interagir ici (« E : monter dans la barque ») ;
//  - en haut au centre : le nom du lieu où l'on entre, qui s'efface ;
//  - sous la mini-carte : le moment et le temps qu'il fait.
class Hud {
public:
    bool load(const std::string& fontPath);
    void unload();

    // Valeurs montrées : suivent les vraies en douceur (une baisse laisse
    // une traînée claire qui rattrape).
    void update(float dt, const Vitals& vitals);
    void showPlace(const std::string& name, const std::string& kind);
    void flashQuick(int index);   // raccourci utilisé : la case s'éclaire
    void flashHurt(float strength);   // coup reçu : bords de l'écran rouges (0..1 : force)
    // Petit message au-dessus de l'indication (« + 1 Herbe de rive »,
    // « Sac plein ») : reste 2,6 s puis s'efface ; 4 au plus, empilés.
    void notify(const std::string& message);
    void setPoisoned(bool poisoned) { poisoned_ = poisoned; }   // venin : vie verte, bords verts qui battent
    void drawHurt() const;
    // Bulle de parole : texte coupé en lignes (au plus ~30 caractères), sur un
    // fond sombre bordé d'or, pointe vers le bas sur `anchor` (au-dessus de la
    // tête de celui qui parle) ; alpha 0..1 (fondu).
    void drawBubble(const std::string& text, Vector2 anchor, float alpha) const;
    // Mort : voile noir (alpha 0..1), titre et ligne en dessous.
    void drawCurtain(float alpha, const std::string& title, const std::string& subtitle) const;

    struct Frame {
        const Vitals* vitals = nullptr;
        const Inventory* inventory = nullptr;
        const ItemCatalog* catalog = nullptr;
        const InventoryScreen* icons = nullptr;   // dessin des icônes d'objets
        const Controls* controls = nullptr;
        std::string weather;       // « Nuit · petit vent »
        std::string hint;          // « E : monter dans la barque » (vide : rien)
        float progress = -1.0f;    // jauge sous l'indication (apprivoiser), < 0 : aucune
        Rectangle minimap{};       // mini-carte (largeur 0 : cachée)
    };
    void draw(const Frame& frame) const;

private:
    void text(const std::string& s, Vector2 at, float size, Color color) const;
    float measure(const std::string& s, float size) const;
    void drawVitals(const Frame& f, float k) const;
    void drawQuickBar(const Frame& f, float k, float& top) const;

    Font font_{};
    float time_ = 0.0f;
    // Valeurs affichées (vie, mana, endurance) et traînées.
    std::array<float, 3> shown_{1.0f, 1.0f, 1.0f}, trail_{1.0f, 1.0f, 1.0f};
    std::array<float, 3> trailHold_{};
    std::array<float, 4> flash_{};
    static constexpr float kHurtTime = 0.45f;
    float hurt_ = 0.0f;   // s restant de l'éclat rouge
    bool poisoned_ = false;
    struct Notice {
        std::string text;
        float age = 0.0f;
    };
    static constexpr float kNoticeTime = 2.6f;
    std::vector<Notice> notices_;   // le plus ancien d'abord
    std::string placeName_, placeKind_;
    float placeTime_ = 100.0f;   // s depuis l'entrée dans le lieu
};

}  // namespace core
