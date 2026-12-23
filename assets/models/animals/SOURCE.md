# Cheval (Quaternius)

Un modèle animé de **Quaternius** (pack « Ultimate Animated Animals »),
sous licence **CC0 1.0** (domaine public) : mention de l'auteur non
obligatoire, faite ici par courtoisie. Téléchargé le 29/11/2026 sur Poly Pizza,
fichier copié tel quel. Les robes sont données par le jeu (`[coat.horse.*]` de
`materials.ini`) : le second modèle, `White_Horse.glb`, n'est plus utile.

| Fichier | Page | Fichier d'origine | Octets | SHA256 |
|---|---|---|---|---|
| `Horse.glb` | https://poly.pizza/m/qvTrSG9pZF (« Horse », 1 874 triangles) | `https://static.poly.pizza/d37dbc87-ca61-4b2c-a2da-d2f0c4240bef.glb` | 1 108 124 | `FAE7A7EC91E0D6A33554EFB896FAC9C4E8C632644183BCB8CC962F673D3CE609` |

`Deer.glb`, `Cow.glb`, `Sheep.glb` et `Fox.glb` ne sont pas téléchargés :
`tools/beasts.py` les tire de `Horse.glb` (les trois premiers) et du loup de
`assets/models/beasts/` (le renard), en remodelant le corps le long de ses os et
en ajoutant bois, cornes, laine, pis et queue. Même licence.

## Contenu utile

- Un maillage en 8 matériaux à couleurs unies (pas de texture), squelette de
  50 os (`AnimalArmature`, à l'échelle 100, tourné pour passer de Blender à glTF).
- Animations : `Idle`, `Idle_2`, `Idle_Headlow`, `Eating`, `Walk`, `Gallop`,
  `Gallop_Jump`, `Jump_toIdle`, `Attack_Headbutt`, `Attack_Kick`,
  `Idle_HitReact_Left/Right`, `Death` (chacune en double, préfixée
  `AnimalArmature|` : le jeu prend les noms courts). Pas de trot : le jeu
  mêle le pas et le galop selon la vitesse.
