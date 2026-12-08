#pragma once

#include "core/controls.h"
#include "world/player.h"

namespace core {

// Clavier -> intention de déplacement, selon les touches assignées (par
// défaut ZQSD en AZERTY ou flèches ; Maj pour courir ; Espace pour sauter).
world::MoveIntent readMoveIntent(const Controls& controls);

// Pilote automatique : trajet scripté selon le temps (s), pour tester le
// déplacement et la caméra sans clavier (captures, animations).
// Repos 1 s, marche en cercle (un saut), course (un saut), arrêt, puis on recommence.
world::MoveIntent autopilotIntent(float time, float dt);

// Pilote automatique « eau » : court vers le sud jusque dans la mer, puis
// longe la côte dans l'eau peu profonde (est, puis ouest), puis s'arrête.
// Sert à tester l'entrée dans l'eau et les anneaux en mouvement.
world::MoveIntent autopilotWaterIntent(float time, float dt);

}  // namespace core
