#pragma once

#include "world/places.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace world {

class Island;
class PropGrid;

// Marchand : debout près du centre d'une ville ou d'une maison de
// marchands, ou à son bâtiment de métier (forgeron près de l'enclume,
// aubergiste et prêtre devant la porte, marchand d'étal au bout de son
// étal), tourné vers le sud (vers la caméra). Il ne bouge pas. Son
// apparence, son titre, son stock (objet, nombre) et son or sont remplis par
// l'appelant au chargement ; la partie garde ceux des marchands avec qui on
// a commercé (retrouvés par leur graine).
struct Merchant {
    std::string place;       // nom du lieu
    Trade trade = Trade::None;   // bâtiment de métier (None : marchand de la ville)
    std::string kind;        // sorte de stock (forge, inn, chapel, herbalist... ; vide : marchand de la ville)
    float x = 0.0f, z = 0.0f, heading = 0.0f;
    int look = 0;            // apparence : rôdeur, barbare, mage, voleur
    std::uint32_t seed = 0;  // graine (même tirage à chaque chargement)
    std::string title = "Marchand";              // écran d'échange
    std::string talk = "parler au marchand";     // invite (Interagir)
    int gold = 0;
    std::vector<std::pair<std::string, int>> stock;
    bool traded = false;     // on a commercé avec lui (son stock est sauvegardé)
    int land = -1;           // passeur : sa terre (île, continent), même numéro : on y va à pied
    int walker = -1;         // colporteur : l'habitant (voyageur des routes) dont il prend la place à chaque image
};

class Merchants {
public:
    static constexpr float kRadius = 0.4f;   // m : emprise au sol (le joueur ne le traverse pas)

    // Un marchand par lieu de ces sortes (capital, city, merchant-houses),
    // sur une place libre (ni maison, ni tronc, ni rocher, ni eau, ni pente
    // raide) au plus près du centre du lieu (sa graine vient de la position
    // d'origine du lieu) ; puis un par forge, auberge, chapelle et étal
    // (PropGrid::workshops), s'il y a de la place. Un passeur (kind
    // « ferry ») au bout de chaque quai sur la mer, sur la rive.
    void place(const Island& island, const PropGrid* props, const std::vector<Place>& places);

    // Le plus proche à moins de `reach` m, ou -1.
    int nearest(float x, float z, float reach) const;
    // Terre (île, continent) de ce point, même numéro que Merchant::land ;
    // -1 : en mer, ou une terre sans passeur.
    int landAt(float x, float z) const;
    // Pour aller d'une terre à une autre : le passeur à voir (-1 : même terre,
    // ou pas de passage) et le quai où lui demander d'aller.
    int ferryToward(float x, float z, float goalX, float goalZ, int& quay) const;
    std::vector<Merchant>& all() { return merchants_; }
    const std::vector<Merchant>& all() const { return merchants_; }

private:
    std::vector<Merchant> merchants_;
    // Terre de chaque case de kLandCell m (< 0 : eau, ou terre sans passeur).
    static constexpr float kLandCell = 20.0f;
    std::vector<int> lands_;
    float landX0_ = 0.0f, landZ0_ = 0.0f;
    int landW_ = 0;
};

}  // namespace world
