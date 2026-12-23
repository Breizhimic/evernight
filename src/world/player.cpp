#include "world/player.h"

#include "world/angles.h"
#include "world/island.h"
#include "world/prop_grid.h"

#include <algorithm>
#include <cmath>

namespace world {

namespace {

constexpr float kAcceleration = 10.0f;   // rapidité à atteindre la vitesse voulue (1/s)
constexpr float kTurnRate = 12.0f;       // rapidité à se tourner (1/s)

}  // namespace

void Player::spawn(float x, float z) {
    x_ = x;
    z_ = z;
    vx_ = vz_ = 0.0f;
    y_ = vy_ = 0.0f;
    airborne_ = false;
    swimming_ = false;
    dashTime_ = kDashTime;
}

void Player::dash(float dx, float dz) {
    facing_ = dashDirection_ = std::atan2(dx, dz);
    dashTime_ = 0.0f;
}

void Player::carry(float x, float y, float z, float facing, float vx, float vz) {
    x_ = x;
    y_ = y;
    z_ = z;
    facing_ = facing;
    vx_ = vx;
    vz_ = vz;
    vy_ = 0.0f;
    airborne_ = false;
    swimming_ = false;
    dashTime_ = kDashTime;
    events_ = PlayerEvents{};
    landTime_ = 10.0f;
}

float Player::speed() const {
    return std::sqrt(vx_ * vx_ + vz_ * vz_);
}

namespace {
// Distance (m) au-delà de la rive ; 0 sur la terre et sur un pont.
float waterDistance(const Island& island, float x, float z) {
    const float d = island.coastDistance(x, z);
    if (d <= 0.0f || island.bridgeAt(x, z, nullptr)) return 0.0f;   // sur un pont : au sec
    return d;
}
}  // namespace

float Player::distanceIntoWater(const Island& island) const {
    return waterDistance(island, x_, z_);
}

namespace {
// Profondeur relative (0 au rivage, 1 à la limite praticable) : le fond
// descend vite près du bord puis plus doucement (courbe en racine).
float depthFraction(float distance, float wadeDistance) {
    if (wadeDistance <= 0.0f) return 0.0f;
    return std::pow(std::min(distance / wadeDistance, 1.0f), 0.7f);
}
}  // namespace

float Player::sink(const Island& island) const {
    return sinkMax * depthFraction(distanceIntoWater(island), wadeDistance);
}

float Player::groundHeight(float x, float z, const Island& island) const {
    // Relief (colline), puis dans l'eau les pieds s'enfoncent : le « sol » est
    // plus bas, jusqu'à sinkMax (à la taille) à la limite de la bande praticable.
    // Sur un pont : le tablier.
    float deck = 0.0f;
    if (island.bridgeAt(x, z, &deck)) return std::max(deck, island.heightAt(x, z));
    return island.heightAt(x, z) - sinkMax * depthFraction(waterDistance(island, x, z), wadeDistance);
}

bool Player::walkable(float x, float z, const Island& island) const {
    // On peut marcher sur la terre et dans la bande d'eau peu profonde, mais
    // pas sur une pente trop raide (falaise) : on la longe. Ponts : toujours.
    // Plus loin dans l'eau, on nage, jusqu'au bord de la carte.
    if (island.bridgeAt(x, z, nullptr)) return true;
    if (waterDistance(island, x, z) > wadeDistance) {
        const Bounds b = island.bounds();
        return x > b.x0 + 2.0f && x < b.x1 - 2.0f && z > b.z0 + 2.0f && z < b.z1 - 2.0f;
    }
    if (island.slopeAt(x, z) <= kMaxWalkSlope) return true;
    // Poussé sur une pente trop raide : il peut en redescendre.
    return island.slopeAt(x_, z_) > kMaxWalkSlope && island.heightAt(x, z) < island.heightAt(x_, z_);
}

void Player::update(const MoveIntent& intent, float dt, const Island& island, const PropGrid& props) {
    events_ = PlayerEvents{};
    // Vitesse voulue : direction de l'intention (longueur max 1) x vitesse.
    float ix = intent.x;
    float iz = intent.z;
    const float len = std::sqrt(ix * ix + iz * iz);
    if (len > 1.0f) {
        ix /= len;
        iz /= len;
    }
    // Nage : au-delà de la bande où l'on a pied (un peu de marge pour ne pas
    // basculer sans cesse à la limite). Pas de changement en plein saut.
    const float into = distanceIntoWater(island);
    if (!airborne_) swimming_ = swimming_ ? into > 0.9f * wadeDistance : into > wadeDistance;
    // Dans l'eau, on avance moins vite, et de moins en moins vite en
    // s'enfonçant (de 75 % au bord à 35 % à la taille). À la nage : vitesse
    // propre, et plus d'inertie (on glisse, on met du temps à tourner).
    const float depth = depthFraction(into, wadeDistance);
    const float inWater = into > 0.0f ? 0.75f - 0.4f * depth : 1.0f;
    const float maxSpeed = swimming_ ? (intent.run ? kSwimFastSpeed : kSwimSpeed) : (intent.run ? kRunSpeed : kWalkSpeed) * inWater;

    // La vitesse rejoint la vitesse voulue en douceur (accélération et
    // freinage progressifs, sans à-coups). En l'air, on dirige beaucoup
    // moins : l'élan du décollage domine.
    const float k = smoothFactor(kAcceleration * (airborne_ ? 0.15f : (swimming_ ? 0.3f : 1.0f)), dt);
    vx_ += (ix * maxSpeed - vx_) * k;
    vz_ += (iz * maxSpeed - vz_) * k;
    // Esquive : vitesse imposée, vive au départ, à celle de la marche à l'arrivée.
    if (swimming_) dashTime_ = kDashTime;
    if (dashing()) {
        const float t = dashProgress(), v = (8.0f - 5.5f * t * t) * inWater;
        vx_ = std::sin(dashDirection_) * v;
        vz_ = std::cos(dashDirection_) * v;
        dashTime_ += dt;
    }

    // Déplacement avec glissement : si le pas complet mène dans l'eau, on
    // essaie chaque axe séparément (on longe la côte au lieu de s'arrêter).
    const float nx = x_ + vx_ * dt;
    const float nz = z_ + vz_ * dt;
    if (walkable(nx, nz, island)) {
        x_ = nx;
        z_ = nz;
    } else if (walkable(nx, z_, island)) {
        x_ = nx;
        vz_ = 0.0f;
    } else if (walkable(x_, nz, island)) {
        z_ = nz;
        vx_ = 0.0f;
    } else {
        vx_ = vz_ = 0.0f;
    }

    // Rochers et colonnes : si le joueur entre dans une emprise (cercle au
    // sol), il est repoussé jusqu'au bord et perd la part de vitesse dirigée
    // vers l'objet. Il garde la part tangente : il glisse autour.
    // Seuls les objets proches sont testés (grille spatiale).
    for (int pass = 0; pass < 2; ++pass) {
        props.forEachNear(x_, z_, kRadius + 0.5f, [&](const Prop& p) {
            const float dx = x_ - p.x;
            const float dz = z_ - p.z;
            if (p.kind == PropKind::Building) {
                // Rectangle : repoussé par le côté le plus proche ; on garde la
                // vitesse le long du mur (on le longe).
                const float ex = p.halfX + kRadius, ez = p.halfZ + kRadius;
                if (std::fabs(dx) >= ex || std::fabs(dz) >= ez) return;
                if (ex - std::fabs(dx) < ez - std::fabs(dz)) {
                    x_ = p.x + (dx < 0.0f ? -ex : ex);
                    if (vx_ * dx < 0.0f) vx_ = 0.0f;
                } else {
                    z_ = p.z + (dz < 0.0f ? -ez : ez);
                    if (vz_ * dz < 0.0f) vz_ = 0.0f;
                }
                return;
            }
            if (collisionRadius(p) <= 0.0f) return;   // s'enjambe (tronc couché)
            const float minDist = collisionRadius(p) + kRadius;
            const float dist2 = dx * dx + dz * dz;
            if (dist2 >= minDist * minDist) return;
            const float dist = std::sqrt(dist2);
            const float nx2 = dist > 1e-4f ? dx / dist : 1.0f;   // normale sortante
            const float nz2 = dist > 1e-4f ? dz / dist : 0.0f;
            x_ = p.x + nx2 * minDist;
            z_ = p.z + nz2 * minDist;
            const float inward = vx_ * nx2 + vz_ * nz2;
            if (inward < 0.0f) {
                vx_ -= inward * nx2;
                vz_ -= inward * nz2;
            }
        });
    }

    // Saut : vitesse verticale au décollage, puis gravité. On retombe sur le
    // sol du point d'arrivée (plus bas dans l'eau).
    // À la nage : les pieds swimDepth sous la surface ; dans l'eau, la
    // hauteur suit en douceur (entrée et sortie de la nage sans à-coup).
    const bool deep = waterDistance(island, x_, z_) > wadeDistance;
    const float ground = swimming_ || (airborne_ && deep) ? island.waterLevelAt(x_, z_) - swimDepth : groundHeight(x_, z_, island);
    // Pas de saut quand l'eau monte au-delà des genoux (mi-profondeur).
    if (!airborne_ && !swimming_ && intent.jump && depthFraction(waterDistance(island, x_, z_), wadeDistance) < 0.5f) {
        airborne_ = true;
        airTime_ = 0.0f;
        vy_ = kJumpSpeed * (sink(island) > 0.05f ? 0.85f : 1.0f);   // moins haut depuis l'eau
        events_.jumped = true;
    }
    if (airborne_) {
        airTime_ += dt;
        vy_ -= kGravity * dt;
        y_ += vy_ * dt;
        if (y_ <= ground) {
            events_.landed = true;
            events_.landingSpeed = -vy_;
            y_ = ground;
            vy_ = 0.0f;
            airborne_ = false;
            landTime_ = 0.0f;
        }
    } else if (waterDistance(island, x_, z_) > 0.0f) {
        y_ += (ground - y_) * smoothFactor(swimming_ ? 3.0f : 8.0f, dt);
        landTime_ += dt;
    } else {
        y_ = ground;
        landTime_ += dt;
    }

    // Orientation : se tourne vers la direction de marche (moins vite à la nage).
    if (intent.look || speed() > 0.2f) {
        const float target = intent.look ? intent.lookAt : std::atan2(vx_, vz_);
        facing_ += angleDelta(facing_, target) * smoothFactor(swimming_ ? 0.4f * kTurnRate : kTurnRate, dt);
    }
}

}  // namespace world
