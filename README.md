# Evernight

Jeu de rôle de nuit sur l'île de Tivia, jouable du début à la fin. Il tourne
sur **Glyphes**, un moteur de rendu écrit pour l'occasion où le monde est fait
de symboles typographiques : herbe, eau, arbres, maisons et personnages sont
composés de caractères, animés et éclairés en temps réel.

![La ville de Portster, de nuit : étals, lanternes et habitants](docs/apercu.png)

| | |
|---|---|
| ![Une nécropole au crépuscule, attaquée par des squelettes](docs/necropole.png) | ![À cheval dans une forêt, au crépuscule](docs/crepuscule.png) |
| Au crépuscule, les morts se relèvent | À cheval, sous la lueur rouge du sud |
| ![Une barque sur la mer, la lune reflétée dans l'eau](docs/barque.png) | ![La carte de Tivia, avec ses villes et ses routes](docs/ile.png) |
| En barque près de Portster, reflet de la lune | La carte de Tivia, 25 km sur 14 |

## Le jeu

**L'histoire.** Une quête principale en 17 chapitres, racontée par des
dialogues et des cinématiques jouées dans le moteur, avec une vraie fin. Autour :
des quêtes données par les habitants (camps à nettoyer, courrier, récolte,
objets à retrouver, primes), des livres à lire et un codex de 62 entrées.

**Le combat.** Coups enchaînés ou chargés, bouclier, parade au bon moment,
esquive, et une cloche à main qui recouche les morts. Les ennemis annoncent
leurs coups et sont deux au plus à attaquer à la fois ; les chefs de l'histoire
ont chacun leur attaque. Un exercice guidé apprend les gestes.

**La progression.** Équipement à renforcer à la forge, coups à apprendre auprès
des gardes, vie, endurance et mana qui augmentent au fil de l'histoire.

**Le monde.** Une carte dessinée avec Azgaar puis importée : 114 villes et
villages, 21 royaumes, des remparts, des ports, des ruines et une nécropole.

- Environ 1 250 habitants dans les villes et 370 voyageurs sur les routes, qui
  parlent, commercent, fuient les combats ou, pour les gardes, s'en mêlent.
- Environ 2 500 ennemis : squelettes, fidèles de l'Oracle, loups, araignées,
  sangliers, ours et panthères.
- Un jour de 24 minutes : au crépuscule, les cloches des villes protègent leurs
  alentours ; plus loin, les morts abattus se relèvent.
- Météo changeante, chevaux à apprivoiser, barques, nage en eau profonde,
  passeurs entre les ports et voyage rapide.
- Pour ne pas se perdre : itinéraire tracé sur la carte, et un vent qui souffle
  vers la quête suivie.

## Le moteur

- **Atlas de glyphes** : chaque symbole est rendu une seule fois en champ de
  distance signé (SDF) dans une texture.
- **Rendu instancié** : un seul carré est envoyé au GPU et recopié pour chaque
  glyphe, soit deux à cinq millions de glyphes chargés autour du joueur.
- **Matières** : herbe, sable, pierre ou eau ont chacune leur grille, leurs
  symboles et leurs couleurs, réglables à chaud (`F5`) dans
  `assets/data/materials.ini`.
- **Modèles 3D en caractères** : personnages, bêtes, rochers et feuillages sont
  convertis en lignes de symboles à chaque image.
- **Vent** : les brins d'herbe plient sous des rafales calculées dans le shader
  et se couchent au passage du joueur.
- **Eau** : reflet de la scène et du ciel, vagues, anneaux, profondeur.
- **Lumière** : lune, crépuscule, 12 000 lanternes, fenêtres éclairées, ombres
  portées, pluie et brouillard.

**Vitesse** : 3,4 ms par image en moyenne, mesurée en 1280 × 720 sur une RTX 4080
portable, pendant un trajet automatique de 25 secondes. Le même trajet prenait
15,3 ms avant optimisation. Principaux gains : modèles déformés sur le GPU, mini-carte gardée en
mémoire, effets limités à la zone de chaque personnage.

## Stack

C++17, raylib 6.2, GLSL 330, CMake. Outils en Python : import de la carte,
modèles (Blender), icônes et sons.

## Compiler et lancer

Il faut Windows, Python, Visual Studio 2022 (charge de travail « Développement
Desktop en C++ ») et une connexion Internet : raylib est téléchargé à la première
compilation.

```powershell
pip install numpy pillow
python tools/azgaar_import.py "map/Tivia Full 2026-11-27-16-32.json" assets/maps/tivia
.\scripts\build.ps1
.\build\release\Evernight.exe
```

La deuxième ligne génère les données de la carte (non versionnées, environ
15 s). Sans elle, le jeu démarre sur une petite île de test.

Pour fabriquer un dossier jouable à copier sur un autre PC, dans
`dist\Evernight` :

```powershell
.\scripts\package.ps1
```

## Commandes

Touches par défaut sur un clavier AZERTY, modifiables dans les paramètres.

| Touche | Action |
|---|---|
| `Z` `Q` `S` `D`, `Maj`, `Espace` | se déplacer, courir, sauter |
| clic gauche | frapper (tenu : coup chargé, une fois appris) |
| clic droit, `Ctrl` gauche | parer, esquiver |
| `F` | sonner la cloche à main, une fois reçue |
| `E` | parler, ramasser, monter à cheval ou en barque |
| `M`, `J`, `I` | carte, journal, inventaire |
| `G` | faire souffler le vent vers la quête suivie |
| `H`, `L` | siffler son cheval, lanterne |
| `1` à `4` | utiliser un objet |
| `Échap` | menu, sauvegardes, paramètres |

## Organisation du code

```
src/core/     boucle, menus, quêtes, dialogues, cinématiques, son, sauvegardes
src/world/    carte, villes, habitants, ennemis, collisions (indépendant du rendu)
src/render/   atlas, instances, matières, passes d'effets
shaders/      GLSL
assets/       polices, icônes, modèles, sons, données du jeu (.ini)
tools/        import de la carte, modèles, icônes, sons
map/          la carte source, dessinée dans Azgaar
```

Histoire, quêtes, objets, villes et réglages sont dans les fichiers `.ini` de
`assets/data/` : ils se modifient sans recompiler.

## Crédits

Modèles KayKit et Quaternius, icônes de Henrique Lazarini, police DejaVu Sans
Mono. Sons libres (CC0 ou domaine public) : Kenney, OpenGameArt, National Park
Service, bibliothèque sonore de l'USC, entre autres. Licences et sources
détaillées dans les fichiers `SOURCE.md` de `assets/`.
Rendu inspiré du travail d'Ansenjeo ; univers, code et réglages sont originaux.

## Documentation

[docs/GUIDE.md](docs/GUIDE.md) : état d'avancement étape par étape, options de
lancement et fonctionnement détaillé du moteur. Attention, il dévoile l'histoire.
