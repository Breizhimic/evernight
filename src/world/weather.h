#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace world {

// Temps qu'il fait. La plupart du temps : petit vent (Calm).
enum class WeatherKind : int { Calm, Still, Windy, Gale, Drizzle, Rain, Storm, Fog, Count };
constexpr int kWeatherKinds = static_cast<int>(WeatherKind::Count);

// Effet d'un temps sur la scène, en multiplicateurs des réglages de base
// (1 = réglages de materials.ini).
struct WeatherParams {
    float wind = 1.0f;        // force du vent dans l'herbe
    float gust = 1.0f;        // vitesse de défilement des rafales
    float rain = 0.0f;        // part des gouttes affichées (0 = pas de pluie)
    float rainSpeed = 1.0f;   // vitesse de chute
    float rainSize = 1.0f;    // taille des gouttes
    float fog = 1.0f;         // densité du brouillard
    float moon = 1.0f;        // clarté de la lune (nuages)
    float waves = 1.0f;       // hauteur des vagues
    float lightning = 0.0f;   // fréquence des éclairs (0 = aucun)
};

struct WeatherSettings {
    bool enabled = true;
    unsigned int seed = 0;            // 0 = au hasard à chaque lancement
    float transition = 15.0f;         // s pour passer d'un temps à l'autre
    // Poids de chaque temps dans le tirage (ordre de WeatherKind).
    std::array<float, kWeatherKinds> weights{50, 6, 10, 4, 10, 8, 4, 8};
};

// Cycle météo aléatoire. Chaque temps dure un moment (durée tirée au hasard),
// puis on passe en douceur au suivant. Après un temps particulier, on revient
// le plus souvent au petit vent : c'est le temps « normal ».
class Weather {
public:
    void reset(const WeatherSettings& settings, unsigned int seed);
    void update(float dt);

    void skip();                    // passe tout de suite (en fondu) à un autre temps
    void force(WeatherKind kind);   // ce temps, immédiatement, pour longtemps
    void resume(WeatherKind kind);  // ce temps, immédiatement, puis le cycle continue (partie rechargée)

    const WeatherParams& params() const { return params_; }
    float flash() const { return flash_; }   // éclair en cours (0..1)
    WeatherKind current() const { return current_; }
    WeatherKind target() const { return target_; }
    float transitionProgress() const { return inTransition_ ? progress_ : 1.0f; }
    bool inTransition() const { return inTransition_; }
    float timeLeft() const { return timeLeft_; }

    static const char* name(WeatherKind kind);   // nom affiché (sans accents)
    static bool fromName(const std::string& name, WeatherKind& kind);
    static WeatherParams paramsOf(WeatherKind kind);

private:
    float random();   // 0..1
    WeatherKind pickNext();
    void startTransition(WeatherKind next);
    float durationOf(WeatherKind kind);

    WeatherSettings settings_;
    std::uint32_t rng_ = 1;
    WeatherKind current_ = WeatherKind::Calm;
    WeatherKind target_ = WeatherKind::Calm;
    WeatherParams from_, params_;
    bool inTransition_ = false;
    float progress_ = 0.0f;
    float timeLeft_ = 120.0f;
    float nextFlash_ = 5.0f;
    float flashTime_ = 10.0f;
    float flash_ = 0.0f;
};

}  // namespace world
