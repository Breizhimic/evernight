# KayKit : squelettes

Fichiers copiés tels quels depuis un pack de Kay Lousberg (www.kaylousberg.com),
sous licence **CC0 1.0** (domaine public) : voir `LICENSE-KayKit-Skeletons.txt`.
La mention de l'auteur n'est pas obligatoire ; elle est faite ici par courtoisie.

| Fichier | Chemin dans l'archive |
|---|---|
| `Skeleton_Minion.glb`, `Skeleton_Warrior.glb`, `Skeleton_Rogue.glb` | `KayKit_Skeletons_1.1_FREE/characters/gltf/` |
| `items/Skeleton_Blade.*`, `items/Skeleton_Axe.*`, `items/Skeleton_Shield_Large_A.*`, `items/Skeleton_Shield_Small_A.*` (`.gltf` + `.bin`) | `KayKit_Skeletons_1.1_FREE/assets/gltf/` |
| `items/skeleton_texture.png` | `KayKit_Skeletons_1.1_FREE/assets/gltf/` |
| `LICENSE-KayKit-Skeletons.txt` | `KayKit_Skeletons_1.1_FREE/License.txt` |

## Provenance

- KayKit - Character Pack : Skeletons, palier « Free 1.1 » :
  https://kaylousberg.itch.io/kaykit-skeletons (archive de 8 177 445 octets,
  SHA256 `21FBAD59EE6CC1D7BED12D0E425ACAB8EBE564B8620BBC1D017AEDB29DD8A3D2`).
- Téléchargé le 30/11/2026, palier gratuit (prix libre, 0 €).

## Contenu utile

- Quatre squelettes (le mage, `Skeleton_Mage.glb`, n'est pas copié : il
  attaque à distance). Même squelette (« Rig_Medium », 23 os) et même pose de
  repos que le chevalier (vérifié : matrices identiques) : ils jouent les
  animations de `assets/models/kaykit/` (`Rig_Medium_General`,
  `_MovementBasic`, `_CombatMelee`), réordonnées par nom d'os.
- Casque, chapeau, capuche : maillages posés sur l'os de la tête (pas de
  pondération) ; raylib les accroche à cet os au chargement.
- Armes et boucliers tenus en main, comme ceux du chevalier (os `handslot.r`
  / `handslot.l`) : lame (squelette, vagabond), hache et grand bouclier
  (guerrier), petit bouclier (vagabond).
