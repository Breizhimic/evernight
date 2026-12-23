#include "core/audio.h"

#include <algorithm>
#include <cmath>

namespace core {

namespace {

// Groupe -> fichiers : <dossier>/<préfixe>_1.ogg, _2... (jusqu'au premier absent).
struct GroupFiles {
    const char* folder;
    const char* prefix;
};
// Même ordre que Sfx.
constexpr GroupFiles kGroups[static_cast<size_t>(Sfx::Count)] = {
    {"steps", "grass"},       {"steps", "dirt"},          {"steps", "stone"},   {"steps", "snow"},      {"steps", "wood"},
    {"steps", "water"},       {"combat", "swing"},        {"combat", "hit_bone"}, {"combat", "hit_flesh"}, {"combat", "punch"},
    {"combat", "armor"},      {"combat", "block"},        {"combat", "parry"},  {"combat", "burst"},    {"voice", "hero_hurt"},
    {"voice", "hero_pain"},   {"voice", "hero_effort"},   {"voice", "hero_death"}, {"voice", "cultist_hurt"},
    {"voice", "cultist_shout"}, {"voice", "cultist_death"}, {"skeleton", "rattle"}, {"skeleton", "collapse"}, {"wolf", "growl"},
    {"wolf", "bite"},         {"wolf", "hurt"},           {"wolf", "howl"},     {"wolf", "die"},        {"spider", "hiss"},
    {"spider", "hurt"},       {"spider", "leap"},         {"spider", "bite"},   {"spider", "die"},
    {"beast", "grunt"},       {"beast", "squeal"},        {"beast", "roar"},    {"beast", "groan"},     {"beast", "snarl"},
    {"beast", "cry"},         {"farm", "moo"},            {"farm", "bleat"},
    {"items", "chest_lock"},  {"items", "chest_open"},    {"items", "coins"},   {"items", "pickup"},    {"items", "herb"},
    {"items", "drink"},       {"items", "eat"},           {"items", "equip_weapon"}, {"items", "equip_armor"},
    {"ui", "move"},           {"ui", "select"},           {"ui", "back"},       {"ui", "open"},         {"ui", "close"},
    {"ui", "error"},          {"scene", "bell"},        {"scene", "whistle"},
};
// Morceaux : titre, exploration 1 à 3, ville, combat.
constexpr const char* kTrackFiles[6] = {"title", "explore_1", "explore_2", "explore_3", "town", "combat"};
constexpr int kTitle = 0, kExploreFirst = 1, kExploreCount = 3, kTown = 4, kCombat = 5;
constexpr float kMusicFade = 4.0f;   // s
constexpr const char* kAmbiences[static_cast<size_t>(Ambience::Count)] = {"crickets", "wind", "water", "rain", "hooves", "crowd"};

}  // namespace

const char* Audio::name(Sfx sfx) {
    static std::array<std::string, static_cast<size_t>(Sfx::Count)> names;
    std::string& n = names[static_cast<size_t>(sfx)];
    if (n.empty()) n = std::string(kGroups[static_cast<size_t>(sfx)].folder) + "_" + kGroups[static_cast<size_t>(sfx)].prefix;
    return n.c_str();
}

const char* Audio::name(Ambience ambience) { return kAmbiences[static_cast<size_t>(ambience)]; }

bool Audio::load(const std::string& dir, bool device) {
    unload();
    if (device) {
        InitAudioDevice();
        device_ = IsAudioDeviceReady();
        if (!device_) TraceLog(LOG_WARNING, "AUDIO: no audio device, the game stays silent");
    }
    int count = 0;
    for (size_t g = 0; g < groups_.size(); ++g) {
        for (int i = 1;; ++i) {
            const std::string path = dir + kGroups[g].folder + "/" + kGroups[g].prefix + "_" + std::to_string(i) + ".ogg";
            if (!FileExists(path.c_str())) break;
            Variant v;
            if (device_) {
                v.voices[0] = LoadSound(path.c_str());
                for (int k = 1; k < kVoices; ++k) v.voices[static_cast<size_t>(k)] = LoadSoundAlias(v.voices[0]);
            }
            groups_[g].variants.push_back(v);
            ++count;
        }
    }
    for (size_t a = 0; a < loops_.size(); ++a) {
        const std::string path = dir + "ambience/" + kAmbiences[a] + ".ogg";
        loaded_[a] = FileExists(path.c_str());
        pitch_[a] = 1.0f;
        if (!loaded_[a] || !device_) continue;
        loops_[a] = LoadMusicStream(path.c_str());
        loops_[a].looping = true;
        SetMusicVolume(loops_[a], 0.0f);
        PlayMusicStream(loops_[a]);
    }
    for (size_t t = 0; t < tracks_.size(); ++t) {
        const std::string path = dir + "music/" + kTrackFiles[t] + ".ogg";
        tracks_[t] = Track{};
        tracks_[t].loaded = FileExists(path.c_str());
        if (!tracks_[t].loaded || !device_) continue;
        tracks_[t].stream = LoadMusicStream(path.c_str());
        // Titre, ville, combat : en boucle ; exploration : un morceau puis un silence.
        tracks_[t].stream.looping = static_cast<int>(t) == kTitle || static_cast<int>(t) == kTown || static_cast<int>(t) == kCombat;
    }
    mood_ = Mood::None;
    current_ = lastExplore_ = -1;
    TraceLog(LOG_INFO, "AUDIO: %d effects, %s", count, device_ ? "device open" : "silent");
    return true;
}

void Audio::unload() {
    for (Group& g : groups_) {
        if (device_) {
            for (Variant& v : g.variants) {
                for (int k = kVoices - 1; k >= 1; --k) UnloadSoundAlias(v.voices[static_cast<size_t>(k)]);
                UnloadSound(v.voices[0]);
            }
        }
        g.variants.clear();
        g.last = -1;
    }
    for (Track& t : tracks_) {
        if (device_ && t.loaded) UnloadMusicStream(t.stream);
        t = Track{};
    }
    for (size_t a = 0; a < loops_.size(); ++a) {
        if (device_ && loaded_[a]) UnloadMusicStream(loops_[a]);
        loaded_[a] = false;
        target_[a] = level_[a] = 0.0f;
    }
    if (device_) CloseAudioDevice();
    device_ = false;
}

void Audio::setVolumes(float master, float music, float effects, float ambience, float creatures) {
    master_ = std::clamp(master, 0.0f, 1.0f);
    music_ = std::clamp(music, 0.0f, 1.0f);
    effects_ = std::clamp(effects, 0.0f, 1.0f);
    ambience_ = std::clamp(ambience, 0.0f, 1.0f);
    creatures_ = std::clamp(creatures, 0.0f, 1.0f);
}

unsigned int Audio::nextRandom() {
    // Petit générateur xorshift.
    random_ ^= random_ << 13;
    random_ ^= random_ >> 17;
    random_ ^= random_ << 5;
    return random_;
}

void Audio::play(Sfx sfx, float volume, float pan, float pitch) {
    Group& g = groups_[static_cast<size_t>(sfx)];
    if (g.variants.empty()) return;
    // Variante au hasard, pas la même que la dernière.
    nextRandom();
    const int n = static_cast<int>(g.variants.size());
    int pick = static_cast<int>(random_ % static_cast<unsigned int>(n));
    if (n > 1 && pick == g.last) pick = (pick + 1) % n;
    g.last = pick;
    ++plays_[static_cast<size_t>(sfx)];
    if (!device_) return;
    const float vary = 0.94f + 0.12f * static_cast<float>((random_ >> 8) & 0xff) / 255.0f;   // ±6 %
    // Une voix libre de cette variante (sinon la première : elle reprend).
    Variant& v = g.variants[static_cast<size_t>(pick)];
    Sound* free = &v.voices[0];
    for (Sound& voice : v.voices) {
        if (!IsSoundPlaying(voice)) {
            free = &voice;
            break;
        }
    }
    Sound& s = *free;
    const bool creature = sfx >= Sfx::CultistHurt && sfx <= Sfx::SheepBleat;   // groupes des créatures (ordre de Sfx)
    SetSoundVolume(s, std::clamp(volume, 0.0f, 1.0f) * (creature ? creatures_ : effects_) * master_);
    SetSoundPan(s, std::clamp(pan, -1.0f, 1.0f));   // raylib 6 : -1 gauche, 0 milieu, 1 droite
    SetSoundPitch(s, pitch * vary);
    PlaySound(s);
}

void Audio::playAt(Sfx sfx, float x, float z, float volume, float range, float pitch) {
    const float dx = x - listenerX_, d = std::hypot(dx, z - listenerZ_);
    if (d >= range) return;
    const float fade = 1.0f - d / range;
    play(sfx, volume * fade * fade, 0.7f * std::clamp(dx / 12.0f, -1.0f, 1.0f), pitch);
}

void Audio::setAmbience(Ambience ambience, float level) { target_[static_cast<size_t>(ambience)] = std::clamp(level, 0.0f, 1.0f); }

void Audio::setAmbiencePitch(Ambience ambience, float pitch) { pitch_[static_cast<size_t>(ambience)] = std::clamp(pitch, 0.5f, 2.0f); }

void Audio::startTrack(int track) {
    // Le morceau voulu monte, les autres descendent (fondu croisé).
    current_ = track;
    for (int t = 0; t < kTracks; ++t) tracks_[static_cast<size_t>(t)].target = t == track ? 1.0f : 0.0f;
    if (track < 0) return;
    Track& tr = tracks_[static_cast<size_t>(track)];
    if (device_ && tr.loaded && !tr.playing) {
        // Exploration : on repart du début ; titre, ville, combat : on reprend où on en était.
        const bool explore = track >= kExploreFirst && track < kExploreFirst + kExploreCount;
        if (explore && tr.paused) {   // arrêtée, pas en pause : raylib la croirait finie si elle l'était pendant son fondu
            StopMusicStream(tr.stream);
            tr.paused = false;
        }
        if (tr.paused) ResumeMusicStream(tr.stream);
        else PlayMusicStream(tr.stream);
        tr.playing = true;
        tr.paused = false;
    }
    TraceLog(LOG_INFO, "MUSIC: %s", kTrackFiles[track]);
}

void Audio::setMood(Mood mood) {
    if (mood == mood_) return;
    mood_ = mood;
    switch (mood) {
        case Mood::None: startTrack(-1); break;
        case Mood::Title: startTrack(kTitle); break;
        case Mood::Town: startTrack(kTown); break;
        case Mood::Combat: startTrack(kCombat); break;
        case Mood::Explore:
            // Après le titre, une ville ou un combat : un court silence, puis un morceau.
            startTrack(-1);
            silence_ = 3.0f;
            break;
    }
}

void Audio::updateMusic(float dt) {
    if (mood_ == Mood::Explore) {
        // Morceau fini (ou silence en cours) : silence, puis le suivant.
        const bool ended = current_ >= 0 && (!device_ || !tracks_[static_cast<size_t>(current_)].loaded
                                                 ? false
                                                 : !IsMusicStreamPlaying(tracks_[static_cast<size_t>(current_)].stream));
        if (ended) {
            Track& done = tracks_[static_cast<size_t>(current_)];
            StopMusicStream(done.stream);   // la prochaine fois : du début
            done.playing = done.paused = false;
            done.gain = 0.0f;
            startTrack(-1);
            silence_ = 20.0f + 40.0f * static_cast<float>(nextRandom() % 1000U) / 1000.0f;
        } else if (current_ < 0) {
            silence_ -= dt;
            if (silence_ <= 0.0f) {
                int pick = kExploreFirst + static_cast<int>(nextRandom() % static_cast<unsigned int>(kExploreCount));
                if (pick == lastExplore_) pick = kExploreFirst + (pick - kExploreFirst + 1) % kExploreCount;
                lastExplore_ = pick;
                startTrack(pick);
            }
        }
    }
    const float step = dt / kMusicFade;
    for (Track& t : tracks_) {
        t.gain = t.target > t.gain ? std::min(t.gain + step, t.target) : std::max(t.gain - step, t.target);
        if (!device_ || !t.loaded || !t.playing) continue;
        SetMusicVolume(t.stream, t.gain * music_ * master_);
        UpdateMusicStream(t.stream);
        if (t.gain <= 0.0f && t.target <= 0.0f) {   // éteint : en pause (le titre et la ville gardent leur place)
            PauseMusicStream(t.stream);
            t.playing = false;
            t.paused = true;
        }
    }
}

void Audio::update(float dt) {
    updateMusic(dt);
    // Fondu : ~1,5 s pour passer d'un niveau à l'autre.
    const float k = 1.0f - std::exp(-2.0f * dt);
    for (size_t a = 0; a < loops_.size(); ++a) {
        level_[a] += (target_[a] - level_[a]) * k;
        if (!device_ || !loaded_[a]) continue;
        SetMusicVolume(loops_[a], level_[a] * ambience_ * master_);
        SetMusicPitch(loops_[a], pitch_[a]);
        UpdateMusicStream(loops_[a]);
    }
}

}  // namespace core
