#pragma once

#include <map>
#include <string>

namespace core {

// Lecteur de fichier de réglages très simple :
//
//   # commentaire (ligne entière)
//   [section]
//   cle = valeur
//   texte = "  valeur avec espaces  "
//
// Les guillemets gardent les espaces de début et de fin. Les commentaires
// ne sont reconnus qu'en début de ligne (un # peut être un symbole).
class IniFile {
public:
    bool load(const std::string& path);

    bool has(const std::string& section, const std::string& key) const;
    bool hasSection(const std::string& section) const { return values_.count(section) != 0; }
    std::string text(const std::string& section, const std::string& key, const std::string& fallback) const;
    float number(const std::string& section, const std::string& key, float fallback) const;
    bool flag(const std::string& section, const std::string& key, bool fallback) const;
    // Plusieurs nombres séparés par des espaces : "64 58 46" ; renvoie combien ont été lus.
    int numbers(const std::string& section, const std::string& key, float* out, int maxCount) const;

    const std::string& path() const { return path_; }

private:
    std::string path_;
    std::map<std::string, std::map<std::string, std::string>> values_;
};

}  // namespace core
