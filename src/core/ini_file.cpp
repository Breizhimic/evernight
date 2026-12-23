#include "core/ini_file.h"

#include <cstdlib>
#include <fstream>
#include <sstream>

namespace core {

namespace {

std::string trim(const std::string& s) {
    const size_t begin = s.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return "";
    const size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(begin, end - begin + 1);
}

}  // namespace

bool IniFile::load(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    values_.clear();

    std::string line;
    std::string section;
    bool first = true;
    while (std::getline(file, line)) {
        if (first) {   // marque UTF-8 (BOM) éventuelle en tête de fichier
            if (line.size() >= 3 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
            first = false;
        }
        const std::string t = trim(line);
        if (t.empty() || t[0] == '#' || t[0] == ';') continue;
        if (t.front() == '[' && t.back() == ']') {
            section = trim(t.substr(1, t.size() - 2));
            continue;
        }
        const size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trim(t.substr(0, eq));
        std::string value = trim(t.substr(eq + 1));
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
            value = value.substr(1, value.size() - 2);
        }
        values_[section][key] = value;
    }
    return true;
}

std::vector<std::string> IniFile::sections(const std::string& prefix) const {
    std::vector<std::string> names;
    for (const auto& [name, keys] : values_) {
        if (name.rfind(prefix, 0) == 0) names.push_back(name);
    }
    return names;
}

bool IniFile::has(const std::string& section, const std::string& key) const {
    const auto s = values_.find(section);
    return s != values_.end() && s->second.count(key) > 0;
}

std::string IniFile::text(const std::string& section, const std::string& key, const std::string& fallback) const {
    const auto s = values_.find(section);
    if (s == values_.end()) return fallback;
    const auto k = s->second.find(key);
    return k == s->second.end() ? fallback : k->second;
}

float IniFile::number(const std::string& section, const std::string& key, float fallback) const {
    float v = fallback;
    numbers(section, key, &v, 1);
    return v;
}

bool IniFile::flag(const std::string& section, const std::string& key, bool fallback) const {
    const std::string v = text(section, key, "");
    if (v == "true" || v == "oui" || v == "1") return true;
    if (v == "false" || v == "non" || v == "0") return false;
    return fallback;
}

int IniFile::numbers(const std::string& section, const std::string& key, float* out, int maxCount) const {
    if (!has(section, key)) return 0;
    std::istringstream in(text(section, key, ""));
    int count = 0;
    std::string token;
    while (count < maxCount && in >> token) {
        char* end = nullptr;
        const float v = std::strtof(token.c_str(), &end);
        if (end == token.c_str()) break;
        out[count++] = v;
    }
    return count;
}

std::vector<std::string> splitWords(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> out;
    for (std::string word; in >> word;) out.push_back(word);
    return out;
}

std::vector<std::string> splitBars(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> out;
    for (std::string part; std::getline(in, part, '|');) {
        if (const std::string t = trim(part); !t.empty()) out.push_back(t);
    }
    return out;
}

}  // namespace core
