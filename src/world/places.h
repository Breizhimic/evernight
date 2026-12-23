#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace world {

// Lieu de la carte (places.json, écrit par tools/azgaar_import.py puis
// modifiable à la main) : ville, fort, lieu remarquable...
struct Place {
    std::string name;
    std::string kind;     // capital, city, town, village, fort, ou type de lieu remarquable
    float x = 0.0f, z = 0.0f;   // m
    bool port = false;          // ville portuaire (barques plus nombreuses sur la rive, quai)
    bool walls = false;         // ville fortifiée (enceinte)
    float population = 0.0f;    // habitants selon Azgaar (villes)
    float radius = 0.0f;        // m : rayon de la ville (clairière), fixé au chargement ; 0 = pas une ville
    int tier = -1;              // ville : 0 hameau, 1 bourg, 2 grande ville, 3 fort ; -1 = pas une ville
    // Position lue dans places.json, gardée si le lieu est déplacé (devant
    // la porte de son bâtiment) : les graines qui en dépendent (marchands
    // sauvegardés) restent les mêmes.
    float originX = 0.0f, originZ = 0.0f;
    // Royaume et foi d'Azgaar (tools/place_realms.py) : « Salnerland »,
    // « Bolested Religion » ; vides en terres neutres.
    std::string realm, faith;
};

// Lit places.json. Format attendu : un objet JSON par ligne (celui du script
// d'import) ; seules les clés name, kind, x, z, port, walls, population,
// realm et faith sont lues.
std::vector<Place> loadPlaces(const std::string& path);

// Ce qu'on trouve à un lieu, selon sa sorte : une ville (maisons autour
// d'une place), ou le décor d'un lieu remarquable. None : rien de visible
// (rencontre, mirage, monstre marin, cirque...) : le lieu n'est pas gardé.
// Spring : la source d'une rivière (pas un lieu d'Azgaar).
enum class Site : std::uint8_t { None, Town, Hall, Lighthouse, Ruin, Graves, Camp, Mine, Cave, Statue, Spring };
Site siteOf(const std::string& kind);
// Bâtiment de métier d'une ville (enseigne au-dessus de la porte) : auberge,
// forge, chapelle, écurie, et les lieux d'Azgaar dans une ville (auberge,
// guilde, maison de marchands, douane, bibliothèque, à leur nom) ; étal de
// marché sur la place ; mausolée (nécropole) ; tente (repaire).
enum class Trade : std::uint8_t { None, Inn, Forge, Chapel, Stable, Guild, Market, Customs, Library, Stall, Tomb, Tent };
// Bâtiment d'un lieu d'Azgaar (auberge, guilde...) ; None si ce n'en est pas un.
Trade hallTrade(const std::string& kind);
// Lieu habité (ville, auberge, maison de marchands...) : pas de camp
// d'ennemis autour.
inline bool inhabited(Site site) { return site == Site::Town || site == Site::Hall || site == Site::Lighthouse; }
// Lieu gardé par un camp d'ennemis (nombre ; 0 = aucun) : nécropole,
// donjon, ruines, champ de bataille, repaire de brigands.
int guards(const std::string& kind);
// Une ville (ou un village, un fort) à moins de `distance` m de (x, z),
// comptés depuis son bord (Place::radius) ?
bool nearTown(const std::vector<Place>& places, float x, float z, float distance);

// Lieu de ce nom (sans tenir compte des majuscules), ou nullptr.
const Place* findPlace(const std::vector<Place>& places, const std::string& name);

}  // namespace world
