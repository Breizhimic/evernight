#pragma once

#include <map>
#include <string>
#include <vector>

namespace core {

// Cinématiques (assets/data/scenes.ini) : une suite de plans. Chaque plan
// vise un lieu de la carte (ou le héros), glisse lentement, et écrit une
// phrase dans la bande noire du bas ; il commence et finit dans le noir (on
// change de lieu sans voir le chargement). Le jeu est en pause pendant la
// scène ; Échap la passe. Cinema ne fait que le minutage : la caméra et le
// son sont réglés par l'appelant au début de chaque plan.
class Cinema {
public:
    struct Shot {
        std::string at = "hero";      // lieu de la carte (places.json) ou « hero »
        float dx = 0.0f, dz = 0.0f;   // départ de la caméra par rapport au lieu (m, x est, z sud)
        float panX = 0.0f, panZ = 0.0f;   // glissement pendant le plan (m)
        float zoom = 30.0f;           // recul de la caméra (m) : plus grand, plus de terrain
        float seconds = 6.0f;
        std::string text;
        bool bell = false;            // un coup de cloche au début du plan
    };
    static constexpr float kFade = 0.8f;    // s de fondu au noir, au début et à la fin de chaque plan
    static constexpr float kTypeRate = 30.0f;   // lettres par seconde

    bool load(const std::string& path);
    // Lance la scène (false : inconnue ou vide). Elle commence par un fondu
    // au noir sur le jeu.
    bool start(const std::string& id);
    void stop() { shots_ = nullptr; }
    bool playing() const { return shots_ != nullptr; }

    // Avance le temps. Renvoie true quand un plan commence (écran noir) :
    // c'est le moment de placer la caméra.
    bool update(float dt);
    const Shot& shot() const { return (*shots_)[static_cast<size_t>(index_ < 0 ? 0 : index_)]; }
    bool inShot() const { return playing() && index_ >= 0; }
    float progress() const;        // 0..1 dans le plan, adouci (glissement de la caméra)
    float black() const;           // voile noir 0..1
    float bars() const;            // bandes noires 0..1
    // Lettres déjà écrites (en points de code UTF-8) et opacité du texte.
    int typed() const;
    float textAlpha() const;

private:
    std::map<std::string, std::vector<Shot>> scenes_;
    const std::vector<Shot>* shots_ = nullptr;
    int index_ = -1;      // -1 : fondu d'entrée
    float time_ = 0.0f;   // s depuis le début du plan (ou du fondu d'entrée)
    float total_ = 0.0f;  // s depuis le début de la scène
};

}  // namespace core
