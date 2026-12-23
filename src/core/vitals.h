#pragma once

namespace core {

// Vie, mana, endurance du joueur.
//  - Vie : baisse sous les coups des ennemis ; les objets la rendent.
//  - Mana : dépensée par la cloche à main ; se recharge lentement.
//  - Endurance : se vide pendant un effort (courir, nager vite, galoper,
//    ramer fort), se recharge au repos après une courte pause ; à zéro, on
//    est essoufflé : plus de course jusqu'à en avoir récupéré un tiers.
struct Vitals {
    float health = 100.0f, healthMax = 100.0f;
    float mana = 100.0f, manaMax = 100.0f;
    float stamina = 100.0f, staminaMax = 100.0f;
    bool exhausted = false;

    // effort : endurance dépensée par seconde (0 = au repos).
    void update(float dt, float effort) {
        if (effort > 0.0f) {
            stamina -= effort * dt;
            rest_ = 0.0f;
        } else {
            rest_ += dt;
            if (rest_ > 0.8f) stamina += 14.0f * dt;   // points par seconde, après une pause
        }
        if (stamina <= 0.0f) {
            stamina = 0.0f;
            exhausted = true;
        }
        if (stamina >= staminaMax) stamina = staminaMax;
        if (exhausted && stamina >= staminaMax / 3.0f) exhausted = false;
        mana += 1.2f * dt;
        if (mana > manaMax) mana = manaMax;
    }

    // Effort d'un coup (attaque, saut) : endurance retirée d'un bloc.
    void spend(float amount) {
        stamina -= amount;
        rest_ = 0.0f;
        if (stamina <= 0.0f) {
            stamina = 0.0f;
            exhausted = true;
        }
    }

    float rest_ = 0.0f;   // s depuis le dernier effort
};

}  // namespace core
