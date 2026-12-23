# Evernight

Jeu de rôle de nuit sur l'île de Tivia, construit sur **Glyphes**, un moteur de
rendu écrit pour l'occasion où tout l'affichage est fait de symboles
typographiques. Herbe, eau, rochers et personnages sont composés de caractères,
animés et éclairés en temps réel.

![Evernight : la ville de Portster, de nuit](docs/apercu.png)

## Le moteur

- **Atlas de glyphes** : chaque symbole est rendu une seule fois en champ de
  distance signé (SDF) dans une texture.
- **Rendu instancié** : un seul quad est envoyé au GPU et recopié pour chaque
  glyphe ; tout le sol tient en un appel de dessin.
- **Matières** : chaque matière (herbe, sable, pierre, eau) a sa grille, ses
  symboles et ses couleurs, réglables à chaud dans `assets/data/materials.ini`.
- **Vent** : les brins d'herbe plient sous des rafales calculées dans le shader
  et s'écartent au passage du joueur.
- **Eau** : reflet de la scène et du ciel, vagues, anneaux, profondeur.
- **Nuit** : lune, lanternes, fenêtres éclairées, ombres, pluie et brouillard.
- **Optimisation** : modèles déformés sur le GPU et passes limitées aux sprites,
  de 15,3 à 4,5 ms par image.

## Le jeu

- Carte générée avec Azgaar puis importée : biomes, rivières, lacs, routes, villes.
- Histoire principale en 17 chapitres, avec cinématiques dans le moteur et une
  fin ; quêtes annexes, journal et codex.
- Combat à l'épée : esquive, parade, coup chargé et cloche à main, contre
  squelettes, fidèles de l'Oracle, bêtes sauvages et chefs.
- Cycle du jour : au crépuscule, les morts se relèvent loin des cloches.
- Équipement à renforcer chez les forgerons, coups à apprendre auprès des gardes.
- Chevaux à apprivoiser et à monter, barques, nage en eau profonde, voyage
  rapide et passeurs entre les ports.
- Environ 1 200 habitants qui se déplacent, parlent et réagissent aux combats.
- Inventaire, marchands, sauvegardes, cycle météo, ambiance sonore et musique.

![L'île vue de haut](docs/ile.png)

## Stack

C++17, raylib 6.2, GLSL 330, CMake. Rochers modélisés par script Blender (Python).

## Compiler et lancer

Windows, Visual Studio 2022 (charge de travail « Développement Desktop en C++ »).

```powershell
pip install numpy pillow
python tools/azgaar_import.py "map/Tivia Full 2026-11-27-16-32.json" assets/maps/tivia
.\scripts\build.ps1
.\build\release\Evernight.exe
```

La deuxième ligne génère les données de la carte (non versionnées, ~15 s).
Sans elle, le jeu démarre sur une petite île de test.

Capture automatique d'une scène (rendu reproductible de 3 secondes) :

```powershell
.\build\release\Evernight.exe --screenshot capture.png
```

## Organisation du code

```
src/core/     boucle, entrées, menus, réglages
src/world/    carte, entités, collisions (indépendant du rendu)
src/render/   atlas, instances, matières, passes d'effets
shaders/      GLSL
assets/       polices, données, modèles, sons
tools/        import de carte, scripts Blender
```

## Crédits

Modèles KayKit et Quaternius, icônes de Henrique Lazarini, police DejaVu Sans
Mono. Sons libres (CC0 ou domaine public) : Kenney, OpenGameArt, National Park
Service, bibliothèque sonore de l'USC, entre autres.
Licences et sources détaillées dans les fichiers `SOURCE.md` de `assets/`.
Rendu inspiré du travail d'Ansenjeo ; univers, code et réglages sont originaux.

## Documentation

[docs/GUIDE.md](docs/GUIDE.md) : état d'avancement étape par étape, commandes,
fonctionnement détaillé du moteur.
