#include "world/weather.h"

#include "world/noise.h"

#include <algorithm>
#include <cmath>

namespace world {

namespace {

struct KindInfo {
    const char* name;
    float minDuration, maxDuration;   // s
    WeatherParams params;
};

// Ordre = WeatherKind.
//                 nom            durée (s)    vent  rafale pluie vitesse taille brouil. lune  vagues éclairs
const KindInfo kKinds[kWeatherKinds] = {
    {"petit vent",   90, 180, {1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f}},
    {"calme plat",   40,  90, {0.2f, 0.5f, 0.0f, 1.0f, 1.0f, 0.7f, 1.3f, 0.35f, 0.0f}},
    {"vent fort",    30,  70, {2.2f, 1.7f, 0.0f, 1.0f, 1.0f, 0.8f, 0.9f, 1.8f, 0.0f}},
    {"tempete",      20,  40, {3.6f, 2.4f, 0.0f, 1.0f, 1.0f, 0.9f, 0.8f, 2.6f, 0.0f}},
    {"bruine",       40,  90, {0.9f, 0.9f, 0.35f, 0.55f, 0.6f, 1.6f, 0.6f, 1.0f, 0.0f}},
    {"pluie",        40,  90, {1.4f, 1.2f, 0.75f, 1.0f, 1.0f, 1.4f, 0.5f, 1.3f, 0.0f}},
    {"orage",        30,  60, {2.8f, 2.0f, 1.0f, 1.3f, 1.2f, 1.5f, 0.35f, 2.4f, 1.0f}},
    {"brouillard",   50, 100, {0.4f, 0.6f, 0.0f, 1.0f, 1.0f, 4.0f, 0.7f, 0.6f, 0.0f}},
};

WeatherParams lerp(const WeatherParams& a, const WeatherParams& b, float t) {
    auto mix = [t](float x, float y) { return x + (y - x) * t; };
    return WeatherParams{mix(a.wind, b.wind), mix(a.gust, b.gust), mix(a.rain, b.rain), mix(a.rainSpeed, b.rainSpeed),
                         mix(a.rainSize, b.rainSize), mix(a.fog, b.fog), mix(a.moon, b.moon), mix(a.waves, b.waves),
                         mix(a.lightning, b.lightning)};
}

}  // namespace

const char* Weather::name(WeatherKind kind) {
    return kKinds[static_cast<int>(kind)].name;
}

bool Weather::fromName(const std::string& text, WeatherKind& kind) {
    // Noms courts acceptés en ligne de commande.
    static const char* const kShort[kWeatherKinds] = {"calme", "plat", "vent", "tempete", "bruine", "pluie", "orage",
                                                       "brouillard"};
    for (int i = 0; i < kWeatherKinds; ++i) {
        if (text == kShort[i] || text == kKinds[i].name) {
            kind = static_cast<WeatherKind>(i);
            return true;
        }
    }
    return false;
}

WeatherParams Weather::paramsOf(WeatherKind kind) {
    return kKinds[static_cast<int>(kind)].params;
}

float Weather::random() {
    rng_ = hash32(rng_ + 0x9e3779b9U);
    return unitFloat(rng_);
}

float Weather::durationOf(WeatherKind kind) {
    const KindInfo& k = kKinds[static_cast<int>(kind)];
    return k.minDuration + (k.maxDuration - k.minDuration) * random();
}

WeatherKind Weather::pickNext() {
    // Après un temps particulier, retour au petit vent 2 fois sur 3.
    if (current_ != WeatherKind::Calm && random() < 0.65f) return WeatherKind::Calm;
    float total = 0.0f;
    for (int i = 0; i < kWeatherKinds; ++i) {
        if (static_cast<WeatherKind>(i) != current_) total += std::max(settings_.weights[static_cast<size_t>(i)], 0.0f);
    }
    float pick = random() * total;
    for (int i = 0; i < kWeatherKinds; ++i) {
        if (static_cast<WeatherKind>(i) == current_) continue;
        pick -= std::max(settings_.weights[static_cast<size_t>(i)], 0.0f);
        if (pick <= 0.0f) return static_cast<WeatherKind>(i);
    }
    return WeatherKind::Calm;
}

void Weather::reset(const WeatherSettings& settings, unsigned int seed) {
    settings_ = settings;
    rng_ = hash32(seed * 2654435761U + 17U);
    current_ = target_ = WeatherKind::Calm;
    params_ = from_ = paramsOf(current_);
    inTransition_ = false;
    timeLeft_ = durationOf(current_);
    flash_ = 0.0f;
    flashTime_ = 10.0f;
    nextFlash_ = 5.0f;
}

void Weather::startTransition(WeatherKind next) {
    from_ = params_;   // on part de l'état actuel, même en plein fondu
    target_ = next;
    inTransition_ = true;
    progress_ = 0.0f;
}

void Weather::skip() {
    WeatherKind next = pickNext();
    if (next == current_) next = WeatherKind::Calm;
    startTransition(next);
}

void Weather::force(WeatherKind kind) {
    current_ = target_ = kind;
    params_ = from_ = paramsOf(kind);
    inTransition_ = false;
    timeLeft_ = 1e9f;   // ne change plus tout seul
}

void Weather::resume(WeatherKind kind) {
    current_ = target_ = kind;
    params_ = from_ = paramsOf(kind);
    inTransition_ = false;
    timeLeft_ = durationOf(kind);   // puis le cycle reprend
}

void Weather::update(float dt) {
    if (settings_.enabled) {
        if (inTransition_) {
            progress_ += dt / std::max(settings_.transition, 0.1f);
            const float t = std::min(progress_, 1.0f);
            params_ = lerp(from_, paramsOf(target_), t * t * (3.0f - 2.0f * t));   // fondu doux
            if (progress_ >= 1.0f) {
                inTransition_ = false;
                current_ = target_;
                timeLeft_ = durationOf(current_);
            }
        } else {
            timeLeft_ -= dt;
            if (timeLeft_ <= 0.0f) startTransition(pickNext());
        }
    }

    // Éclairs : à intervalles irréguliers quand il y a de l'orage ; chaque
    // éclair = deux lueurs rapprochées (l'œil les perçoit comme un flash).
    flashTime_ += dt;
    if (params_.lightning > 0.05f) {
        nextFlash_ -= dt;
        if (nextFlash_ <= 0.0f) {
            flashTime_ = 0.0f;
            nextFlash_ = (3.0f + 9.0f * random()) / params_.lightning;
        }
    }
    const float a = flashTime_ / 0.05f;
    const float b = (flashTime_ - 0.18f) / 0.06f;
    flash_ = std::max(std::exp(-a * a), 0.7f * std::exp(-b * b)) * std::min(params_.lightning, 1.0f);
    if (flashTime_ > 0.6f) flash_ = 0.0f;
}

}  // namespace world
