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
//  - sous la mini-carte : le moment et le temps qu'il fait, puis l'objectif.
class Hud {
public:
    bool load(const std::string& fontPath);
    void unload();

    // Valeurs montrées : suivent les vraies en douceur (une baisse laisse
    // une traînée claire qui rattrape).
    void update(float dt, const Vitals& vitals);
    void showPlace(const std::string& name, const std::string& kind);
    // Avis de quête sous le nom du lieu (« Nouvelle quête » au-dessus du
    // titre) : apparaît, reste 4 s, s'efface.
    void showQuest(const std::string& label, const std::string& title);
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
    // Nom centré au-dessus de `anchor` (chef de camp), ombré.
    void drawLabel(const std::string& text, Vector2 anchor, Color color) const;
    // Losange doré qui flotte au-dessus de `anchor` (la tête de celui que la
    // quête demande de voir) : le même que sur les cartes.
    void drawMark(Vector2 anchor) const;
    // Coup annoncé au-dessus d'un ennemi (anchor : bas du signe) ; now : c'est le moment de parer.
    void drawWarning(Vector2 anchor, bool now) const;
    // Symbole centré en `at` et tourné (rafale qui montre le chemin).
    void drawSymbol(const char* symbol, Vector2 at, float degrees, float size, Color color) const;
    // Mort : voile noir (alpha 0..1), titre et ligne en dessous.
    void drawCurtain(float alpha, const std::string& title, const std::string& subtitle) const;
    // Cinématique : voile noir (0..1), bandes noires en haut et en bas
    // (0..1), et dans celle du bas les `typed` premières lettres de `text`
    // (coupé en lignes d'après le texte entier : rien ne saute pendant qu'il
    // s'écrit), d'opacité textAlpha.
    void drawCinema(float black, float bars, const std::string& text, int typed, float textAlpha) const;

    struct Frame {
        const Vitals* vitals = nullptr;
        const Inventory* inventory = nullptr;
        const ItemCatalog* catalog = nullptr;
        const InventoryScreen* icons = nullptr;   // dessin des icônes d'objets
        const Controls* controls = nullptr;
        std::string clock;         // « 11 h 40  ·  Crépuscule »
        std::string weather;       // « petit vent »
        std::string objective, where;   // « Parler au prêtre de Bolceston. », « À 25 m au nord » (vides : rien)
        std::string hint;          // « E : monter dans la barque » (vide : rien)
        float progress = -1.0f;    // jauge sous l'indication (apprivoiser), < 0 : aucune
        Rectangle minimap{};       // mini-carte (largeur 0 : cachée)
    };
    void draw(const Frame& frame) const;
    // Avis (notify), empilés au-dessus de `bottom` : dans draw(), et sur la grande carte.
    void drawNotices(float bottom) const;

    // Police du jeu (accents compris), aussi pour la grande carte.
    void text(const std::string& s, Vector2 at, float size, Color color) const;
    float measure(const std::string& s, float size) const;
    const Font& font() const { return font_; }

private:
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
    std::string questLabel_, questTitle_;
    float questTime_ = 100.0f;   // s depuis l'avis de quête
};

}  // namespace core
