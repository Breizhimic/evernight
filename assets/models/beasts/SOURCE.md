# Bêtes : loup et araignée (Quaternius)

Deux modèles animés de **Quaternius**, sous licence **CC0 1.0** (domaine
public) : mention de l'auteur non obligatoire, faite ici par courtoisie.
Téléchargés le 30/11/2026 sur Poly Pizza, fichiers copiés tels quels (seul
le nom change).

| Fichier | Page | Fichier d'origine | Octets | SHA256 |
|---|---|---|---|---|
| `Wolf.glb` | https://poly.pizza/m/P1gU3Qkr9r (« Wolf », pack « Animated Animal Pack », 1 962 triangles) | `https://static.poly.pizza/f1d12388-e39b-4157-b32a-646a1d089fc4.glb` | 986 712 | `16AC96339D06F7DEF9AF20D5D9B27622D61E53580DAB43970C9EDB1BFFBE8F84` |
| `Spider.glb` | https://poly.pizza/m/yRYJiAJyiM (« Spider », pack « Animated Enemies », 2 712 triangles) | `https://static.poly.pizza/4259fbdb-afb5-4d40-9108-363625dd6b6e.glb` | 449 008 | `D759E35F6CF5ADC7EB7E3F70135CD2A808787FC36337A523015592BA840CCD6D` |

`Boar.glb` (tiré du cheval de `assets/models/animals/`), `Bear.glb` et
`Panther.glb` (tirés de `Wolf.glb`) ne sont pas téléchargés : `tools/beasts.py`
remodèle le corps le long de ses os. Même licence.

## Contenu utile

- `Wolf.glb` : même famille que les chevaux (`AnimalArmature`, 51 os, à
  l'échelle 100) ; 4 matériaux à couleurs unies. Animations : `Idle`,
  `Idle_2`, `Idle_2_HeadLow`, `Eating`, `Walk`, `Gallop`, `Gallop_Jump`,
  `Jump_ToIdle`, `Attack`, `Idle_HitReact_Left/Right`, `Death` (en double,
  préfixées `AnimalArmature|`).
- `Spider.glb` : `SpiderArmature`, 39 os, 2 matériaux à couleurs unies.
  Animations (préfixées `SpiderArmature|`) : `Spider_Idle`, `Spider_Walk`,
  `Spider_Attack`, `Spider_Jump`, `Spider_Death` ; pas de course (la marche
  est accélérée) ni de coup reçu.
