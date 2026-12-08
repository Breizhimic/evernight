# Evernight

Jeu de rôle de nuit sur l'île de Tivia, fait avec « Glyphes », un petit
moteur de jeu dont tout le rendu est fait de symboles (rendu inspiré de l'ASCII).
Objectif : une île de nuit (herbe, rochers, eau, personnage) en vue 2D de
trois quarts, comme un RPG 2D vu de dessus.

C++17, [raylib](https://www.raylib.com/) 6.2, GLSL 330, CMake.

## État

| Étape | Contenu | État |
|---|---|---|
| 0 | Environnement, dépôt, fenêtre raylib | fait |
| 1 | Atlas de glyphes, sol instancié, caméra inclinée | fait |
| 2 | Personnage animé converti en ASCII, déplacement, caméra qui suit | fait |
| 3 | Herbe : brins debout, vent et rafales, écartement au passage | fait |
| 4 | Rochers et colonnes générés par code, pierre ASCII, mousse, collisions, fichier de matières | fait |
| 5 | Chaîne Blender : rochers modélisés par script, exportés en .glb, habillés de glyphes | fait |
| 6 | Eau : reflet de la scène et du ciel, vagues, anneaux, eau peu profonde | fait |
| 7 | Nuit : lune, feux et lanterne, fausses ombres, halos, pluie, brouillard | fait |
| + | Zones à la demande, niveaux de détail, grille spatiale ; saut ; cycle météo | fait |
| 2D-a | Vue 2D : sol vu de dessus, hauteurs vers le haut, perso en sprite de trois quarts | fait |
| 2D-b | Rochers et colonnes en blocs de texte, ordre de dessin | fait |
| 2D-c | Ombres portées en forme d'objet, pluie en traits et éclaboussures, brouillard en nappes | fait |
| 2D-d | Eau en 2D : reflets sous les objets, lune, jambes sous la surface | fait |
| E1 | Objets placés case par case (carte sans limite de chargement), conifères au vent | fait |
| E2 | Eau plus profonde : on marche jusqu'à 8 m du rivage, enfoncé jusqu'à la taille | fait |
| E3 | Colline avec falaise et rampe : sol en hauteur, falaise en bloc de texte, occlusion | fait |
| E4 | Décors en masse (recettes : buissons, fleurs, roseaux, fougères, galets, feuilles), sentiers, souches et troncs couchés | fait |
| 8a | Carte Tivia : import de l'export Azgaar (grilles, lacs, rivières, routes, lieux) | fait |
| 8b | Tivia dans le moteur : terrain, côte, départ à Bolceston, carte d'ensemble (M) | fait |
| 8c | Biomes : sol (herbe, sable, neige), espèces d'arbres (conifères, feuillus, palmiers, arbres morts), sous-bois, rochers, teintes, frontières sinueuses et tramées | fait |
| 8d | Mer et lacs : chaque lac à son niveau, rives adoucies, côtes sinueuses | fait |
| 8e | Routes et chemins d'Azgaar, lieux (clairière, place, pierre levée), `--goto`, lieu proche dans le HUD | fait |
| R | Rivières : tracé d'Azgaar lissé avec méandres, lit creusé, niveau qui descend vers l'aval, gués, courant | fait |
| P | Ponts en bois là où les routes traversent les rivières (on y marche au sec) | fait |
| B | Bâtiments autour des places : chaumières, maisons à pignon sur rue, longères, tours, en glyphes | fait |
| L | Fenêtres et lanternes qui éclairent (carte de lumière), lampadaires le long des chemins selon la région | fait |
| C | Carte du jeu : mini-carte, grande carte (zoom, déplacement), zones inexplorées cachées, exploration sauvegardée | fait |
| CN | Carte du jeu de nuit (assombrie, plus froide, lanternes vives) ; bord sud de Tivia refermé en pointe | fait |
| ME | Menu (Échap, pause) : carte, inventaire, sauvegarder / charger, paramètres graphiques, touches assignables, quitter | fait |
| NA | Nage en eau profonde (crawl et surplace fabriqués par le code), remous des bras, reflet coupé à la surface | fait |
| BA | Barques posées au hasard sur les rives (mer, lacs ; plus près des ports), monter / descendre (Interagir), ramer assis | fait |
| CH | Chevaux sauvages en troupeaux dans les prairies (modèles animés CC0 de Quaternius), apprivoiser, monter (pas, trot, galop), appeler | fait |
| IN | Inventaire (I) : sac, équipement autour du chevalier en symboles, fiche ; objets dans items.ini, icônes en pixel art (CC0) | fait |
| UI | Interface de jeu : vie, mana, endurance, raccourcis 1 à 4 (objets utilisés), nom du lieu, météo | fait |
| SA | Sauvegarde : 3 parties + automatique (5 min, en quittant), Continuer à l'écran titre, menu Sauvegarder / Charger | fait |
| CO | Combat : coups d'épée enchaînés (clic gauche), squelettes en camps qui poursuivent, frappent, encaissent, tombent ; armure, mort et retour à la dernière sauvegarde | fait |
| RA | Ramasser : sac de butin des ennemis tués (or, objets), herbe de rive qui pousse au bord des rivières et des lacs et repousse, coffres dans les camps de squelettes ; sacs, herbe cueillie et coffres sauvegardés | fait |
| MA | Marchands dans les villes (deux apparences KayKit), écran de commerce : acheter à la valeur, vendre à moitié prix, pas d'achat sac plein ; stock sauvegardé | fait |
| AP | Application : écran titre (Continuer, Nouvelle partie, Charger, Paramètres, Quitter), Evernight.exe avec icône, dossier jouable sans console (`scripts/package.ps1`), parties dans `%APPDATA%\Evernight` | fait |
| SO | Son (1) : moteur audio, Paramètres > Son (volumes), pas selon le sol (herbe, chemin, sable, neige, pont, eau), ambiances de nuit (grillons, vent, eau, pluie) ; sons CC0 | fait |
| SO2 | Son (2) : combat (épée, coups, armure, cri, mort), squelettes, loups (grognement, morsure, hurlement de meute), araignées (bond, morsure), sabots en selle ; sons placés (distance, côté) | fait |
| SO3 | Son (3) : objets (coffre, pièces, ramasser, boire, manger, porter), menus et écrans, musique (titre, exploration avec silences, ville, combat) | fait |
| PN1 | PNJ (1) : habitants dans les capitales, villes, forts, auberges (~1 200), six apparences KayKit, flânerie et rondes de gardes | fait |
| PN2 | PNJ (2) : parler (E), bulle au-dessus de la tête, phrases par rôle et rumeurs tirées de la carte (camps, coffres, ville voisine) ; `assets/data/npcs.ini` | fait |
| PN3 | PNJ (3) : gardes qui combattent les ennemis près du lieu, habitants qui fuient au centre, s'écartent entre eux ; chope et bâton ; pas et brouhaha ; réglage Habitants affichés (8, 16, 24) | fait |
| OP | Vitesse : modèles déformés sur le GPU, mini-carte en cache, passes ASCII limitées au sprite (15,3 → 4,5 ms par image) ; menu Commandes qui tient dans l'écran ; F11 / Alt+Entrée, fenêtre agrandie gardée | fait |

## Prérequis (Windows)

- Visual Studio 2022 (ou Build Tools 2022) avec la charge de travail
  « Développement Desktop en C++ ». Elle fournit MSVC, CMake et Ninja.
- Git.
- Une connexion Internet au premier build (téléchargement de raylib, ~50 Mo).

Inutile d'ajouter CMake ou le compilateur au PATH : le script de build charge
l'environnement Visual Studio lui-même.

## Compiler

```powershell
.\scripts\build.ps1
```

Version debug :

```powershell
.\scripts\build.ps1 debug
```

Les shaders sont recopiés à côté de l'exécutable à chaque compilation, même
quand seul un shader a changé (cible `copy_shaders`).

## Lancer

```powershell
.\build\release\Evernight.exe
```

Le jeu s'ouvre sur l'**écran titre** (`core/game_menu.*`, page Titre) : le
monde vit derrière (vent, eau, chevalier au repos avec sa lanterne, en bas à
gauche) et la caméra glisse lentement. « EVERNIGHT » en capitales espacées,
puis Continuer (la partie la plus récente de la carte, avec son lieu, son
temps de jeu et sa date ; grisé sans partie), Nouvelle partie, Charger (sans
2e validation : rien à perdre), Paramètres, Quitter. Échap n'y ferme rien ;
Charger et Paramètres y reviennent. Quitter depuis l'écran titre n'écrit pas
de sauvegarde automatique (aucune partie n'a commencé). `--title` l'ouvre
aussi en capture ; `--new-game`, `--load`, `--spawn`, `--goto`,
`--horse`, `--boat` le sautent.

Chaque lancement écrit son journal (messages de raylib et du jeu) dans
`saves/evernight.log`, en plus de la console.

## Dossier jouable

```powershell
.\scripts\package.ps1
```

Compile en Release puis fabrique `dist\Evernight\` (48 Mo) : `Evernight.exe`,
`assets\`, `shaders\`, `LISEZMOI.txt` (`scripts/dist/`). Ce dossier se copie
tel quel sur un autre PC Windows 64 bits :

- le runtime C++ est lié dans l'exe (`/MT`) : pas de « Visual C++ Redistributable » à installer ;
- l'exe y est une application fenêtrée, sans console (`editbin /SUBSYSTEM:WINDOWS`) ;
- icône (`tools/app_icon.py` : croissant de lune doré sur un ciel de nuit) et
  version (`src/evernight.rc`) dans les propriétés du fichier ; même icône pour la fenêtre ;
- un fichier `evernight.dist` à côté de l'exe signale le dossier jouable : le jeu
  n'y lit que ses propres fichiers (pas ceux du dépôt) et écrit parties,
  réglages, exploration et journal dans `%APPDATA%\Evernight`.

`-Shortcut` ajoute un raccourci « Evernight » sur le bureau ; `-Zip` fait
aussi `dist\Evernight-0.1.0.zip`. `dist/` est ignoré par git.

| Touche | Action |
|---|---|
| `Échap` | menu (jeu en pause) ; sur la grande carte : la fermer |
| `Z` `Q` `S` `D` (AZERTY) ou flèches | déplacer le personnage (en caméra libre : la vue) |
| `Maj` | courir |
| `Espace` | sauter (grande carte : revenir sur soi) |
| molette | zoom |
| `M` (AZERTY) | grande carte |
| `N` | mini-carte |
| `L` | lanterne portée par le personnage |
| `E` | interagir : monter dans une barque ou sur un cheval proche (un cheval sauvage s'apprivoise en appuyant plusieurs fois), en descendre |
| `H` | appeler son cheval (une fois apprivoisé) |
| `I` | inventaire (jeu en pause) |
| `1` à `4` | utiliser l'objet du raccourci (potion, pain...) |
| clic gauche | attaquer (coup d'arme, ou de poing sans arme ; appuis répétés : enchaînement) |
| `T` | passer au temps suivant (météo) |
| `F4` | caméra qui suit / caméra libre |
| `R` | pluie |
| `F5` | recharger `assets/data/materials.ini` et reconstruire l'île |
| `V` | activer / couper la VSync |
| `F2` | afficher l'atlas de glyphes |
| `F3` | bords des glyphes nets / adoucis |

Les touches de jeu (déplacement, courir, sauter, carte, mini-carte,
lanterne, revenir sur soi, interagir, appeler son cheval, inventaire,
raccourcis 1 à 4, attaquer) se changent dans le menu, boutons de la
souris compris ; les touches de
développement (`T`, `R`, `F2` à `F5`, `V`) et `Échap` restent fixes.

**Menu** (`Échap`, `core/game_menu.*`) : Reprendre, Carte, Inventaire,
Sauvegarder, Charger, Paramètres, Quitter. **Sauvegarder** : parties 1 à 3,
chacune avec son lieu, son temps de jeu et sa date (ou « vide ») ; écraser
une partie demande une 2e validation (`Échap` annule). **Charger** : la
sauvegarde automatique et les parties 1 à 3, la plus récente choisie ; une
2e validation charge (le jeu non sauvegardé est perdu) ; les emplacements
vides ou d'une autre carte sont grisés, « Charger » aussi s'il n'y a aucune
partie. `--menu save` / `--menu load` ouvrent ces pages (captures). Le jeu est en pause
derrière (le temps ne passe pas). Flèches (ou les touches d'avancer /
reculer) pour choisir, `Entrée` pour valider, gauche / droite pour changer
une valeur, `Échap` pour revenir ; à la souris : survol, clic (clic droit :
valeur précédente). Textes en DejaVu Sans Mono (la police par défaut de
raylib n'a pas d'accents).

- **Paramètres > Graphismes** : affichage fenêtré ou plein écran (sans
  bordure : la fenêtre couvre l'écran sans changer de mode vidéo), taille de
  la fenêtre (celles qui tiennent dans l'écran), synchro verticale, images
  par seconde au plus, anticrénelage (bords adoucis tout de suite ; le MSAA,
  lui, se choisit à l'ouverture de la fenêtre : au prochain lancement),
  mini-carte, infos techniques (le cadre en haut à gauche). `F11` ou
  `Alt+Entrée` bascule aussi le plein écran, partout (écran titre compris) ;
  une fenêtre agrandie (bouton Agrandir de Windows) le reste au lancement
  suivant (`maximized` dans `settings.ini`). Le panneau du menu rétrécit
  s'il ne tient pas dans la hauteur de l'écran (page Commandes).
- **Paramètres > Commandes** : deux touches par action. `Entrée` (ou clic)
  sur une case, puis la nouvelle touche ou un bouton de la souris (clic
  gauche, droit, milieu, boutons latéraux) ; `Échap` annule, `Suppr` efface.
  Une touche déjà prise est retirée de l'autre action (le menu le dit),
  sauf « Carte : revenir sur soi », qui ne sert que carte ouverte et peut
  partager une touche de jeu (Espace). Les noms affichés suivent la
  disposition du clavier (GLFW) : `Z` en AZERTY là où un QWERTY a `W`.
  Molette : sensibilité du zoom (× 0,25 à × 3), sens inversé ; touches par
  défaut.

**Interface de jeu** (`core/hud.*`, `core/vitals.h`) : en bas à gauche, la
**vie**, le **mana** et l'**endurance** ; en bas au centre, les **4 raccourcis**
de l'inventaire (icônes, quantités, touche dessous ; `1` à `4` utilisent
l'objet : la potion rend 30 de vie, le pain 8 de vie et 40 d'endurance,
l'herbe 5 de vie et 20 de mana ; la case s'éclaire) et, au-dessus, ce que
fait Interagir ici (« E : monter dans la barque ») ; en haut au centre, le
**nom du lieu** où l'on entre (sorte au-dessus : Capitale, Ville, Fort,
Auberge...), qui s'efface après quelques secondes ; sous la mini-carte, le
moment et le temps qu'il fait. Les jauges suivent les valeurs en douceur :
une baisse laisse une traînée claire qui rattrape. Barres pleines en
dégradé, graduées tous les 25 %, cadre or, couleurs sourdes (ambiance de
nuit). La vie
baisse sous les coups des squelettes (voir Combat) ; le mana se recharge lentement
(capacités à venir) ; l'endurance se vide en courant (16 par seconde), en
nageant vite (10), en galopant (7), en ramant fort (6), à chaque saut (5) et
à chaque coup (12, 6 au poing), puis se recharge (14 par seconde) après un
court repos ; à zéro, on est essoufflé (la jauge clignote) : plus de course
ni de coup jusqu'à en avoir récupéré un tiers. Les infos techniques (en haut
à gauche) sont masquées par défaut (menu > Graphismes) ; l'ancienne ligne
d'aide des touches a disparu.
**Son** (`core/audio.*`, `assets/sounds/`, `tools/sound_pack.py`). raylib
(miniaudio) : effets courts par groupe (plusieurs variantes, au hasard, jamais
deux fois la même de suite, hauteur variée de ±6 %) et ambiances en boucle,
chacune avec un niveau voulu que son volume rejoint en ~1,5 s. Volumes dans
**Paramètres > Son** (général, musique, effets, ambiance ; par pas de 10 %,
gardés dans `settings.ini`, `[sound]`). **Pas** : un tous les 0,72 m en
marchant, 1,05 m en courant, un plus fort en retombant d'un saut ; à pied et
au sol seulement (pas à la nage, ni à cheval, ni en barque). Le sol choisit
le son : pont (bois), eau où l'on marche (éclaboussure), chemin (terre
battue), neige, sable (terre battue plus sourde et plus grave), herbe.
**Ambiances** : grillons sur la terre (moins sous la pluie, par vent fort et
près de l'eau), vent selon la météo, eau à moins de 25 m d'une rive (mer,
lac, rivière), pluie selon sa force ; elles jouent aussi sur l'écran titre
et en pause. **Combat et bêtes** : sons placés dans le monde (`Audio::playAt` :
plus faibles avec la distance, rien au-delà de 30 m ; à gauche ou à droite
selon la position ; trois voix par son, pour que plusieurs bêtes crient
ensemble). L'épée (ou le poing, plus aigu) fend l'air ; le coup touche des
os (squelette) ou une bête ; un coup reçu fait crier le chevalier, et
l'armure encaisse (plus fort avec plus d'armure) ; un cri à la mort. Les
ennemis à moins de 35 m font un son quand leur état change (`App::enemySounds`) :
ils voient le joueur (grognement, sifflement, os), frappent (morsure, lame
plus grave), sont touchés, bondissent (araignée), fuient (jappement),
tombent. Un squelette qui marche cliquette tous les 1,2 m. Une meute proche
(à moins de 90 m, qui ne chasse pas) hurle toutes les 25 à 60 s (entendue
jusqu'à 120 m). En selle, une boucle de trot plus forte et plus rapide avec
l'allure. **Objets** : le coffre qu'on ouvre (serrure, grincement), les pièces
(or ramassé, achat, vente), l'objet ramassé (cuir) ou l'herbe cueillie
(feuilles), boire une potion, manger du pain (clé `sound` d'`items.ini` :
`drink`, `eat`, `herb`), porter ou retirer une arme (lame tirée) ou un
habit (cuir, boucle) ; un refus (sac plein, pas assez d'or, objet qui ne se
porte pas) a son son d'erreur. **Menus et écrans** : un tic en changeant de
ligne ou de valeur, un son pour valider, pour revenir, pour ouvrir et fermer
(menu, inventaire, commerce). **Musique** (volume Musique) : thème de l'écran
titre ; en exploration, un morceau (trois, jamais le même deux fois de
suite) puis 20 à 60 s de silence ; une musique de ville dans les capitales
et les villes ; une musique de combat quand un ennemi poursuit, frappe ou
est sonné à moins de 30 m (et encore 6 s après). Fondu croisé de 4 s ; le
titre, la ville et le combat reprennent où ils en étaient. Le journal écrit
`MUSIC: <morceau>` à chaque changement. Sons : packs CC0 de Kenney (pas, coups, interface) et d'OpenGameArt (eau,
grillons, vent ; créatures, épée, os, trot ; musiques de RandomMind et cynicmusic), convertis et normalisés en Ogg par `tools/sound_pack.py`
(sources, empreintes et licences : `assets/sounds/SOURCE.md`). En capture,
la carte son n'est pas ouverte (silence), sauf `--sound` ; le journal
compte les pas joués et donne les niveaux d'ambiance en quittant
(`AUDIO: played ...`).
**Combat** (`App::startAttack`, `CharacterModel::attack`). Attaquer (clic
gauche, assignable) : à pied seulement (ni à cheval, ni en barque, ni en
l'air, ni à la nage). Arme en main droite : trois coups qui s'enchaînent (de
haut, en diagonale, de côté ; animations `Rig_Medium_CombatMelee` de KayKit,
jouées 1,35 fois plus vite, ~0,75 s) ; sans arme : coup de poing. Un appui
pendant un coup est retenu : le suivant part dès 55 % du coup en cours, et
reprend de la pose où en était le précédent. L'animation du coup se mêle à
ce que font les jambes (repos, marche, course) en entrant et en sortant ;
pendant le coup, on avance à 30 % et on ne court ni ne saute. Le coup porte
à un instant précis (quand l'arme passe devant) : la zone touchée est un arc
de 120° devant le joueur, de 1,9 m (1,1 m au poing), dégâts = attaque des
objets portés (2 au poing) ; un coup large touche tous les ennemis
debout dans l'arc. En frappant, le chevalier se tourne vers l'ennemi le plus
proche (à moins de 2,8 m). `--attack-at <s,s...>` : appuis sur Attaquer (captures).
**Squelettes** (`world/enemies.*`, section `[enemies]`, modèles KayKit
Skeletons CC0 : `assets/models/skeletons/SOURCE.md`). Groupes de 1 à 3 posés
au hasard sur la terre ferme au chargement (~430 sur Tivia, une grille de
400 m, `camps_per_km2`), jamais à moins de `place_distance` m d'un lieu ni
sur une route ; jamais à la demande. Trois sortes : squelette (lame, 24 de
vie, 6 de dégâts), guerrier (hache et grand bouclier, 40, 10, plus lent),
vagabond (lame et petit bouclier, 18, 8, plus vif). Ils restent près de leur
camp et errent ; à `sight_distance` m (14), ils voient le joueur (à pied ou
à cheval, pas dans l'eau ni en barque), le poursuivent au pas de course
(3,4 m/s : on les distance en courant), s'arrêtent à portée et frappent (un
coup lent, 0,95 s, qui porte à mi-geste si le joueur est encore devant eux) ;
au-delà de `leash_distance` m de leur camp, ils y retournent et guérissent.
Touchés : sonnés 0,45 s, repoussés, tournés vers le joueur ; une barre de vie
s'affiche au-dessus d'eux 5 s. Morts : ils tombent, le corps reste couché
3,5 s puis s'enfonce dans le sol en 2,5 s (le modèle descend, rien n'est
dessiné sous le sol) et disparaît ; le squelette revient à son camp
`respawn_time` s plus tard, quand le joueur est loin. Couché, son sprite est
mis à la profondeur du bout du corps le plus proche de la caméra (à celle des
pieds, l'herbe devant eux recouvrait le reste du corps : on ne voyait que les
pieds). Collisions avec rochers, troncs, maisons ; ils ne se marchent pas
dessus, et le joueur à pied ne les traverse pas. Seuls ceux à moins de
120 m vivent. Rendu : un modèle par sorte (shader du chevalier), posé juste
avant d'être dessiné (`CharacterModel::pose` : repos, marche, course selon la
vitesse et la foulée, plus coup, coup reçu ou chute), une passe ASCII par
squelette visible (les 4 plus proches du centre de l'écran).
**Loups et araignées** (modèles Quaternius CC0 :
`assets/models/beasts/SOURCE.md`). Mêmes camps que les squelettes, selon le
pays : meutes de 3 à 5 loups dans les prairies, forêts tempérées, taïga et
toundra (20 de vie, 5 de dégâts, morsure en 0,7 s, 6 m/s : on ne les sème
qu'à cheval), araignées seules ou par deux dans les bois denses et les
marais (30 de vie, 8 de dégâts, 2,5 m/s) ; ~180 loups et ~80 araignées sur
Tivia. Les loups voient le joueur à 20 m (les araignées à 10, les squelettes
à 14) ; un loup s'enfuit à toute allure, dos au joueur, quand il lui reste
moins de 35 % de vie ou que sa meute a perdu la moitié des siens, puis
rentre au camp au bout de 6 s (une meute décimée ne revient pas à la
charge). L'araignée, de 2,4 à 4,8 m et face au joueur, bondit sur lui
(animation `Spider_Jump`, arc de 0,5 m, 0,55 s) et mord à l'atterrissage
s'il y est encore. Sa morsure est **venimeuse** : 2 de vie perdus par
seconde pendant 4 s (relancé à chaque morsure, l'armure n'y fait rien) ;
la jauge de vie verdit et les bords de l'écran battent en vert ; l'herbe de
rive (raccourci) arrête le venin (`cure = venom` dans `items.ini`). Rendu comme les chevaux (`AnimalModel`, shader du chevalier), avec
en plus une action à un moment donné (morsure, coup reçu, chute :
`poseAction`) et les noms d'animations de chaque bête (l'araignée n'a ni
galop ni coup reçu ; ses animations sont préfixées `SpiderArmature|`).
Lumière propre des ennemis (`[enemies] self_light`, shader `character.fs`) :
un fond de clarté et un liseré, pour qu'ils se détachent de la nuit loin de
la lanterne ; 0 par défaut (choix d'ambiance : silhouettes sombres hors de
la lumière, 0,6 les rend bien lisibles).
**Coups reçus et mort.** Un coup de squelette retire sa force, réduite par
l'armure portée (dégâts x 30 / (30 + armure), au moins 1 : avec casque,
cape, cotte et bottes, 15 d'armure, un guerrier enlève 7 au lieu de 10 ;
le bouclier compte dans l'armure). À pied, le chevalier sursaute (Hit_A,
~0,45 s), mais pas pendant un coup et au plus une fois par seconde (une
meute ne le cloue pas sur place), et recule d'un pas ; les bords de l'écran
rougissent un instant ; la jauge de vie garde sa traînée claire. À zéro :
il tombe (Death_A, couché, de cheval s'il était monté), les squelettes
retournent à leur camp, l'écran s'assombrit sur « Vous êtes mort », puis
4,5 s plus tard le jeu reprend la partie sauvegardée la plus récente (au
moins la moitié de la vie) ; sans partie (ou en capture), au point de
départ, remis sur pied. La sauvegarde automatique attend la fin du combat
(un squelette qui poursuit, frappe ou est sonné à moins de 30 m) et une vie
d'au moins 25 % ; en quittant, de même : on ne reprend jamais au bord de la
mort. Pas de vie qui revient seule : potions, pain, herbes.
**Butin et cueillette** (`world/pickups.*`, `render/pickup_renderer.*`,
section `[loot]` d'`items.ini`). Un ennemi tué laisse un **sac de butin** à
côté de son corps, du côté du joueur : de l'or (squelettes : 2 à 9 pièces)
et des objets tirés selon la table de sa sorte (squelette : potion 12 %, pain
20 %, herbe 15 % ; loup : peau de loup 90 % ; araignée : soie 85 %, herbe
25 %). Pas de sac s'il n'y a rien. Le sac reste 3 min. Des **touffes
d'herbe de rive** poussent au bord des rivières et des lacs, pas de la mer
(~590 sur Tivia, 1 ou 2 brins chacune). Cueillies, elles repoussent au bout
de 10 min. Interagir (`E`) à moins de 1,6 m ramasse (avant la barque et le
cheval) : l'or d'abord, puis les objets un à un tant qu'ils tiennent : une
case libre (ou une pile de cet objet pas encore pleine), et un poids porté
qui ne dépasse pas `max_weight` (40 kg). Ce qui ne tient pas reste dans le
sac de butin ou le coffre (« Sac plein : le reste est laissé », « Trop
lourd : le reste est laissé »). Sac plein (plus aucune case libre) ou poids
au maximum : rien n'est ramassé, pas même l'or (« Sac plein : rien n'est
ramassé », « Trop lourd : rien n'est ramassé »). Seule exception : un objet
qui complète une pile du sac sans dépasser le poids. Le même contrôle sert
aux achats (`Inventory::canCarry`). Chaque prise s'affiche au-dessus de
l'indication (« + 8 or », « + 1 Pain de seigle »), 2,6 s, quatre au plus.
Rendu en glyphes refaits à chaque image, comme les barques. Le sac est fait
de blocs `█` beiges serrés, d'un nœud `^` et d'un éclat d'or `•` qui
scintille. La touffe a 9 brins vert pâle (`ψ  Y`) qui plient au vent et
deux fleurs crème. Les deux sont plus gros que nature et clairs, pour qu'on
les voie la nuit. Celui qu'Interagir prendrait est un peu plus clair. Leurs
glyphes sont avancés de 0,7 m vers la caméra le long du rayon de vue (même
place à l'écran) : sinon, l'herbe haute devant eux les cachait. La partie
garde les sacs au sol (section `[pickups]`, `loot` : place, contenu, temps
qu'il leur reste) et les touffes cueillies (`herbs` : graine de la touffe,
temps avant qu'elle repousse).
**Coffres.** Un camp de squelettes sur trois environ (`[loot] chest_camps`,
0,35 : 44 sur Tivia) a un coffre près de son centre, hors des troncs,
rochers et maisons. Son contenu vient de la table `chest` (15 à 40 pièces
d'or, potion, pain, herbe, torche, parfois dague, anneau, amulette, clé). Il
est tiré avec la graine du camp : le même à chaque chargement. Interagir
(« E : ouvrir le coffre ») prend tout, comme un sac. Si le sac est plein, le
reste attend dedans (« fouiller le coffre »). Un coffre ouvert reste ouvert,
vidé ou non. La partie garde les coffres ouverts et ce qui y reste
(`[pickups] chests` : graine du camp, or, objets). Une partie plus ancienne
(`[world] chests`, graines seules) les recharge ouverts et vides. Rendu : un
coffre de chêne sombre de 1 m de large, plus
gros que nature pour qu'on le repère dans le camp. Deux rangs de planches
`█`, quatre coins et deux bandes de fer (`|`), une plaque de serrure avec
un anneau doré (`o`), un couvercle bombé. Ouvert : le fond sombre sur toute
la profondeur, le couvercle basculé en arrière, et de l'or qui déborde
(pièces `o` et éclats `•` qui scintillent) tant qu'il reste quelque chose.
Les rangs sont espacés d'environ 0,16 m à l'écran (haut de l'écran = k y - z) :
ils se touchent, sans jour entre eux.
**Marchands** (`world/merchants.*`, `core/trade_screen.*`, section
`[merchant]` d'`items.ini`). Un marchand par capitale, ville et maison de
marchands (120 sur Tivia). Il est debout sur une place libre au plus près du
centre du lieu : ni maison, ni tronc, ni rocher, ni eau, ni pente raide. Il
est tourné vers le sud (face à la caméra) et joue l'animation de repos. Deux
apparences, tirées au hasard par ville : le voyageur (Ranger KayKit, cape,
sans carquois) et le fourreur (Barbarian, chapeau d'ours). Rendu comme les
squelettes : un modèle par apparence, posé juste avant d'être dessiné, et une
passe ASCII par marchand visible (les 2 plus proches du centre de l'écran).
Le joueur ne le traverse pas. Interagir (« E : parler au marchand ») à moins
de 2 m ouvre l'**écran de commerce**, et le jeu est en pause. À gauche, ce
qu'il vend, au prix de la valeur de l'objet. À droite, le sac, que le
marchand rachète à `sell_rate` (50 %) de la valeur. Ce qu'on lui vend, il
le revend. En bas, la fiche de l'objet survolé ou choisi. Un achat ou une
vente porte sur un objet. Double-clic, clic droit ou Entrée pour acheter ou
vendre, haut et bas pour changer de ligne, gauche et droite pour changer de
liste, molette pour faire défiler, Échap ou `E` pour fermer. Un prix qu'on
ne peut pas payer (le joueur, ou le marchand pour une vente) est en rouge, et
un message dit pourquoi. Stock : `always` (tous : 5 potions, 8 pains,
6 herbes, 3 torches), plus `sometimes_count` objets tirés dans
`sometimes` avec la graine du marchand (les mêmes à chaque chargement).
`gold` : 300 pièces d'or par marchand. La partie garde l'or et le stock des
marchands avec qui on a commercé (`[merchants] stock`) ; les autres ont leur
stock de départ. Sac plein, pas d'achat : il faut une case libre (ou une pile
de cet objet pas encore pleine) et que le poids porté plus celui de l'objet
ne dépasse pas `max_weight` (40 kg). Le prix est alors en rouge, et le
message dit si c'est la place ou le poids.
**Habitants** (`world/villagers.*`). Au chargement (même tirage à chaque
fois, pas sauvegardés) : capitale 12 à 16 habitants et 2 gardes, ville 6 à
10, maison de marchands 3, fort 4 gardes, auberge 2 ou 3 voyageurs (1 188 sur
Tivia), chacun sur une place libre autour du centre du lieu (`clearSpot` :
terre ferme, pente douce, ni maison, ni tronc, ni rocher à moins de 0,5 m).
Seuls ceux à moins de 120 m vivent. Ils flânent d'un point libre à un autre
dans un rayon de 20 m (capitale), 15 m (ville) ou 8 m (auberge), à 0,95-1,3 m/s,
avec des pauses de 3 à 10 s ; s'ils butent sur un obstacle, ils s'arrêtent
et repartent ailleurs. Les gardes font une ronde de 8 m entre leur poste et
un point fixe. Le joueur à moins de 2,5 m : ils s'arrêtent et se tournent
vers lui ; il ne les traverse pas. Apparences (KayKit, même squelette que le
chevalier) : garde (chevalier, épée et bouclier), barbare, rôdeur (sans
carquois), mage, voleur, voleur encapuchonné (sans masque). Rendu comme les
squelettes : une passe ASCII pour chacun des 16 plus proches du centre de
l'écran (une capitale entière). Chacun coûtait ~0,4 ms (pose et rendu)
avant la déformation des modèles sur le GPU ; voir « Vitesse » plus bas.
**Parler** (`core/dialogue.*`, `assets/data/npcs.ini`). Interagir à moins de
2 m d'un habitant (« E : parler à l'habitant », « au garde », « au
voyageur » ; ramasser et le marchand passent avant). Sa phrase s'affiche
dans une bulle au-dessus de sa tête (`Hud::drawBubble` : lignes de 30
caractères environ, fond sombre bordé d'or, pointe vers lui), 5 s, puis
s'efface (ou dès qu'on s'éloigne de 8 m). Chaque habitant dit à tour de rôle
les phrases de son rôle (`[townsfolk]`, `[guard]`, `[traveler]` : `line1`,
`line2`...) ; `{lieu}` devient le nom du lieu. Une réponse sur
`[rumors] chance` (0,4) est une **rumeur** calculée sur la carte à cet
instant : le camp ennemi le plus proche (squelettes, loups ou araignées, à
moins de `range` m), le coffre pas encore ouvert le plus proche, ou la
ville voisine et un objet que vend son marchand. `{direction}` : « au
nord », « au sud-est », « à l'ouest »... (8 secteurs) ; `{distance}` :
« à 350 m » (au 50 m près), « à 2,5 km » (au 500 m près), « à 12 km ». Le
journal écrit chaque phrase (`TALK: ...`).
**Gardes et foule.** Un ennemi debout à moins de 20 m d'un garde (et à moins
de 35 m de son poste) : le garde court vers lui (3 m/s) et frappe toutes les
1,3 s (9 de dégâts, le coup porte à mi-geste ; le butin est pour le
joueur) ; ensuite il retourne à son poste et reprend sa ronde. Les ennemis
ne visent pas les gardes. Un ennemi à moins de 15 m d'un habitant : il court
vers le centre du lieu et y attend. Les habitants proches s'écartent les uns
des autres (pas de chevauchement). Un voyageur tient une chope, un mage son
bâton (objets KayKit, choisis au moment du dessin). Sons : leurs pas à moins
de 15 m (selon le sol), un brouhaha de ville selon combien sont à moins de
25 m. **Habitants affichés** (Paramètres > Graphismes : 8, 16, 24 ; gardé
dans `settings.ini`) : nombre de passes ASCII. Note : les camps ennemis
sont à plus de 350 m des lieux et les ennemis ne s'en éloignent pas de plus
de 40 m ; les gardes ne combattent donc que si un ennemi entre dans le lieu.
**Inventaire** (`I`, ou menu > Inventaire ; `core/inventory.*`,
`core/inventory_screen.*`, `assets/data/items.ini`). Le jeu est en pause.
Trois panneaux dans le style du menu : le **sac** (onglets Tout, Armes,
Armures, À utiliser, Divers ; grille de 40 cases ; places et poids), l'**équipement**
autour du chevalier (tête, cape, torse, mains, jambes, pieds ;
cou, deux anneaux, main droite, main gauche ; 4 raccourcis pour les objets à
utiliser) et la **fiche** (vie, endurance, attaque, armure, poids porté, puis
l'objet survolé ou choisi : catégorie, rareté, valeurs comparées à ce qui est
porté au même endroit en vert ou rouge, poids, valeur, description). Le
chevalier est dessiné en symboles comme dans le jeu (une passe ASCII à part,
caméra de face), à sa place dans le monde (sa lanterne l'éclaire) ; il tourne
doucement, ou à la souris. **Équipement visible** (en jeu comme dans
l'inventaire) : chaque objet porté montre ses pièces du modèle (clé `look`
d'`items.ini`, noms des maillages glTF) : casque, cape, cotte de mailles
(corps et bras du chevalier), pourpoint de cuir (corps et bras du rôdeur
KayKit), bottes (jambes du chevalier) ; case vide : pièces de `[look]
bare_<case>` (torse nu et jambes du barbare KayKit), rien pour la tête et la
cape. Ces pièces viennent d'autres personnages KayKit du même squelette
(`[look] files`), ajoutées au modèle au chargement (os renumérotés par nom).
Armes et bouclier (clé `model`) : modèles KayKit fixes posés sur l'os de la
main (`handslot.r`, `handslot.l`), à 70 % (le chevalier a la tête réduite) ;
rangés en nageant et en ramant. Gants, amulette, anneau et calotte de cuir
n'ont pas de pièce dans le pack gratuit : rien ne change. Souris : clic pour
choisir, double-clic ou clic droit pour porter ou retirer, glisser-déposer
entre le sac et les cases (les cases qui conviennent s'éclairent) ; clavier :
flèches ou touches de déplacement (de case en case, vers la plus proche dans
la direction), Entrée, Tab pour l'onglet. Les objets sont décrits dans
`items.ini` (nom, texte, catégorie, emplacement, rareté, poids, valeur,
attaque, armure, soin, pile) avec le contenu de départ (or, sac, objets
portés). Icônes : images en pixel art (`assets/icons/items/<id>.png`, 34 px,
agrandies d'un nombre entier de fois pour rester nettes), tirées par
`tools/item_icons.py` d'un pack CC0 (voir `assets/icons/items/SOURCE.md`) ; à
défaut d'image, un dessin en symboles (`icon1..3` dans `items.ini`). Case
d'équipement vide : silhouette sombre d'un objet qui s'y porte. Pas encore
d'objets à trouver dans le monde.
**Parties sauvegardées** (`core/save_game.*`). Un fichier texte lisible par
partie dans `saves/` (ignoré par git) : `partie_1.ini` à `partie_3.ini`
(emplacements), `partie_auto.ini` (sauvegarde automatique : toutes les 5 min
de jeu et en quittant), chacun avec l'exploration de sa carte à côté
(`partie_<n>_explored.bin`). On y garde ce qui change en jouant : position et
orientation, vie, mana, endurance, inventaire (or, sac case par case,
équipement, raccourcis ; objets par leur id d'`items.ini`), son cheval
apprivoisé (lequel, où, monté ou non), la barque où l'on est assis, le temps
qu'il fait, le temps de jeu et le lieu. Le reste (relief, objets, chevaux
sauvages, barques) est recréé à l'identique au chargement ; les barques et
les chevaux sont remis à leur tirage avant d'appliquer la partie. Au
lancement, l'écran titre propose de reprendre la partie la plus récente de la
carte (Continuer : date écrite dans le fichier) ; avant d'en choisir une, il
relit l'ancien
`saves/<carte>_explored.bin`. Écriture à côté puis remplacement : un arrêt
en pleine écriture ne laisse pas de partie à moitié écrite. Une partie
d'une autre carte ou d'une autre version est refusée. En capture, rien
n'est lu ni écrit, sauf `--load` / `--save` (essais).
Les réglages sont gardés dans `saves/settings.ini` (ignoré par git), écrit à
chaque changement et en quittant. `--no-vsync` et `--no-aa` passent devant ;
en capture (`--screenshot`, `--record`), le fichier n'est ni lu ni écrit.

Options :

| Option | Effet |
|---|---|
| `--radius <m>` | rayon de l'île (défaut : `island_radius` de `materials.ini`, 40 m) |
| `--weather <nom>` | force un temps : `calme`, `plat`, `vent`, `tempete`, `bruine`, `pluie`, `orage`, `brouillard` |
| `--weather-speed <x>` | cycle météo x fois plus rapide (aperçu) |
| `--no-aa` | sans MSAA ni bords adoucis |
| `--distance <m>` | distance de départ de la caméra |
| `--test-island` | petite île de test au lieu de la carte (aussi avec `--radius`) |
| `--overview` | affiche la grande carte (comme la touche M), pour les captures |
| `--map-zoom <m/px>` | grande carte ouverte à ce zoom, centrée sur le joueur |
| `--map-darkness <0..1>` | ambiance de la carte du jeu : 0 claire, 1 nuit (sinon `[map] darkness`) |
| `--menu <page>` | menu ouvert au départ (`main`, `settings`, `graphics`, `controls`, `save`, `load`), pour les captures |
| `--reveal-all` | toute la carte explorée (essais, captures) |
| `--spawn <x,z>` | point de départ du joueur, en mètres (ex. `-0.9,-11.8` : derrière une colonne de la ruine) |
| `--goto <lieu>` | départ dans un lieu de la carte (`places.json`, sans tenir compte des majuscules ; ex. `Portster`) |
| `--3d` | ancien rendu 3D (caméra inclinée), pour comparer |
| `--fov <deg>` | rendu 3D : angle de vue, même cadrage (défaut 18 : téléobjectif ; 40 : perspective marquée) |
| `--target <x,z>` | caméra libre, point visé au départ, en mètres (ex. `0,25` : la mer au sud) |
| `--autopilot` | le personnage suit un trajet scripté (repos, marche en arc, course) |
| `--autopilot-water` | trajet dans l'eau : entrée dans la mer, puis longe la côte (parti du large : à la nage) |
| `--swim-pose` | animations de nage même sur la terre (essai) |
| `--boat` | départ assis dans la barque la plus proche |
| `--horse` | départ sur le cheval le plus proche (apprivoisé) |
| `--inventory` | inventaire ouvert au départ (captures) |
| `--vitals <v,m,e>` | vie, mana, endurance de départ (captures) |
| `--interact-at <s,s...>` | essai : appuie sur Interagir à ces instants (monter, descendre, ramasser, parler) |
| `--attack-at <s,s...>` | essai : appuie sur Attaquer à ces instants (coups, enchaînements) |
| `--new-game` | nouvelle partie, sans écran titre |
| `--title` | écran titre au départ, même en capture |
| `--sound` | le son joue aussi en capture (sinon silence) |
| `--load <n>` | reprend la partie `n` (0 = automatique, 1 à 3), même en capture |
| `--save <n>` | capture : écrit la partie `n` à la fin (essais de sauvegarde) |
| `--record <dossier>` | enregistre 15 images par seconde pendant `--seconds`, puis quitte |
| `--no-vsync` | images aussi vite que possible (mesure de performance) |
| `--screenshot <fichier>` | capture automatique, voir ci-dessous |
| `--seconds <s>` | temps de jeu rendu avant la capture (défaut 3) |

## Capture d'écran automatique

Rend 3 secondes de jeu (temps simulé à pas fixe, donc reproductible), enregistre
l'image, écrit la durée moyenne d'une image dans la console (`PERF:`) et quitte :

```powershell
.\build\release\Evernight.exe --screenshot screenshots\etape1.png
```

## Régler les matières sans recompiler

Toutes les recettes (sable, herbe, brins, mousse, pierre) et la génération
des rochers et colonnes sont dans [`assets/data/materials.ini`](../assets/data/materials.ini).
Modifie une valeur, enregistre, puis appuie sur `F5` dans le jeu : l'île est
reconstruite (environ 0,25 s). Pendant le développement, le jeu lit ce fichier
directement dans le dépôt.

## Chaîne Blender

Les rochers de `assets/models/rocks/` sont fabriqués par un script Blender
(aucun fichier `.blend` n'est ouvert ni modifié) :

```powershell
& "C:/Program Files/Blender Foundation/Blender 5.1/blender.exe" --background --factory-startup --python tools/make_rock.py -- --count 3 --seed 1 --out-dir assets/models/rocks
```

Chaque rocher a deux matériaux Blender, `stone` et `moss`. **Un matériau
Blender = une recette du jeu** : le nom désigne la section de même nom dans
`materials.ini`. Les faces `stone` reçoivent le shader de pierre ASCII, les
faces `moss` une teinte verte et des bulles de mousse posées en
échantillonnant la surface. Après avoir relancé le script, `F5` dans le jeu
recharge les modèles.

## Carte (Azgaar)

La carte du monde, Tivia (~25 × 14 km), est dessinée avec
[Azgaar's Fantasy Map Generator](https://azgaar.github.io/Fantasy-Map-Generator/).
Ses sources sont dans `map/` : la sauvegarde Azgaar (`map.map`, à rouvrir dans
Azgaar pour la modifier) et l'export JSON complet (Tools > Export > JSON
« Full »).

Le script `tools/azgaar_import.py` (Python, avec numpy et Pillow) convertit
l'export en données pour le moteur, dans `assets/maps/tivia/` :

```powershell
python tools/azgaar_import.py "map/Tivia Full 2026-11-27-16-32.json" assets/maps/tivia
```

- `terrain.bin` : grilles régulières de 8 m (hauteur lissée, mer et lacs,
  biome) et niveau de chaque lac (version 2) ; format décrit en tête du
  script. Pour le lissage des hauteurs, un lac compte à la hauteur de sa
  surface (sinon ses rives seraient tirées sous l'eau). Terre coupée par le
  bord de la carte d'Azgaar (Tivia : la péninsule de Leigh et Treley touche
  le bord sud) : la grille est prolongée au-delà de ce bord et chaque
  tronçon de terre s'y referme en pointe arrondie un peu irrégulière, puis
  la mer (sans cela, le monde et la carte s'arrêtaient sur une ligne
  droite) ; les coordonnées du monde ne changent pas ;
- `map.json` : biomes (noms, couleurs), lacs (niveau de l'eau), rivières et
  routes (lignes en mètres) ;
- `routes.bin` : grandes routes et chemins pour le moteur (les routes
  maritimes restent dans `map.json`) ;
- `rivers.bin` : rivières pour le moteur (tracé de la source à
  l'embouchure, largeurs d'Azgaar) ;
- `places.json` : lieux retenus pour le jeu (capitales, villes, forts, lieux
  remarquables), **à modifier à la main** ; le script ne l'écrase jamais.
  `places.seed.json` contient tous les lieux d'Azgaar (bourgs et villages
  compris) pour en recopier ;
- `preview_overview.png`, `preview_height.png` : aperçus à comparer avec la
  carte d'Azgaar.

Seuls `places.json` et les sources de `map/` sont suivis par git : le reste
se régénère en ~15 s avec la commande ci-dessus. Coordonnées du moteur :
mètres, x vers l'est, z vers le sud, origine au centre de la carte.
Azgaar donne les grandes lignes (une cellule ≈ 200 m) ; le détail plus fin
est ajouté par le moteur.

Dans le jeu (section `[map]` de `materials.ini`) : le monde est la carte si
`terrain.bin` existe, sinon la petite île de test (message dans la console).
Les hauteurs Azgaar (20 = côte, 100 = plus haut sommet) deviennent des
mètres (`vertical_scale`, 60 m ; `height_curve` aplatit les plaines), avec
des bosses ajoutées par le moteur (`detail`, nulles sur la côte). La côte
vient d'une distance à la côte calculée au chargement (transformée en
distance exacte sur la grille de 8 m) : plages de largeur variable
(`beach`), eau où l'on marche, masque de l'eau. Départ : le lieu `spawn` de
`places.json` (Bolceston).

**Carte du jeu** (`render/world_map.*`, `world/exploration.*`,
`shaders/world_map.fs`), dans l'esprit de Zelda ou Genshin. Une mini-carte
ronde en haut à droite (touche N), centrée sur le joueur, nord en haut, 100 m
de rayon ; la grande carte (touche M) : molette pour zoomer autour du
curseur, clic glissé pour se déplacer, espace pour revenir sur soi ; le
joueur ne bouge pas tant qu'elle est ouverte. Les zones explorées (un disque
de `[map] reveal_radius` m autour du joueur, sur une grille de 16 m,
sauvegardée avec chaque partie) sont peintes : couleurs des
zones (biomes d'Azgaar adoucis), relief ombré, courbes de niveau tous les
5 m (plus marquées tous les 20 m), eau plus sombre au large, trait de côte,
forêts (plus sombres, tachetées de houppiers ; densité des forêts du monde,
une case par 32 m) et de près les arbres un par un, rivières (largeur réelle,
trait fin à la source), routes, ponts, et de près les maisons et les
lanternes ; chevaux apprivoisés (disque sombre cerclé d'or) et, de près,
chevaux sauvages (points bruns) ; lieux découverts (icône par sorte, noms
selon le zoom), joueur en flèche, zone vue à l'écran. Ailleurs, sur un fond sombre quadrillé (1 km), on ne voit que les
côtes et les frontières des zones en pointillés ; un bord nuageux sépare les
deux. Rendu en deux temps : le contenu exploré dans une image cachée, puis
posé à l'écran par le même shader, mêlé au fond selon la texture des zones
explorées. La côte de la carte est lissée (la grille de 8 m dessinerait des
marches). `--reveal-all` : toute la carte explorée ; `--map-zoom <m/px>` :
grande carte ouverte, centrée sur le joueur. En capture, l'exploration part
de zéro et n'est pas sauvegardée. Si la grille de la carte change de taille
(carte réimportée), la partie commune de l'exploration sauvegardée est
reprise (le fichier garde le coin nord-ouest de sa grille, version 2).

Ambiance : `[map] darkness` (0 = carte claire façon parchemin, 1 = carte de
nuit, par défaut ; `--map-darkness` pour essayer) assombrit les
couleurs, les désature et les refroidit un peu, pour rester dans
l'ambiance sombre du jeu ; routes, rivières et maisons suivent, les
lanternes restent vives (points de lumière sur la carte).

**Côtes et lacs.** Les côtes d'Azgaar suivent les bords de ses cellules
(lignes droites de ~200 m) : un bruit (`shore_noise`, ±6 m au plus) les rend
sinueuses, pour tout ce qui lit la distance à la côte (sol, joueur, objets).
Chaque lac est à son niveau (surface Azgaar, convertie comme le relief ; à
défaut, la plus basse de ses rives) : son fond y est (on y marche et s'y
enfonce comme dans la mer), la terre descend doucement jusqu'à l'eau sur
`lake_shore` m, ses plages sont étroites (`lake_beach`). À Tivia, la plupart
des lacs sont presque au niveau de la mer ; le grand lac est à 2,6 m, le
plus haut à 7,4 m.
Au bord de la mer aussi, la terre descend jusqu'au niveau de l'eau sur
`lake_shore` m, et le sol est au niveau de l'eau dans la mer : sinon, sur une
côte raide, le sol interpolé entre une case de terre haute et une case de
mer restait au-dessus de l'eau sur plusieurs mètres (côte ondulée comprise),
et le relief opaque cachait l'eau (bande noire le long du rivage, à bords
droits là où s'arrêtent les zones qui ont ce relief).

Rendu : le plan de la mer (y = 0), puis un rectangle par lac, à son niveau.
Le masque de l'eau a un texel par case de la carte (8 m), centres alignés :
le filtrage bilinéaire du GPU refait exactement la lecture du moteur. Il
garde la distance lisse à la côte en flottants (sans arrondi), et une
seconde texture le numéro de l'étendue d'eau la plus proche. Le shader
ajoute le même bruit des côtes que le moteur (mêmes hasards entiers,
`shoreWiggle`) : l'eau touche le sable sans fente, même dans les coins ; il
abandonne les points d'une autre étendue d'eau. Le reflet est retourné sous le niveau de l'eau
la plus proche du centre de l'écran ; la ligne de flottaison du personnage
suit le niveau de l'eau où il est.

**Rivières** (`rivers.bin`, `world/rivers.*`, section `[rivers]`). Azgaar
donne le tracé par les centres de ses cellules (~200 m) et une largeur en
unités de dessin à la source et à l'embouchure : le moteur la convertit en
mètres (~3 m à la source, 4 à 16 m à l'embouchure ; au plus 2 fois
`wade_distance`, donc on les traverse toutes à gué, enfoncé jusqu'à la
taille au milieu des plus larges). Le tracé est lissé (Catmull-Rom, un point
tous les 6 m) puis déplacé de côté par un bruit (méandres, nuls aux
extrémités : confluents et embouchures restent en place). Le niveau de l'eau
suit le terrain sous l'axe sans jamais remonter (minimum depuis la source),
un peu en dessous (`drop`) : le relief est creusé jusqu'à lui (lit au niveau
de l'eau, berge en pente douce sur `bank` m), parfois en gorge quand la
vallée remonte. Pour tout ce qui lit la distance à la côte (sol, joueur,
rochers, arbres, roseaux), une rivière est de l'eau comme la mer, avec des
plages étroites comme les lacs. Rendu : un ruban par rivière à son niveau
(qui descend vers l'aval), découpé par le même shader que la mer ; la
distance à la berge vient du ruban lui-même (bord, axe, bord ; coins en
onglet dans les virages), et les vagues descendent avec le courant
(`flow`). Dans la mer ou un lac, le ruban s'efface : leur plan prend le
relais.
Une rivière née sur la terre (pas d'un lac) part d'un filet d'eau qui
s'élargit sur 70 m ; ses plages de galets s'amincissent avec elle (ruisseau
de moins de 2 m), et le ruban déborde moins sous la berge. Les bouts du
ruban sont prolongés d'une demi-largeur : le lit, compté comme de l'eau,
finit en demi-cercle au-delà du dernier point, et restait sinon à nu (tache
sombre).

**Ponts** (`Island::buildBridges`). Chaque route est parcourue mètre par
mètre : un passage dans une rivière (pas la mer ni un lac) de moins de 45 m
devient un pont droit, qui déborde de 2,5 m sur chaque berge ; deux ponts à
moins de 6 m l'un de l'autre n'en font qu'un (324 à Tivia). Le tablier part
du sol à chaque bout et fait une bosse (arc) pour passer à 0,9 m au moins
au-dessus de l'eau. Sur le tablier, le joueur est au sec (ni enfoncement ni
anneaux) et peut toujours marcher. Rendu (`buildBridge`) : fond plein `█`
sombre (carrés deux fois plus grands que le pas : le symbole n'occupe que
60 % de sa case), planches `=` en travers, poteaux `|` et garde-corps dont
le symbole suit la direction du pont à l'écran (`| / - \`), couleurs du bois
(`[wood]`). Rien ne pousse sous le tablier.

**Bâtiments** (`[places]` : nombre de maisons par sorte de lieu,
`house_style`). Les maisons forment une couronne autour de la place (deux
si besoin) ; une maison est sautée si elle tomberait sur une route (les rues
arrivent ainsi sur la place), dans l'eau, sur une pente ou sur une voisine.
La porte donne sur la place. Quatre sortes (`world::BuildingType`) :
chaumière (soubassement de pierre, colombages, toit raide, cheminée),
maison de ville (rez-de-chaussée en pierre, étage à colombages en
encorbellement, pignon sur rue), longère (deux niveaux, faîte est-ouest),
tour ronde (une par capitale et par fort : pierre, meurtrières, toit
conique, girouette). Collision : le rectangle de la maison (on longe les
murs). Rendu en glyphes (`buildGlyphHouse`) : en vue 2D on voit la façade
sud et le toit. Pierre en blocs `▓` de tons variés et joints `░`, enduit `░`
entre poteaux et poutres `| =` avec croix de Saint-André `/ \`, porte en
planches sous un arc de pierre avec ferrures, fenêtres à petits carreaux `#`
éclairées avec volets `▌ ▐` et appui `_`, toit en ardoise, bardeaux, chaume
ou tuiles, faîte affaissé, bord d'égout irrégulier, mousse par taches ;
tonneaux, caisses, lanterne près de la porte. Les glyphes du toit sont
décalés vers la caméra le long du regard (même place à l'écran) pour passer
devant la silhouette pleine du pan incliné. Comme les arbres, un bâtiment
devant le joueur s'ouvre en trou tramé. `house_style = text` : maisons en
blocs de texte comme les rochers (plus simples, plus lentes).

**Lumières des villes et des chemins** (`render/light_map.*`, section
`[fire]`). Les shaders ne gèrent que 8 lumières ponctuelles (feux, lanterne
du joueur) ; les lumières fixes du monde passent par une **carte de
lumière** : à chaque image, chacune est peinte vue de dessus, en disque
additif (même atténuation que les autres), dans une texture de 512² qui
couvre un carré autour du centre de l'écran (2,4 fois la hauteur visible).
Tous les shaders éclairés lisent cette texture au point éclairé
(`mapLights` dans `lighting.glsl`) : sol, herbe, arbres, façades, eau,
personnage. Autant de lumières qu'on veut (quelques centaines à l'écran,
moins de 0,1 ms). Chaque maison éclaire devant ses deux façades (fenêtres),
une sur deux a une lanterne près de la porte, et des lampadaires (poteau,
potence, lanterne) jalonnent les routes : tous les 14 m près des lieux
habités, 32 m sur les grandes routes, 26 m sur les chemins des régions
éclairées (un bruit de ~700 m : `lamp_regions` = part des régions
éclairées), aucun ailleurs (régions sauvages, dans le noir). Les lanternes
vacillent. À Tivia : ~2 000 façades éclairées, ~9 000 lanternes.

Les lampadaires (`world::LampStyle`, `buildLampPost`) varient selon la
zone : potence en bois avec lanterne pendue vers la route, pilier de pierre,
double lanterne sur un poteau de fer forgé (capitales), torchère (chemins,
forts), brasero sur trépied (forts). La lanterne est une cage de fer `[ ]`
autour d'une flamme `*`, sous un chapeau `^` ; torches et braseros ont des
flammes nues qui plient au vent. Pour que la lumière parte visiblement de
sa source : un halo (deux disques additifs, qui vacillent) entoure chaque
flamme (`Atmosphere::drawLampGlows`), et le centre de la flaque de lumière
au sol est sous la flamme (au bout de la potence). Matières des lampadaires
sombres : fortement éclairées par leur propre lanterne, elles se découpent
en silhouette. Couleurs trop fortes : la valeur la plus forte est comprimée
au-delà de 0,8 sans changer la teinte (`softClip`, `lighting.glsl`) au lieu
de tout écrêter en blanc.

**Routes et lieux.** Sur la carte, les sentiers tirés d'un bruit cèdent la
place aux routes d'Azgaar (`routes.bin`, `world/roads.*`) : grandes routes
et chemins (`[roads]` : largeurs, méandres). Azgaar relie les centres de ses
cellules (~155 m entre deux points) : le tracé est lissé (courbe de
Catmull-Rom, un point tous les 6 m) puis déplacé de côté par un bruit
(méandres, nuls aux extrémités pour que les routes se rejoignent). Les
segments sont rangés dans une grille de cases de 32 m. La route garde le
rendu des sentiers (terre battue, herbe éclaircie, rochers et décor
écartés) ; le feuillage des arbres aussi s'en écarte (vue de dessus, il la
cachait). Chaque lieu de `places.json` (`[places]`, selon sa sorte :
capitale, ville, fort, lieu remarquable) reçoit une clairière (ni arbre, ni
rocher, ni bois mort), un sol aplani à la hauteur de son centre, une place
en terre battue et une pierre levée au centre : repères provisoires, en
attendant les bâtiments. `--goto <lieu>` y fait partir le joueur ; le HUD
donne le lieu le plus proche et sa distance.

**Biomes** (sections `[biome.N]`, N = numéro de biome d'Azgaar, liste dans
`map.json`) : chaque biome règle le sol hors des plages (`ground` : herbe,
sable pour les déserts, neige pour les glaciers, jusqu'à l'eau), la part
couverte de forêt (`forest`, vraie part du sol), les densités d'arbres et de
rochers (`trees`, `lone` pour les arbres isolés, `rocks`), les **espèces
d'arbres** et leurs poids (`species = oak 65 birch 25 pine 10`), la part des
brins debout (`blades`) et des teintes qui multiplient les couleurs des
recettes (`grass_tint` pour l'herbe, les brins et le décor, `sand_tint`,
`tree_tint`). Un décor peut être réservé à des biomes (`biomes = 9 10` ;
`test` = l'île de test) ou poussé partout sur l'herbe d'un biome (un numéro
dans `habitat` : les roseaux couvrent les marais, `habitat = shore 12`).
Biome sans section : herbe, première espèce, forêt de `[trees] forest_cover`.

Ce que donne Tivia : savane jaune à acacias isolés et touffes sèches ;
prairie à bosquets de chênes, bouleaux et pins ; forêt tempérée de chênes
(certains en automne) et de bouleaux, fougères, champignons ; forêt humide
de grands sapins sombres et d'arbres morts, aiguilles au sol ; forêt
tropicale de géants à lianes, de palmiers et de grandes feuilles ; taïga
d'épicéas bleutés, de bouleaux et de lichens ; toundra brune à épicéas
rares et arbres morts ; marais à saules et roseaux ; désert froid
caillouteux ; glacier de neige.

Les frontières des cellules d'Azgaar sont des polygones de ~200 m : le
moteur lit la grille des biomes en un point déplacé par un bruit (écart
typique 15 m, jusqu'à ~45 m), ce qui rend les frontières sinueuses, puis
mélange les 4 cases voisines (poids selon la distance) : forêts, teintes et
brins changent sur quelques mètres. Le sol, lui, change d'un coup (herbe ou
neige) ; chaque glyphe lit le biome en un point décalé au hasard de 75 cm au
plus : la frontière est **tramée**, comme le passage d'une couleur à l'autre
en art ASCII. Au chargement, l'eau et les cases de côte sans biome reçoivent
celui de la terre la plus proche (parcours en largeur sur la grille).

## Comment ça marche

- **Atlas** (`src/render/glyph_atlas.*`) : chaque symbole est rendu une fois en
  champ de distance signé (SDF) dans une case de 64 × 64 d'une texture 1024².
- **Instances** (`src/render/glyph_batch.*`, `shaders/glyph.*`) : un seul carré
  est envoyé au GPU, recopié une fois par glyphe ; position, taille,
  orientation (quaternion), couleur et symbole sont lus dans un tampon
  d'instances. Tout le sol tient en un appel de dessin.
- **Recettes** (`src/render/ground_builder.*`) : chaque matière (sable, herbe)
  a sa grille, ses symboles, ses tailles et ses couleurs. Les symboles
  forment une rampe de tons : une zone claire reçoit des symboles plus encrés.
  L'herbe a deux couches : un tapis couché qui suit un champ de directions
  lisse (effet fourrure) et des brins debout.
- **Vent** (`shaders/glyph.vs`) : chaque glyphe porte une souplesse (canal
  alpha de sa couleur). Le pied reste fixe, le haut se déplace selon des
  rafales (bruit qui défile dans le sens du vent) et une petite oscillation
  propre à chaque brin. Les brins couchés par une rafale s'éclaircissent.
- **Herbe écartée** (`shaders/glyph.vs`, `App::updateGrassPushers`) : jusqu'à
  8 « pousseurs » (position, rayon, force) repoussent les brins proches. Le
  premier est le joueur ; les 7 autres sont ses positions récentes, dont la
  force décroît avec l'âge : l'herbe foulée se redresse en moins d'une seconde.
- **Eau** (`src/render/water_surface.*`, `shaders/water.*`) : un seul plan,
  découpé par le shader en une grille de cases fixe dans le monde. Les cases
  gardent à peu près la même taille à l'écran (`cell_pixels`, comme celles
  du personnage) : de près elles rapetissent, de loin elles grandissent, par
  paliers de 2 (une grande case = 2 × 2 petites). Au passage d'un palier,
  chaque grande case tire au hasard si elle se dessine entière ou en 4 :
  la transition se fait case par case, sans flou. Les vagues et anneaux trop
  fins pour la taille des cases sont atténués. À chaque image, chaque
  case calcule le reflet à travers des vagues animées, puis choisit son
  symbole selon la luminosité (` .-=~+*o#%@`) et sa couleur selon le reflet.
  Le reflet vient d'une image rendue depuis une caméra symétrique sous la
  surface (brins d'herbe, pierre, mousse, personnage) ; là où rien n'est
  reflété, on voit le ciel (dégradé, étoiles, lune). Un fond sombre rend
  l'eau opaque. Près de la côte, le joueur peut marcher dans l'eau
  (ralenti, enfoncé jusqu'aux genoux). Sous ses pas naissent des anneaux :
  2 ou 3 crêtes concentriques qui s'élargissent (jusqu'à ~2,9 m), dessinées
  avec des symboles qui leur sont réservés (`◦ ○`, réglables) et qui font
  onduler les reflets ; en marchant ils forment un
  sillage, et l'entrée dans l'eau fait une éclaboussure plus forte.
  Réglages : section `[water]`.
- **Personnage** (`src/render/character_model.*`, `src/render/ascii_pass.*`,
  `shaders/character.*`, `shaders/ascii.*`) : un modèle 3D animé (repos,
  marche, course mélangés selon la vitesse) est rendu dans une image cachée
  (couleur + profondeur) avec la caméra du jeu. Une passe découpe l'écran en
  cases de 5 × 8 px, ancrées sur les pieds du personnage ; chaque
  case choisit un symbole selon la luminosité (` .,:;-~=+cosxe*%68&#@`) ou,
  sur un contour, selon son orientation (`| - / \`). Un fond sombre remplit
  la silhouette, et la profondeur écrite permet à l'herbe de passer devant.
  Les os déforment le modèle sur le GPU (`character.vs`, « skinning ») : le
  processeur ne calcule que la pose des os (~50 matrices), et non plus
  les milliers de sommets. Chaque passe ne traite que le rectangle du sprite à l'écran
  (test « scissor » : `AsciiPass::region`), pas tout l'écran.
- **Vitesse** (mesurée en 1280 × 720 sur le trajet `--autopilot
  --async-chunks --seconds 25`, départ à Bolceston, RTX 4080 portable) :
  15,3 ms par image au départ, 4,5 ms après ces réglages. Les gains :
  déformation des modèles sur le GPU (le skinning de raylib sur le processeur
  inversait une matrice par sommet : ~9 ms pour une vingtaine de
  personnages) ; mini-carte gardée dans une image plus grande que la vue,
  redessinée seulement quand le joueur en sort (3 ms par image avant) ;
  passes ASCII limitées au sprite ; envoi des zones de sol au GPU limité à
  ~120 000 glyphes par image ; journal sans les lignes « VAO » de raylib et
  écrit d'un bloc (une écriture disque par ligne avant).
- **Rochers et colonnes** (`src/world/props.*`, `src/render/prop_mesh.*`) :
  le monde place les objets (emprise au sol, hauteur) ; le rendu fabrique leur
  forme : sphère subdivisée déformée par un bruit 3D pour les rochers, tambours
  octogonaux avec socle et chapiteau (ou sommet cassé) pour les colonnes.
- **Pierre ASCII** (`src/render/stone_renderer.*`, `shaders/stone.*`) : le
  maillage est dessiné avec un shader qui projette une grille de cases sur
  chaque face (projection triplanaire : la grille du plan X, Y ou Z le plus
  parallèle à la face). Chaque case choisit un symbole selon l'éclairage de
  la facette (surtout des lettres : ` .:-=+*ivxzcounwqpdb%$&#@`), sur un fond
  sombre. Les cases ont une taille fixe dans le monde (12 × 19 cm) : de près
  les lettres sont grandes et la pierre moins détaillée, de loin elles
  deviennent petites. La pierre est statique. C'est le rendu de `--3d`.
- **Pierre en blocs de texte** (vue 2D, `shaders/stone_text.fs`) : les
  maillages sont dessinés dans une image cachée (couleur du symbole, ton,
  profondeur), puis convertis en lignes de caractères droites, comme du texte
  dans un terminal. La grille est accrochée à la carte : les lettres restent
  collées aux objets quand la caméra bouge ou zoome. L'objet est fait de
  lettres, pas habillé de lettres : rampe sans case vide (`text_symbols`),
  cases serrées (`text_cell`), lettres agrandies pour remplir leur case
  (`text_glyph_box`), lettres d'ombre encore lisibles (`text_dark`), gras
  qui s'efface quand les cases sont petites (`text_bold`). Le volume vient
  seulement de la lumière : lettres encrées et claires côté éclairé, plus
  légères et sombres à l'ombre (`text_exposure`). La profondeur de chaque
  pixel de pierre est gardée : le personnage passe derrière une colonne
  (seule sa tête dépasse) ou devant.
- **Mousse** (`buildMoss`) : petites bulles rondes (`·∘◦o•O●`) posées au
  hasard sur les faces de pierre tournées vers le ciel, en plaques.
- **Collisions** : chaque objet occupe un cercle au sol ; le joueur est
  repoussé jusqu'au bord et glisse autour.
- **Joueur et caméra** (`src/world/player.*`, `src/render/camera_rig.*`) :
  accélération et freinage progressifs, glissement le long de la côte, caméra
  qui suit en douceur (lissage exponentiel) avec un peu d'avance.
- **Vue 2D** (`src/render/view2d.*`, `App::draw2D`) : la carte est vue
  exactement de dessus (est à droite, sud en bas, sans perspective) ; ce qui
  a de la hauteur est dessiné vers le haut de l'écran (0,77 × la hauteur) ;
  plus un point est au sud, plus il est devant (la profondeur ne dépend que
  de la position nord-sud). C'est une seule matrice (projection parallèle
  oblique) : les shaders sont les mêmes qu'en 3D. Les couches au sol (eau,
  sable, herbe couchée) n'écrivent pas de profondeur : elles restent
  derrière tout le reste. Le personnage est un sprite : son modèle 3D est
  rendu à part par une caméra fixe de trois quarts (40°, sans perspective),
  converti en ASCII, puis posé à la profondeur de ses pieds (l'herbe plus au
  sud passe devant ses jambes). Ses cases s'adaptent au zoom : il garde
  ~22 lignes de symboles (cases jusqu'à 4 px de haut de loin, fond plus
  clair), sa forme reste lisible même caméra très loin. La molette règle la hauteur de carte
  visible (~14 m au départ : caméra loin, texte des objets en trame serrée).
- **Ombres portées** (vue 2D, `src/render/shadow_map.*`, `shaders/shadow2d.*`) :
  les maillages des rochers et colonnes sont « écrasés » sur le sol le long
  des rayons de lumière et dessinés dans une image au quart de la
  résolution : rouge = ombre de la lune (parallèle, `shadow_length` dans
  `[light]` l'allonge), vert = ombre de la lumière qui éclaire le plus le
  centre de l'écran (brasier, petit feu ou lanterne : ombres en étoile). Les
  glyphes du sol lisent cette image sous leur pied et retirent la lumière
  correspondante (pas un simple assombrissement : sous le feu, l'ombre de la
  lune ne se voit presque pas).
- **Eau en 2D** : le reflet est la même vue 2D avec le monde retourné sous
  le plan de l'eau (y → -y) : chaque objet est dessiné tête en bas sous sa
  base, à sa place à l'écran, et l'eau lit cette image sans la retourner.
  Les cases gardent leur taille à l'écran (carte vue de dessus, rien
  d'écrasé). Le regard part d'un œil virtuel au sud, en hauteur : presque
  le même partout, assez pour qu'un reflet de lune scintille sur l'eau. La
  lune elle-même s'y reflète en un disque (mers sombres, bord qui tremble
  avec les vagues, halo), là où le regard renvoyé par l'eau part vers elle.
  Dans l'eau, rien du personnage n'est dessiné sous la ligne de flottaison :
  ses jambes disparaissent sous la surface.
- **Eau praticable** (`wade_distance`, `sink_max` dans `[water]`) : on peut
  marcher jusqu'à 8 m du rivage. Le fond descend vite près du bord puis plus
  doucement ; à la limite, l'eau arrive à la taille (0,75 m). On ralentit en
  s'enfonçant (75 % de la vitesse au bord, 35 % à la taille) et on ne peut
  plus sauter au-delà des genoux. Le fond sableux de la bande praticable se
  voit entre les symboles de l'eau, et une ligne plus claire marque
  l'endroit où il plonge.
- **Nage** : au-delà de la bande où l'on a pied (mer, lacs), on nage
  jusqu'au bord de la carte, les pieds à 0,62 m sous la surface (épaules à
  fleur d'eau ; la hauteur suit en douceur à l'entrée et à la sortie) :
  1,4 m/s, 2,3 m/s avec la touche de course, plus d'inertie et des virages
  plus lents, pas de saut. Les animations KayKit n'ont pas de nage (prévue
  par l'auteur, pas encore publiée) : `CharacterModel` en **fabrique deux
  au chargement** à partir de la pose de repos, en tournant des os et tout
  ce qu'ils portent autour de leur articulation (poses dans l'espace du
  modèle, enfants d'abord) : *crawl* (bras en moulinet décalés d'un
  demi-cycle, coude plié au retour, battements de jambes, roulis du buste,
  tête relevée, corps penché de 38°) et *surplace* (bras écartés qui
  godillent, jambes en rétropédalage, léger flottement), mêlées selon la
  vitesse ; un cycle de bras tous les ~2 m. Un remous à chaque mouvement de
  bras, là où la main entre dans l'eau. Le reflet du personnage ne montre
  que ce qui sort de l'eau (`clipBelow` du shader du personnage).
  `--swim-pose` : animations de nage même sur la terre (pour les voir en
  entier).
- **Barques** (`world/boats.*`, `render/boat_renderer.*`, `[boats]`) :
  posées au hasard le long des rives de la mer et des lacs (pas les
  rivières), une tous les `shore_spacing` m de rive en moyenne, plus
  nombreuses près des ports (`port_factor` dans `port_radius` m ; « port »
  lu dans `places.json`), jamais à moins de `min_spacing` m l'une de
  l'autre ; à ~2 m du bord, parallèles à la rive. Elles restent là où on les
  laisse. Toutes les barques de la carte sont posées au chargement (pas zone
  par zone) : ~800 sur Tivia ; seules les proches sont dessinées. Interagir (`E`) à moins de 2,5 m d'une coque : on s'assoit sur le
  banc du milieu, dos à la route (pose `Sit_Chair_Idle` de KayKit, série
  Simulation téléchargée pour l'occasion) ; les touches de déplacement
  tournent la barque vers la direction voulue et font ramer (3 m/s, 4,2 avec
  la course), avec de l'élan (elle glisse longtemps) ; proue, poupe et flancs
  restent dans l'eau (la coque bute et recule un peu). Interagir à nouveau :
  on descend sur la terre ou l'eau où l'on a pied la plus proche du bord, ou
  à l'eau à côté (on nage). Coque en glyphes dans le repère de la barque :
  trois rangs de bordés plus larges et plus clairs vers le haut (le haut
  peint d'une couleur tirée par barque), plat-bord clair, fond, trois bancs,
  étrave, tolets ; balancement (monte, roule, tangue, penche en tournant).
  Rames rangées dans la barque, ou sorties : pale dans l'eau en tirant
  (de l'avant vers l'arrière), levée au retour, manche en `| / - \` selon sa
  direction à l'écran. Coup de rame du personnage fabriqué par le code sur
  la pose assise (buste penché en avant à l'attaque, en arrière à la fin,
  bras orientés vers des directions données). Sillage à la poupe, remous
  des pales à chaque coup. Lot de glyphes refait à chaque image pour les
  barques visibles, dessiné aussi dans le reflet ; hauteurs absolues (le
  relief et le fondu des brins sont coupés pour elles).
- **Chevaux** (`world/horses.*`, `render/animal_model.*`, `[horses]`) :
  deux modèles animés de Quaternius (CC0, `assets/models/animals/SOURCE.md` :
  bai et blanc, un sur quatre). Troupeaux de 2 à 5 posés au hasard dans les
  prairies et les savanes (`herds_per_km2`), et dans les clairières des
  forêts tempérées et de la taïga (`clearing_herds` fois moins), loin de
  l'eau, dans un pré dégagé (pas de forêt au centre ni à 20 m autour). Toute
  la carte est remplie au chargement (~830 chevaux sur Tivia, pas zone par
  zone). Chaque cheval
  broute, se repose, marche dans le pré autour du centre de son troupeau ;
  un cheval sauvage s'enfuit au galop si l'on arrive en courant (moins de
  `flee_distance` m) ou si l'on surgit tout près. Approché au pas, on
  l'apprivoise en appuyant plusieurs fois sur Interagir (`E`) : chaque appui
  remplit une jauge (sous l'indication), qui se vide doucement ; le cheval
  reste calme et regarde le joueur tant qu'on l'apprivoise (environ 9 appuis
  rapides). Jauge pleine, on monte : les touches de déplacement le tournent et
  le font avancer au trot (4,5 m/s), au galop avec la course (9,5 m/s) ; il
  reste sur la terre et l'eau où l'on a pied. Rochers, troncs et maisons
  l'arrêtent, monté ou non : son corps est fait de trois disques le long de
  son axe (croupe, ventre, poitrail ; ~2,3 m sur 0,8), repoussés hors des
  emprises comme le joueur ; il glisse le long d'un obstacle frôlé, freine
  de face ; un cheval libre se détourne pour le contourner, et n'est jamais
  posé dans un arbre. `E` à nouveau : on descend à
  côté de lui. `H` : il vient (de plus de 120 m, il arrive d'abord à 60 m,
  hors de vue). Seuls les chevaux à moins de 150 m vivent ; les autres
  attendent. Rendu comme le personnage : le modèle 3D (shader du
  personnage, couleurs des matériaux passées en sRGB) est rendu dans une
  image cachée puis converti en symboles, une passe ASCII par cheval visible
  (les 3 plus proches du centre de l'écran) ; le cheval monté est dans la
  même image que son cavalier. Repos, broutage, tête basse, pas et galop
  mêlés selon la vitesse ; la foulée avance selon la distance parcourue.
  Deux corrections pour ce modèle (export Blender) : le squelette au repos
  est ramené dans le repère des animations (échelle x100, rotation de
  l'armature), et le mélange de deux animations est fait par le jeu (celui
  de raylib faisait disparaître le cheval). Cavalier : pose assise de
  KayKit, cuisses écartées de part et d'autre du dos, mains aux rênes,
  0,3 m en avant du milieu du cheval ; il monte et descend avec les foulées.
- **Pluie en 2D** : gouttes étirées en traits (`stretch_2d`) qui tombent
  vers le bas de l'écran ; éclaboussures (`splash_symbols`) qui apparaissent
  un instant au sol puis renaissent ailleurs, calculées par le shader. Le
  volume de pluie (`area`) est répété en pavés alignés sur une grille du
  monde jusqu'à couvrir tout l'écran, quelle que soit sa forme (plein écran
  large) et le zoom ; les gouttes sont fixes dans le monde, donc les pavés se
  raccordent sans couture.
- **Brouillard en nappes** (`shaders/lighting.glsl`) : sa densité varie
  selon un bruit de ~8 m qui dérive avec le vent (en 2D comme en 3D).
- **Rendu 3D** (`--3d`, `App::draw3D`) : caméra téléobjectif (18°) inclinée.
  Brouillard, niveaux de détail et fondu des brins y sont calculés depuis la
  position qu'aurait une caméra à 40° (même cadrage).
- **Lumière et ambiance** (`src/render/lighting.*`, `shaders/lighting.glsl`,
  `src/render/atmosphere.*`, `shaders/particles.vs`) : un même code
  d'éclairage est inclus dans tous les shaders (`#include`, géré par
  `src/render/shader_loader.*`) : lune faible et bleutée, ambiante très
  sombre, jusqu'à 8 lumières ponctuelles qui vacillent (brasier de la ruine,
  petits feux, lanterne portée ; sur la carte Tivia, les petits feux de
  démonstration de l'île de test sont retirés : sans foyer, ils flottaient). Sur la pierre et le personnage, la lumière
  change les symboles ; sur l'herbe, leur couleur ; sur l'eau, elle laisse
  des traînées de reflets. Fausses ombres au sol, étirées à l'opposé du feu
  le plus proche. Flammes, braises et pluie sont des glyphes animés par la
  carte graphique ; halos en fusion additive ; brouillard exponentiel plus
  épais au ras du sol. Réglages : sections `[light]`, `[fire]`, `[rain]`.
- **Bords adoucis** : MSAA 4× + alpha-to-coverage ; le bord d'un glyphe couvre
  une partie des échantillons du pixel, sans mélange de couleurs ni tri.
- **Zones** (`src/render/ground_chunks.*`) : le sol, la pierre et la mousse
  sont découpés en zones de 16 m, générées à la demande par des fils de
  calcul en arrière-plan et libérées au loin. Niveau de détail selon la
  distance : complet jusqu'à 40 m, 4 fois moins de glyphes jusqu'à 70 m,
  16 fois moins jusqu'à 110 m (les brins s'effacent en fondu). Seules les
  zones devant la caméra sont dessinées : le coût d'une image ne dépend plus
  de la taille de l'île (2,4 ms à 40 m de rayon, 3,1 ms à 400 m).
- **Placement des objets, case par case** (`src/world/props.*`,
  `src/world/prop_grid.*`) : aucune liste globale. Chaque sorte d'objet a sa
  grille de « places » (4 m pour les rochers, 2 m pour les arbres) ; une
  place reçoit au plus un objet, tiré au hasard à partir de ses coordonnées.
  Un objet est gardé s'il tient sur la terre ferme, loin du départ, et si
  aucun voisin plus prioritaire (hasard) ne le chevauche : on peut calculer
  n'importe quelle case à la demande en ne regardant que ses voisines. Les
  cases de 8 m calculées sont gardées en mémoire (grille spatiale) ;
  collisions, ombres et génération du sol ne regardent que les cases
  voisines. Seule la ruine (colonnes, brasier) est placée une fois pour
  toutes. Chargement : 0,2 s pour une île de 40 m de rayon, 1 s à 2000 m
  (au lieu de 92 s quand tous les objets étaient placés au lancement).
- **Relief** (`Island::heightAt`, section `[terrain]`) : une colline de
  test près du départ, plateau au bord irrégulier, falaise presque verticale
  tout autour sauf d'un côté où une rampe permet de monter. On ne marche pas
  sur une pente de plus de 1 m par mètre : on longe la falaise. Les glyphes
  du sol, objets et arbres sont posés à la hauteur du terrain ; le sol est
  éclairé selon sa pente et l'ombre de la colline (lune), le plateau un peu
  plus clair. Là où la pente dépasse `cliff_slope`, le sol devient falaise :
  un maillage de pierre rendu en bloc de texte (le shader de pierre ne garde
  que les pixels assez raides : le bord suit la pente), sombre au pied et
  claire vers le haut, avec des strates de roche irrégulières. Une sous-couche
  opaque de la couleur du fond, légèrement en retrait, cache ce qui est
  derrière la colline, même entre les glyphes. Une carte des hauteurs
  (`src/render/terrain_map.*`, `shaders/terrain.glsl`) sert aux shaders :
  ombres portées posées sur le relief, ombre lue au pied des glyphes,
  éclaboussures de pluie. La même fonction de hauteur servira à la carte
  peinte (étape 8).
- **Décor en masse** (`buildDecorCluster`, sections `[decor]` et une par
  sorte) : une recette générique par sorte de décor : forme (`dome`
  buisson, `tuft` touffe, `fan` fougère, `flat` au sol), milieux (`grass`,
  `sand`, `shore` bord de l'eau, `forest`, `meadow` prairie, `path`),
  densité, plaques (bruit), tailles, symboles, couleurs, souplesse au vent,
  sommets colorés (fleurs). Chaque recette a sa grille de places alignée
  sur le monde : les grappes se calculent zone par zone, sans liste
  globale. Pour ajouter une sorte : une section de plus dans
  `materials.ini` et son nom dans `types`. Sous les buissons et fougères,
  l'herbe haute s'écarte.
- **Sentiers** (`Island::pathAt`, `[paths]` ; sur la carte : routes
  d'Azgaar, voir « Routes et lieux ») : île de test, réseau de chemins sinueux
  tracé par un bruit (lignes où il vaut 0,5, largeur régulière). L'herbe s'y
  éclaircit, la terre battue apparaît ; arbres, rochers et décor s'en
  écartent (sauf les galets).
- **Bois mort** (`[wood]`) : souches (anneau d'écorce, cernes sur le dessus)
  et troncs couchés (traits le long de l'axe, cernes aux bouts), placés case
  par case, surtout en forêt. Les souches bloquent ; on enjambe les troncs.
- **Arbres** (`buildTree` dans `src/render/ground_builder.cpp`, sections
  `[trees]` et `[tree.<nom>]`) : une recette par espèce, de quatre formes.
  *Conifère* (pin, sapin, épicéa) : un tronc court, puis des étages de branches en cône, chaque
  hauteur étant un disque rempli de glyphes (`' " ^ v * / \ A M W #`, du plus
  léger au plus encré, choisis par le ton). Bord du feuillage, haut et côté
  lune : clair et encré ; intérieur : sombre et léger. Les aiguilles plient
  au vent (plus souples en haut) et tout l'arbre se balance avec les
  rafales (`sway`). Forêts : massifs tirés d'un bruit (`forest_cover`, ou
  `forest` du biome, `forest_scale`), là où il dépasse un seuil choisi pour
  couvrir la part voulue (quantiles du bruit mesurés une fois, table dans
  `PropPlacement::forestFrom`) ; arbres isolés ailleurs. Collision : le tronc
  seulement.
  Ombre portée : un cône invisible dessiné dans l'image des ombres. En vue
  2D, une silhouette pleine (cône + tronc « aplatis » dans le plan du tronc,
  même forme à l'écran, profondeur du tronc) est dessinée sous les glyphes :
  l'arbre est opaque, comme un sprite, et cache ce qui passe derrière lui.
  *Feuillu* (chêne, bouleau, acacia, saule, géant tropical) : un **squelette
  de branches** visible (`branches` maîtresses réparties autour du tronc
  selon l'angle d'or, qui montent en s'arquant vers le bord de la couronne,
  deux rameaux chacune) et un **bouquet de feuilles** au bout de chaque
  branche et de chaque rameau, plus un au sommet. Chaque bouquet est ombré
  en trois tons nets (ombre, demi-teinte, lumière, selon la lune relevée
  vers le haut), avec un bord découpé (des feuilles dépassent) ; entre les
  bouquets, on voit les branches et ce qui est derrière. Sous chaque
  bouquet, une silhouette pleine un peu plus petite, **en volume**, ombrée
  du même côté et **éclairée comme les feuilles** (lune, lanternes,
  brouillard : `shaders/tree_fill.*`, alpha < 1) : on voit une masse verte
  ombrée entre les glyphes, pas une boule noire. Un bouquet presque tout
  caché dans un autre n'a pas de silhouette. Couronne plate haut perchée et
  tronc fourchu : acacia ; rideau de traits pendants : saule (`strands`),
  lianes.
  *Palmier* : tronc courbe annelé (deux colonnes de traits, un trait en
  travers une fois sur deux, plus fin vers la tête ; âme brun sourd aussi
  large, pas noire), palmes larges qui montent puis retombent : la nervure
  prend `| / - \` selon sa direction à l'écran, et de chaque côté des
  folioles en arêtes de poisson (un trait de la nervure vers le bord, qui
  retombe et file vers la pointe), plus longues au tiers de la palme,
  éclairées selon le côté. Dessous, la palme pleine : un ruban vert ombré,
  plié le long de la nervure (silhouette de la vue 2D, éclairée comme les
  masses des feuillus), bouche les trous entre les traits. *Arbre mort* : tronc et branches nues en traits. Couleur claire :
  celle de l'espèce ou une de ses `variants`, tirée par arbre (chênes en
  automne). Rochers : bien moins nombreux au cœur des forêts
  (`[world] forest_rocks`). Le balancement au vent dépend de la hauteur
  au-dessus du sol (pas de l'altitude : sur le relief, le feuillage restait
  décalé de sa silhouette).
- **Voir à travers les arbres** (`shaders/see_through.glsl`) : dans un
  disque autour du joueur à l'écran, ce qui est devant lui (arbres et leurs
  silhouettes) est en partie abandonné selon une trame régulière (matrice de
  Bayer 4 × 4) : un trou tramé, sans transparence ni tri, qui laisse un voile
  du feuillage. Le joueur reste visible même au cœur de la forêt tropicale.
- **Saut** : vitesse verticale et gravité, animations KayKit (décollage, en
  l'air, réception) ; l'herbe n'est plus touchée en l'air et s'aplatit à
  l'atterrissage ; dans l'eau, anneau au décollage, éclaboussure à l'arrivée.
- **Météo** (`src/world/weather.*`) : cycle aléatoire (petit vent le plus
  souvent, calme plat, vent fort, tempête, bruine, pluie, orage avec éclairs,
  brouillard), fondu de 15 s entre deux temps. Chaque temps agit sur le vent
  de l'herbe, la pluie, le brouillard, la lune et les vagues. Rafales et
  pluie sont cumulées image par image : rien ne saute quand le temps change.
  Réglages : section `[weather]`.
- **Monde** (`src/world/`) : forme de l'île, objets, joueur, météo, sans
  aucune notion d'affichage.

## Arborescence

```
src/core/     boucle, entrées (touches assignables), menu, réglages, temps
src/world/    carte, entités, collisions (ne connaît rien du rendu)
src/render/   atlas, instances, recettes de matières, passes d'effets
shaders/      GLSL
assets/       polices, données (materials.ini), modèles .glb
tools/        scripts Blender (Python) : make_rock.py
scripts/      scripts de build
```

## Crédits

- Police [DejaVu Sans Mono](https://dejavu-fonts.github.io/) : licence libre,
  voir `assets/fonts/DejaVuSansMono-LICENSE.txt`.
- Chevalier et animations : KayKit de Kay Lousberg (www.kaylousberg.com),
  licence CC0, voir `assets/models/kaykit/SOURCE.md`.
- Technique inspirée du travail d'[Ansenjeo](https://www.tiktok.com/@ansenjeo)
  (symboles arrangés en motifs, une grille par matière). Univers, assets et
  code sont originaux.
