#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace core {

// Le lore en jeu (assets/data/lore.ini) :
//   - le codex du journal : des entrées (le monde, chaque royaume, chaque
//     foi) qu'on découvre en visitant un lieu, en lisant un livre, en
//     entendant une rumeur, en lisant une inscription ;
//   - les livres, qu'on lit depuis l'inventaire, page après page ;
//   - les rumeurs des habitants selon le royaume et la foi de leur lieu ;
//   - les inscriptions des tombes (épitaphes) et des monuments (des signes
//     que personne ne sait lire).
class Lore {
public:
    struct Entry {
        std::string id, group, title, text;
        std::string realm, faith;   // royaume, foi d'Azgaar qu'elle décrit (places.json)
        std::string place;          // lieu où elle s'apprend en y entrant
        // Rumeurs des habitants de ce royaume (ou de cette foi) : texte, et
        // entrée du codex qu'elle fait connaître (vide : celle-ci).
        std::vector<std::pair<std::string, std::string>> rumors;
    };
    struct Book {
        std::string id, title;
        std::vector<std::string> pages;
        std::vector<std::string> unlocks;   // entrées du codex
    };

    bool load(const std::string& path);

    std::vector<std::string> groups;   // ordre des groupes (Monde, Royaumes, Fois)
    std::vector<Entry> entries;        // par groupe, puis par titre
    std::vector<Book> books;
    float rumorChance = 0.35f;         // part des paroles qui sont une rumeur du royaume ou de la foi
    std::vector<std::string> common;   // entrées dont tout habitant peut dire les rumeurs, où qu'il vive

    // Inscriptions : épitaphe d'une tombe (tirée par sa graine) ; monument :
    // des signes de la langue du jour (tirés par sa graine), puis ce qu'on en
    // comprend, et l'entrée du codex qu'il fait connaître.
    std::string graveTitle, monumentTitle, monumentText, monumentCodex;
    // Après le chapitre translatedAfter (story.ini) : ce que disent les signes, et l'entrée qu'ils font connaître.
    std::string translatedAfter, monumentTranslation, translationCodex;
    std::string epitaph(std::uint32_t seed) const;
    std::string runes(std::uint32_t seed) const;

    int find(const std::string& id) const;   // -1 : inconnue
    // Entrées d'un lieu : celles de son royaume, de sa foi, et de son nom.
    std::vector<int> about(const std::string& realm, const std::string& faith, const std::string& place) const;
    const Book* book(const std::string& id) const;

    // Partie : entrées connues.
    std::vector<bool> known;
    void reset();                  // celles du départ ([codex] start)
    bool learn(int entry);         // true : elle est nouvelle
    int knownCount() const;
    std::vector<std::string> knownIds() const;
    void setKnown(const std::vector<std::string>& ids);

private:
    std::vector<std::string> start_, firstNames_, lastNames_, epitaphs_, runeSigns_;
};

}  // namespace core
