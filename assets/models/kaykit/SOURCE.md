# KayKit : chevalier et animations

Fichiers copiés tels quels depuis deux packs de Kay Lousberg (www.kaylousberg.com),
sous licence **CC0 1.0** (domaine public) : voir les fichiers `LICENSE-*.txt`.
La mention de l'auteur n'est pas obligatoire ; elle est faite ici par courtoisie.

| Fichier | Pack d'origine | Chemin dans l'archive |
|---|---|---|
| `Knight.glb` | KayKit - Character Pack : Adventurers, palier « Free 2.0 » | `KayKit_Adventurers_2.0_FREE/Characters/gltf/Knight.glb` |
| `Rig_Medium_General.glb` | KayKit - Character Animations, palier « Free 1.1 » | `KayKit_Character_Animations_1.1/Animations/gltf/Rig_Medium/Rig_Medium_General.glb` |
| `Rig_Medium_MovementBasic.glb` | KayKit - Character Animations, palier « Free 1.1 » | `KayKit_Character_Animations_1.1/Animations/gltf/Rig_Medium/Rig_Medium_MovementBasic.glb` |
| `Rig_Medium_Simulation.glb` | KayKit - Character Animations, palier « Free 1.1 » (ajouté le 29/11/2026) | `KayKit_Character_Animations_1.1/Animations/gltf/Rig_Medium/Rig_Medium_Simulation.glb` |
| `Rig_Medium_CombatMelee.glb` | KayKit - Character Animations, palier « Free 1.1 » (ajouté le 30/11/2026, même archive, même SHA256) | `KayKit_Character_Animations_1.1/Animations/gltf/Rig_Medium/Rig_Medium_CombatMelee.glb` |
| `Barbarian.glb`, `Ranger.glb` | Adventurers, palier « Free 2.0 » (ajoutés le 29/11/2026) | `KayKit_Adventurers_2.0_FREE/Characters/gltf/` |
| `Mage.glb`, `Rogue.glb`, `Rogue_Hooded.glb` | Adventurers, palier « Free 2.0 » (ajoutés le 30/11/2026 : archive retéléchargée, même taille et même SHA256) | `KayKit_Adventurers_2.0_FREE/Characters/gltf/` |
| `items/sword_1handed.*`, `items/dagger.*`, `items/axe_1handed.*`, `items/shield_round.*` (`.gltf` + `.bin`) | Adventurers, palier « Free 2.0 » (ajoutés le 29/11/2026) | `KayKit_Adventurers_2.0_FREE/Assets/gltf/` |
| `items/knight_texture.png`, `items/rogue_texture.png`, `items/barbarian_texture.png` | Adventurers, palier « Free 2.0 » (textures des objets ci-dessus) | `KayKit_Adventurers_2.0_FREE/Assets/gltf/` |
| `items/mug_full.*`, `items/staff.*`, `items/mage_texture.png` | Adventurers, palier « Free 2.0 » (ajoutés le 30/11/2026 : chope des voyageurs, bâton des mages) | `KayKit_Adventurers_2.0_FREE/Assets/gltf/` |
| `LICENSE-KayKit-Adventurers.txt` | Adventurers 2.0 | `KayKit_Adventurers_2.0_FREE/License.txt` |
| `LICENSE-KayKit-Character-Animations.txt` | Character Animations 1.1 | `KayKit_Character_Animations_1.1/License.txt` |

## Provenance

- https://kaylousberg.itch.io/kaykit-adventurers (archive de 13 024 345 octets,
  SHA256 `abe48f4763fba0896bab486ee9e6d08ca6b5b3884b9601f235c8847ae94dc479`)
- https://kaylousberg.itch.io/kaykit-character-animations (archive de 14 858 957 octets,
  SHA256 `65882f31f905ad2e953819648a59287cdeab8f623908d5ef701971d3758be20f`)
- Téléchargés le 25/11/2026, palier gratuit (prix libre, 0 €).

## Contenu utile

- `Knight.glb` : 9 maillages (bras, corps, cape, tête, casque, visière, jambes),
  squelette de 23 os (« Rig_Medium »), une texture intégrée.
- `Rig_Medium_General.glb` : `Idle_A`, `Idle_B`, `Hit_A`, `Death_A`... (15 animations).
- `Rig_Medium_MovementBasic.glb` : `Walking_A/B/C`, `Running_A/B`, `Jump_*` (11 animations).
- `Rig_Medium_Simulation.glb` : `Sit_Chair_*`, `Sit_Floor_*` (s'asseoir, assis, se
  relever), `Lie_*`, `Waving`, `Cheering`... (14 animations). Sert à la barque.
  Archive retéléchargée le 29/11/2026 : même taille et même SHA256 que ci-dessous.
- `Rig_Medium_CombatMelee.glb` : `Melee_1H_Attack_Chop`, `_Slice_Diagonal`,
  `_Slice_Horizontal` (les trois coups enchaînés), `Melee_Unarmed_Attack_Punch_A`
  (sans arme), `Melee_Block*`... (22 animations).
- Le pack n'a pas d'animation de nage (prévue par l'auteur) : le jeu fabrique la
  sienne (`CharacterModel::makeSwimAnimations`).
- `Barbarian.glb`, `Ranger.glb` : même squelette et même pose de repos que le
  chevalier (vérifié : matrices identiques). Le jeu leur emprunte des pièces
  (torse nu et jambes du barbare, pourpoint du rôdeur) selon l'équipement
  (`assets/data/items.ini`, section `[look]`). Archive Adventurers relue le
  29/11/2026 : même taille et même SHA256 que ci-dessus. Ils servent aussi, en
  entier, aux marchands des villes : le voyageur (Ranger, sans `Ranger_Quiver`)
  et le fourreur (Barbarian, chapeau d'ours).
- `Mage.glb`, `Rogue.glb`, `Rogue_Hooded.glb` : même squelette ; habitants des lieux,
  avec le chevalier (gardes, épée et bouclier), le barbare et le rôdeur (sans
  carquois). `RogueHooded_Mask` est caché (un voisin, pas un brigand).
- `items/` : armes et bouclier tenus en main, posés sur les os `handslot.r` /
  `handslot.l` (clé `model` des objets).

Les os du chevalier et ceux des fichiers d'animation portent les mêmes noms mais
ne sont pas rangés dans le même ordre : le jeu réordonne les animations par nom
d'os au chargement.
