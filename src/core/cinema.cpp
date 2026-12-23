#include "core/cinema.h"

#include "core/ini_file.h"

#include <algorithm>

namespace core {

bool Cinema::load(const std::string& path) {
    scenes_.clear();
    IniFile ini;
    if (!ini.load(path)) return false;
    for (const std::string& section : ini.sections("scene.")) {
        std::vector<Shot> shots;
        for (int n = 1; ini.has(section, "shot" + std::to_string(n) + ".seconds"); ++n) {
            const std::string k = "shot" + std::to_string(n) + ".";
            Shot s;
            s.at = ini.text(section, k + "at", s.at);
            float pair[2] = {0.0f, 0.0f};
            if (ini.numbers(section, k + "offset", pair, 2) == 2) {
                s.dx = pair[0];
                s.dz = pair[1];
            }
            if (ini.numbers(section, k + "pan", pair, 2) == 2) {
                s.panX = pair[0];
                s.panZ = pair[1];
            }
            s.zoom = ini.number(section, k + "zoom", s.zoom);
            s.seconds = std::max(ini.number(section, k + "seconds", s.seconds), 2.0f * kFade + 0.5f);
            s.text = ini.text(section, k + "text", "");
            s.bell = ini.text(section, k + "sound", "") == "bell";
            shots.push_back(s);
        }
        if (!shots.empty()) scenes_[section.substr(6)] = std::move(shots);
    }
    return !scenes_.empty();
}

bool Cinema::start(const std::string& id) {
    const auto it = scenes_.find(id);
    if (it == scenes_.end()) return false;
    shots_ = &it->second;
    index_ = -1;
    time_ = total_ = 0.0f;
    return true;
}

bool Cinema::update(float dt) {
    if (!playing()) return false;
    time_ += dt;
    total_ += dt;
    const float length = index_ < 0 ? kFade : shot().seconds;
    if (time_ < length) return false;
    time_ = 0.0f;
    if (++index_ >= static_cast<int>(shots_->size())) {
        stop();
        return false;
    }
    return true;
}

float Cinema::progress() const {
    if (!inShot()) return 0.0f;
    const float t = std::clamp(time_ / shot().seconds, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float Cinema::black() const {
    if (!playing()) return 0.0f;
    if (index_ < 0) return std::clamp(time_ / kFade, 0.0f, 1.0f);
    const float in = 1.0f - std::clamp(time_ / kFade, 0.0f, 1.0f);
    const float out = std::clamp((time_ - (shot().seconds - kFade)) / kFade, 0.0f, 1.0f);
    return std::max(in, out);
}

float Cinema::bars() const { return playing() ? std::clamp(total_ / kFade, 0.0f, 1.0f) : 0.0f; }

int Cinema::typed() const { return inShot() ? static_cast<int>(std::max(time_ - kFade, 0.0f) * kTypeRate) : 0; }

float Cinema::textAlpha() const {
    if (!inShot()) return 0.0f;
    return 1.0f - std::clamp((time_ - (shot().seconds - kFade)) / kFade, 0.0f, 1.0f);
}

}  // namespace core
