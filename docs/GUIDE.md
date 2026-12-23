# Evernight

Jeu de rôle de nuit sur l'île de Tivia, fait avec « Glyphes », un petit
moteur de jeu dont tout le rendu est fait de symboles (rendu inspiré de l'ASCII).
Objectif : une île de nuit (herbe, rochers, eau, personnage) en vue 2D de
trois quarts, comme un RPG 2D vu de dessus.

C++17, [raylib](https://www.raylib.com/) 6.2, GLSL 330, CMake.

Le monde, son histoire et ses règles (nuit éternelle, morts et cloches,
royaumes, religions, chronologie) sont décrits dans
`docs/lore.md` (non publié).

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
| CO1 | Correctifs (1) : sillage continu en V (barque, nageur), remonter dans la barque à la nage, la coque repousse le nageur | fait |
| CO2 | Correctifs (2) : foulée qui avance pas à pas (plus de pattes qui sautent au départ et à l'arrêt : chevaux, loups, araignées, squelettes, habitants), traînée continue dans l'herbe | fait |
| CO3 | Correctifs (3) : quatre fois plus d'ennemis (~2000), lieux gardés ; moins de forêts (41 % des terres, puis 27 %) ; décor des lieux remarquables (nécropole, ruines, repaires, mines, grottes, phares, auberges), lieux sans rien à voir retirés ; volume « Créatures » | fait |
| CO4 | Itinéraire sur la carte (clic droit : chemin par les routes, A*, tracé sur la carte et la mini-carte) ; voyage entre les pierres centrales des villes découvertes (Entrée) | fait |
| VI1 | Villes (1) : taille selon la population (32 hameaux, 37 bourgs, 45 grandes villes), rues principales et ruelles, maisons en rangées le long des rues, porte côté rue ; rues pavées dans les capitales | fait |
| VI2 | Villes (2) : bâtiments de métier (chapelle et clocher, auberge, forge, écurie, étals du marché), enseignes, contenu par taille dans `assets/data/towns.ini` ; auberges et halles d'Azgaar dans les villes deviennent un vrai bâtiment à leur nom | fait |
| VI3 | Villes (3) : marchands de métier à leur bâtiment (forgeron, aubergiste, prêtre, épicier, herboriste, drapier), stock selon le métier (`[merchant.*]` d'`items.ini`), habitants et gardes selon la taille de la ville (`towns.ini`) ; stock des marchands sauvegardés gardé | fait |
| VI4 | Villes (4) : enceinte de pierre autour des villes fortifiées d'Azgaar (tours, créneaux, portes sur les routes, ouverte sur l'eau), quai en bois sur pilotis dans les ports, lanterne au bout ; réglages `[towns] walls / piers` | fait |
| VI5 | Remparts redessinés pour la vue de haut (mur de 2 m, merlons au dessus clair, chemin de ronde dallé, bordure côté ville, tours en pierre de la muraille sous un toit de tuiles) ; menu et paramètres : la liste ne monte plus sur le titre dans une grande fenêtre | fait |
| QU1 | Quêtes (1) : forgerons, prêtres, aubergistes et gardes donnent du travail (boîte de dialogue Commerce ou Parler / Travail) : nettoyer un camp d'ennemis proche, porter une lettre à un marchand d'une autre ville ; journal (`J`), objectif marqué sur la carte et la mini-carte, récompense en or et en objet ; textes dans `quests.ini` ; quêtes sauvegardées | fait |
| QU2 | Quêtes (2) : récolte (herbes, peaux, soie), objet à rapporter d'une mine, d'une nécropole, de ruines ou d'une grotte (coffre sur place), prime sur un chef de camp nommé ; herboriste et drapier donnent aussi du travail ; un donneur se repose 10 min après une quête ; avis à l'écran (nouvelle quête, objectif rempli, quête terminée) | fait |
| QU3 | Quêtes (3) : histoire principale « La Cloche des morts », 6 chapitres écrits à la main à travers Bolceston, Watch, Wickneth et Satonsey (lettre, battant de cloche volé, chef « le Sonneur », nécropole de Tutford) ; donneurs et lieux fixes dans `story.ini` ; chapitre suivant dans le journal et sur les cartes ; chapitre sauvegardé | fait |
| LO1 | Lore (1) : bible du monde dans `docs/lore.md` : l'Evernight et la Dernière Aube, règles des morts et des cloches, Ordre des Sonneurs, royaumes de Paignmouth et de Sabingin, religions, chronologie, lieux ; faits tirés de l'export Azgaar (royaumes, peuples, fois, guerres datées) ; textes proposés pour les cinématiques et les livres | fait |
| LO2 | Lore (2) : cinématiques dans le moteur (`scenes.ini`) : plans de caméra sur des lieux de la carte, fondus au noir, bandes noires, texte écrit lettre après lettre, cloche synthétisée ; « La cloche s'est tue » en acceptant le chapitre 1, « La cloche sonne » à la fin du chapitre 6 ; Échap passe ; bible mise à jour (Evernight, fin du jeu à l'aube, dieux renommés) | fait |
| GR1 | Graphismes (1) : morts qu'on ne prend plus pour des vivants : squelettes nus, sans habits (`tools/bare_skeleton.py` : os du Minion KayKit, fémurs et bassin ajoutés), yeux qui brillent, lumière propre, dos voûté, pas saccadés (`[enemies] undead_*`) | fait |
| GR2 | Graphismes (2) : la nécropole de Tutford devient un vrai lieu : enclos de murs bas, porte entre deux torchères, grand clocher où pend la cloche, mausolées, rangées de tombes (stèles et tertres) ; les champs de bataille gardent leurs stèles | fait |
| GR3 | Graphismes (3) : repaires de brigands (palissade de pieux, tentes autour du feu, dont les Léopards de Northleach et les Ours de Perswestley de l'histoire), ruines et donjons en murs écroulés, statues en monuments gravés d'une inscription illisible ; cinématiques de Tutford recadrées sur la cloche | fait |
| LO3 | Lore (3) : le lore en jeu (`assets/data/lore.ini`) : onglet Codex du journal (54 entrées : le monde, les 21 royaumes, les 17 fois), appris en entrant dans un lieu (royaume et foi d'Azgaar, `tools/place_realms.py`), en lisant un livre ou un monument, en écoutant une rumeur ; 8 livres à lire depuis l'inventaire (prêtres, forgerons, butin, récompenses des chapitres 1 et 3) ; rumeurs des habitants selon le royaume et la foi de leur lieu ; épitaphes des tombes et signes des monuments (`E` : lire) ; codex sauvegardé | fait |
| CR1 | Crépuscule (1) : heure du jour (24 min réelles par jour, `[dusk]`) ; vers midi, la lueur rouge et rasante du sud remplace peu à peu la lune (lumière, ambiante, brouillard, ombres longues vers le nord), bande rouge en bas de l'écran ; « Crépuscule » sous la mini-carte ; entrée du codex au premier crépuscule ; heure sauvegardée ; `--hour` | fait |
| CR2 | Crépuscule (2) : les cloches (`[bells]`) : au début du crépuscule, les 114 chapelles sonnent ; les squelettes des camps à 250 m d'une chapelle tombent et ne reviennent qu'après minuit ; la grande cloche de Tutford, muette au début, sonne après le chapitre 5 de l'histoire (`great_bell`) et couche ceux à 3 km ; on entend 3 coups de la cloche la plus proche ; dans la cinématique de fin, les morts de Tutford tombent au coup de cloche | fait |
| CR3 | Crépuscule (3) : conséquences : au crépuscule, loin des cloches, les squelettes abattus se relèvent à leur camp et ceux qui sont debout voient et poursuivent deux fois plus loin (`restless`) ; à portée d'une cloche, le joueur est à l'abri, rien ne le poursuit ; codex « Les morts sans cloche » (crépuscule passé dehors) et « Le refuge des villes » (passé à l'abri), 56 entrées ; rumeurs que tout habitant peut dire (`[codex] common`) | fait |
| EC1 | Les sept éclats (1) : les fidèles de l'Oracle, premiers ennemis vivants (KayKit Rogue_Hooded masqué, dague ; les cloches ne les couchent pas) ; deux camps de 4 (`cult_places` : champ de bataille de Bosfieldge, château en ruine) ; chapitres 7 « La Voix de Monbury » (abattre le Prêcheur, `foes = cult`) et 8 « Les ordres de Monbury » (rapporter les ordres du château en ruine), cinématique `oracle_voice` ; butin et rumeur des fidèles | fait |
| EC2 | Les sept éclats (2) : chapitres 9 « La langue du jour » (porter les ordres au prêtre de Newleigh, de l'autre côté de la mer ; cinématique `four_stones`) et 10 à 13 (rapporter l'éclat de cloche de chacun des quatre monuments : Wickhampton, Winchbridbu, Westcking, Osterbury) ; après le chapitre 9, les monuments se lisent (`translated_after`, `monument_translation`) et font connaître l'entrée « Les sept éclats » ; camps de fidèles à Winchbridbu et Osterbury ; objet `shard` | fait |
| EC3 | Les sept éclats (3), fin du jeu : chapitres 14 et 15 (éclats du mausolée en ruine et de la pyramide de Chichia), 16 « Le prix de l'aube » (porter les six éclats au forgeron de Wickneth, qui refond la Première Cloche et dit le prix), 17 « La Première Cloche » (faire taire la Voix de l'Oracle dans les ruines de Modgetown ; `ring` : le chapitre finit sur place, au crépuscule) ; cinématique `dawn` : la cloche, les morts couchés, l'aube qui monte (`[story] dawn`, `[dawn]`, lumière dorée), plan « Fin » ; puis le jeu est fini : écran titre avec le message `[story] finale`, partie neuve (écrite au lancement) derrière, plus rien de sauvegardé après la cloche ; objets `shards`, `first_bell` | fait |
| RV1 | Routes et voyages (1) : voyage rapide d'où l'on est (pas en barque, à la nage ni en combat) vers une ville découverte, avec le cheval monté ou mené à moins de 40 m ; passeur au bout du quai des 17 ports sur la mer (`[merchant.ferry]`) : traversée vers les trois quais les plus proches sur une autre terre (5 terres à Tivia : deux continents, trois îles), prix `[boats] ferry_base` + `ferry_per_km` | fait |
| RV2 | Routes et voyages (2) : course et galop plus longs, réglables (`[stamina]` : `run` 5 par seconde, 20 s de course au lieu de 6 ; `gallop` 3,5, ~29 s au lieu de 14) ; 1 km en tenant la course : 4 min à pied au lieu de 5, 1 min 56 s à cheval au lieu de 2 min 10 s | fait |
| RV3 | Routes et voyages (3) : routes habitées. Voyageurs sur les routes et chemins (`[towns] road_travelers`, 1 par km : 352), d'une ville à l'autre et retour ; patrouilles de 3 fidèles (`[enemies] road_patrols` 0,2 + `dusk_patrols` 0,2 par km : 94, dont 48 seulement au crépuscule), qui vont et viennent sur un tronçon loin des lieux habités | fait |
| RV4 | Routes et voyages (3, suite) : colporteurs. Un voyageur des routes sur 5 (`[towns] road_pedlars`) commerce comme un marchand (`[merchant.pedlar]`) : 86 sur Tivia | fait |
| SA1 | Savoir où aller (1) : début clair. Cinématique « La cloche s'est tue » dès Nouvelle partie (`[story] opening`), avec un plan de plus, du héros au prêtre ; objectif et distance sous la mini-carte ; losange au-dessus de celui à voir ; premières touches montrées une par une ; « Échap : passer » pendant les cinématiques | fait |
| SA2 | Savoir où aller (2) : quête suivie. Choisie dans le journal (`Entrée`), l'histoire sinon ; son chemin par les routes et les ponts tracé tout seul sur les deux cartes, d'étape en étape ; outre-mer, il mène au passeur, qui propose d'abord le quai de la quête ; distance par la route sous la mini-carte | fait |
| SA3 | Savoir où aller (3) : le vent montre le chemin. `G` lance une rafale de 5 s qui suit le chemin de la quête suivie sur ~60 m : herbe couchée dans son sens, traits d'air qui prennent les virages, étincelles dorées, bruit du vent | fait |
| RG1 | Retouches graphiques (1) : animations. Cheval entier vu de dos (le sol coupait ses pattes arrière), nageur qui s'efface peu à peu sous l'eau (au lieu d'une coupe droite), herbe couchée dans le sens de la marche (au lieu d'une tranchée nue). Le vent (`G`) souffle droit vers l'arrivée, à travers champs | fait |
| RG2 | Retouches graphiques (2) : arbres et heure. Feuillages convertis en lignes de lettres comme les rochers et les personnages (touffes en relief, bord déchiqueté, chaque arbre sa clarté, sapins à étages de branches), masses qui se balancent avec leurs feuilles ; l'heure sous la mini-carte (« 11 h 40 · Crépuscule ») | fait |
| CB1 | Combat (1) : esquive (`Ctrl` gauche : ~3 m en 0,5 s, aucun coup ne touche pendant 0,35 s, 20 d'endurance : une roulade) ; parade (clic droit tenu, bouclier au bras : les coups de face coûtent de l'endurance au lieu de la vie ; levé dans le dernier quart de seconde, l'ennemi est sonné 1,4 s) ; coups annoncés par un « ! » au-dessus de l'ennemi (0,5 à 0,8 s avant, clair au moment de parer) ; bouclier porté dès le départ ; touches rappelées au premier combat | fait |
| CB2 | Combat (2) : cloche à main (`F`, donnée par le prêtre de Watch à la fin du premier chapitre ; une partie déjà plus loin l'a aussi). Pour 50 de mana, son onde (8 m) recouche les squelettes et les vagabonds, sans butin mais comptés dans les quêtes, et sonne 3 s les guerriers et les chefs ; rien sur les fidèles, les loups et les araignées. Jusqu'à six ennemis dessinés à la fois (quatre avant), ceux qui sont debout d'abord | fait |
| CB3 | Combat (3) : ennemis et chefs. Deux ennemis au plus attaquent à la fois (`attackers`), les autres tournent autour du joueur ; un ennemi touché ne sursaute plus à chaque coup, il peut répondre. Le guerrier se tient derrière son bouclier (le contourner, attendre son coup, ou trois coups pour l'ouvrir), le vagabond saute en arrière. Les trois chefs de l'histoire ont leur coup et leur vie (`story.ini`, `move`, `health`) : le Sonneur sonne un glas qui relève ses morts, le Prêcheur met des cercles de feu sous les pieds, la Voix de l'Oracle alterne ondes et cercles ; le bouclier n'y fait rien, l'esquive oui | fait |
| PG1 | Progression (1) : la cloche et les éclats. Neuf chapitres de l'histoire rendent le héros plus fort pour toujours (`story.ini`, `gain`) : le Sonneur, la grande cloche de Tutford, le Prêcheur, puis chacun des six éclats rapportés. À la fin : vie 140, endurance 120, mana 120, cloche à main à 30 de mana (50) et 10 m (8). Une onde dorée le marque, les barres s'allongent, l'inventaire et le journal l'écrivent ; les parties en cours reçoivent les gains des chapitres déjà finis | fait |
| PG2 | Progression (2) : la forge. Tout forgeron renforce l'épée longue, le bouclier et la cotte, sur trois niveaux (« Renforcer ») : attaque de 11 à 18, armure de 20 à 32. Prix en or, peaux de loup et soie d'araignée ; le dernier niveau demande un fer de cloche, que laisse chaque chef. Un squelette tombe en deux coups dès le premier niveau. Le Prêcheur et la Voix de l'Oracle ont plus de vie | fait |
| PG3 | Progression (3) : les coups appris. Un garde enseigne (« Apprendre un coup ») le coup chargé après 3 quêtes finies : attaque tenue, épée dressée, un cercle doré se resserre ; lâché quand il brille, il compte double et ouvre la garde d'un guerrier. Après 6 quêtes, la riposte : attaquer juste après une parade juste à temps porte deux coups vifs | fait |
| RJ1 | Retours de jeu (1) : la grande carte ne se fige plus au zoom (jusqu'à 18 s par cran, moins de 40 ms maintenant) ; le cheval passe tous les ponts (31 l'arrêtaient au milieu), glisse le long des berges et s'enfonce dans l'eau jusqu'au ventre ; un sifflement l'appelle ; on jette un objet depuis l'inventaire (Suppr, ou glisser hors du cadre) | fait |
| RJ2 | Retours de jeu (2) : les rivières naissent d'un petit bassin bordé de pierres, ont des berges irrégulières, contournent routes et places et s'ouvrent sur la mer sans trait d'écume ; ponts refaits de rive à rive (173, au lieu de 300 dont 161 mal posés) ; aucune maison sur un chemin (270 bâtiments avant) ; plages et zones de la carte sans bords droits | fait |
| RJ3 | Retours de jeu (3) : sapins, pins et épicéas à étages de branches pointues, chacune avec ses aiguilles et un creux sombre dessous (au lieu d'un bloc de lettres) ; sur la grande carte, les routes se rejoignent sans trait en travers et les noms ne se chevauchent plus | fait |
| SN1 | Sons de combat : voix du héros (cri léger, grave, effort, mort) et des fidèles (cri d'attaque, douleur, mort), distinctes ; lame qui fend l'air, entaille, craque l'os ; bouclier et parade qui chante ; loups qui jappent, squelettes qui s'écroulent os par os. Les voix sont de vraies prises de quatre hommes (HaelDB, CC0), un pour le héros, les trois autres pour les fidèles ; les cris des bêtes, de vrais animaux (loups, coyotes, chiens, sangliers, porcs, ours, tigre, lions, petits du puma, vaches, brebis : National Park Service, U.S. Fish & Wildlife Service, bandes de studio de l'USC et Wikimedia Commons, domaine public ou CC0) ; tous coupés par `tools/sound_pack.py`. Les chocs sont synthétisés par `tools/combat_sounds.py` | fait |
| HX1 | Histoire : les ordres de Monbury, les éclats et la Première Cloche manquaient au catalogue des objets ; le coffre du chapitre 8 restait vide et la fin du jeu ne pouvait pas être atteinte. Une fiche `[item.…]` oubliée dans `list` est maintenant lue quand même | fait |
| CO1 | Couleurs : onze robes de chevaux (bai, alezan, noir, gris, pommelé, blanc, isabelle, palomino, pie...), loups et araignées de plusieurs teintes selon le pays ; chaque habitant et marchand a sa peau, ses cheveux et ses habits, chaque ville la couleur de cape de ses gardes ; tout se règle dans `materials.ini` (`[coat.*]`, `[folk]`). L'araignée marche enfin la tête en avant | fait |
| AN1 | Nouvelles bêtes. Paisibles : vaches et moutons près des villages (avec veaux et agneaux, qui meuglent et bêlent), cerfs, biches, faons, rennes et antilopes, renards, selon le pays. Hostiles : sangliers qui grattent le sol puis chargent (un arbre les assomme), ours lents à la colère mais terribles, panthères qui bondissent, reculent et rôdent. Modèles tirés du cheval et du loup par `tools/beasts.py`, voix de vrais animaux, robes, butin (viande, défenses, peaux), quêtes et rumeurs | fait |
| TC1 | Tutoriel de combat : en acceptant le premier chapitre, le prêtre propose de s'exercer. Un squelette se relève à côté : frapper, parer, rouler, reprendre son souffle et se soigner, puis l'achever, une courte leçon par étape. Il ne peut pas tuer ; une potion en cadeau. Tout garde propose le même exercice (« M'exercer »). Sans l'exercice, les touches du combat s'affichent au premier vrai combat | fait |
| PD1 | Petits défauts (1), parties : mourir reprend la dernière sauvegarde de cette partie, jamais celle d'une autre (une partie neuve revient à son point de départ) ; Nouvelle partie demande confirmation quand elle va remplacer la sauvegarde automatique | fait |
| PD2 | Petits défauts (2), grande carte : textes à la police du jeu, avec leurs accents et le nom des touches choisies ; textes, icônes et marges à la taille de l'écran (minuscules en 2560 x 1440) | fait |
| PD3 | Petits défauts (3), routes : plus aucune dans la mer ou un lac (43 tronçons, 8,3 km, dont deux sentiers au fond du lac de l'ouest) : elles suivent la rive ; 20 chemins ajoutés là où Azgaar n'en trace pas (villages sans route, Leigh et Treley coupées du reste, villes voisines) : 81 paires de villes à moins de 1,5 km l'une de l'autre demandaient un détour énorme (Bolceston à Brampton : 261 m, 12,9 km par la route), il en reste 2, de part et d'autre d'une baie | fait |
| RC1 | Relecture de tout le code, puis relecture des corrections elles-mêmes : plus de 130 points corrigés (voyageurs bloqués sur les routes, cinématiques effacées par l'offre suivante, quêtes qui se mélangeaient, inventaire et commerce, mort et venin, niveau de détail coupé en deux à l'écran, neige des hauteurs, ombres et reflets) et environ 500 lignes de code en moins. Contrôlé par un joueur automatique qui appuie au hasard (une centaine de parties, dont une partie avec un détecteur d'erreurs de mémoire) et par des scénarios joués touche par touche | fait |
| EP1 | Six éclats, six épreuves : les chapitres 10 à 15 ne se ressemblent plus (`story.ini`, `trial`). Wickhampton : une inscription à comprendre, puis l'éclat à trouver à l'oreille ; Winchbridbu : un fidèle s'enfuit avec ; Westcking : le prendre réveille sept morts ; Osterbury : le coffre reste fermé le temps de trois vagues de fidèles ; mausolée : les morts se relèvent tant que la cloche à main ne les a pas couchés ; Chichia : un chef, le Veilleur, le porte. Les objets de l'histoire ne pèsent plus rien (un sac plein bloquait le chapitre 16) | fait |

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

Shaders et assets sont recopiés à côté de l'exécutable à chaque compilation,
même quand seul l'un d'eux a changé (cible `copy_data`).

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
| `Échap` | menu (jeu en pause) ; sur la grande carte : la fermer ; pendant une cinématique : la passer |
| `Z` `Q` `S` `D` (AZERTY) ou flèches | déplacer le personnage (en caméra libre : la vue) |
| `Maj` | courir |
| `Espace` | sauter (grande carte : revenir sur soi) |
| molette | zoom |
| `M` (AZERTY) | grande carte |
| `N` | mini-carte |
| `L` | lanterne portée par le personnage |
| `E` | interagir : monter dans une barque ou sur un cheval proche (un cheval sauvage s'apprivoise en appuyant plusieurs fois), en descendre |
| `H` | siffler son cheval (une fois apprivoisé) |
| `I` | inventaire (jeu en pause) ; `Suppr` : jeter l'objet choisi |
| `J` | journal : quêtes et codex (`Tab` passe de l'un à l'autre ; jeu en pause) |
| `G` | le vent souffle vers la quête suivie |
| `1` à `4` | utiliser l'objet du raccourci (potion, pain...) |
| clic gauche | attaquer (coup d'arme, ou de poing sans arme ; appuis répétés : enchaînement ; tenu : coup chargé, une fois appris) |
| clic droit (tenu) | parer : bouclier levé (il faut en porter un) |
| `Ctrl` gauche | esquiver dans la direction de marche (en arrière sans direction) |
| `F` | sonner la cloche à main (une fois reçue) |
| `T` | passer au temps suivant (météo) |
| `F4` | caméra qui suit / caméra libre |
| `R` | pluie |
| `F5` | recharger `assets/data/materials.ini` et reconstruire le monde, remis à son tirage (version de développement seulement : la partie en cours y perd son cheval et ses coffres) |
| `V` | activer / couper la VSync |
| `F2` | afficher l'atlas de glyphes |
| `F3` | bords des glyphes nets / adoucis |

Les touches de jeu (déplacement, courir, sauter, carte, mini-carte,
lanterne, revenir sur soi, interagir, appeler son cheval, inventaire, journal,
montrer la direction, raccourcis 1 à 4, attaquer, parer, esquiver, sonner la
cloche à main) se changent dans le menu, boutons de la souris compris ; les touches de
développement (`T`, `R`, `F2` à `F5`, `V`), `F11` et `Échap` restent fixes, et
le menu les refuse.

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
Auberge...), qui s'efface après quelques secondes ; sous la mini-carte,
l'heure et le moment (« 11 h 40 · Crépuscule » : on sait pourquoi tout
rougit vers midi), puis le temps qu'il fait. Les jauges suivent les valeurs en douceur :
une baisse laisse une traînée claire qui rattrape. Barres pleines en
dégradé, graduées tous les 25 %, cadre or, couleurs sourdes (ambiance de
nuit), plus longues quand le maximum grandit (**Gains**). La vie
baisse sous les coups des squelettes (voir Combat) ; le mana se recharge lentement
(cloche à main) ; l'endurance se vide en courant (5 par seconde : 20 s
de course), en nageant vite (10), en galopant (3,5 : ~29 s), en ramant fort
(6), à chaque saut (5) et à chaque coup (12, 6 au poing), puis se recharge
(14 par seconde) après un court repos ; à zéro, on est essoufflé (la jauge
clignote) : plus de course ni de coup jusqu'à en avoir récupéré un tiers.
Course et galop se règlent dans `[stamina]` (`run`, `gallop`). En tenant la
course : 1 km en 4 min à pied (5 min avant, avec 16 par seconde), 1 min 56 s
à cheval (2 min 10 s avant, avec 7). Les infos techniques (en haut
à gauche) sont masquées par défaut (menu > Graphismes) ; l'ancienne ligne
d'aide des touches a disparu.
**Son** (`core/audio.*`, `assets/sounds/`, `tools/sound_pack.py` pour les
packs libres, les voix des hommes et les cris des bêtes, `tools/combat_sounds.py`
pour les chocs synthétisés). raylib
(miniaudio) : effets courts par groupe (plusieurs variantes, au hasard, jamais
deux fois la même de suite, hauteur variée de ±6 %) et ambiances en boucle,
chacune avec un niveau voulu que son volume rejoint en ~1,5 s. Volumes dans
**Paramètres > Son** (général, musique, effets, ambiance, créatures : cris,
morsures et cliquetis des squelettes, bêtes sauvages et de ferme ; par pas de 10 %,
gardés dans `settings.ini`, `[sound]`). **Pas** : un tous les 0,72 m en
marchant, 1,05 m en courant, un plus fort en retombant d'un saut ; à pied et
au sol seulement (pas à la nage, ni à cheval, ni en barque). Le sol choisit
le son : pont (bois), eau où l'on marche (éclaboussure), rue pavée (pierre), chemin (terre
battue), neige, sable (terre battue plus sourde et plus grave), herbe.
**Ambiances** : grillons sur la terre (moins sous la pluie, par vent fort et
près de l'eau), vent selon la météo, eau à moins de 25 m d'une rive (mer,
lac, rivière), pluie selon sa force ; elles jouent aussi sur l'écran titre
et en pause. **Combat et bêtes** : sons placés dans le monde (`Audio::playAt` :
plus faibles avec la distance, rien au-delà de 30 m ; à gauche ou à droite
selon la position ; trois voix par son, pour que plusieurs bêtes crient
ensemble). L'épée (ou le poing, plus aigu) fend l'air ; le coup touche des
os (squelette) ou une bête ; un coup reçu fait crier le chevalier, et
l'armure encaisse (plus fort avec plus d'armure) ; un cri à la mort, puis le
corps qui touche le sol (à 0,5 s de l'animation ; 0,7 s pour un fidèle ou un
sanglier, 0,55 s pour les autres bêtes). Les
ennemis à moins de 35 m font un son quand leur état change (`App::enemySounds`) :
ils voient le joueur (grognement, sifflement, os), frappent (morsure, lame
plus grave), sont touchés, bondissent (araignée), chargent (sanglier), fuient
(jappement), tombent ; chaque sorte a sa voix (`voiceOf`), un chef l'a plus
grave. Vaches et moutons appellent de temps en temps (à moins de 40 m). Un squelette qui marche cliquette tous les 1,2 m. Une meute proche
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
grillons, vent ; créatures, épée, os, trot ; musiques de RandomMind et cynicmusic), cris de vraies bêtes du National Park Service, de l'U.S. Fish & Wildlife Service, des bandes de studio de l'USC et de Wikimedia Commons (domaine public ou CC0), convertis et normalisés en Ogg par `tools/sound_pack.py`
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
**Esquive** (`App::startDodge`, `Player::dash`, `CharacterModel::tumble`,
réglages `[combat]`). Un élan de 0,5 s et ~3 m dans la direction de marche (en
arrière si l'on est arrêté), même au milieu d'un coup, qui est abandonné ; pas
essoufflé, à pied, au sol. Pendant les premiers 70 %, aucun coup ne touche.
Coûte `dodge` d'endurance (20). KayKit n'a pas d'esquive : le code fabrique
une roulade sur la pose courante (en boule, un tour vers l'avant, tourné dans
le sens de l'élan). `--dodge-at <s,s...>` : essais.
**Parade** (`App::updateGuard`, `blockStrike`, `CharacterModel::raiseShield`).
Touche tenue, bouclier porté : on avance à 55 %, sans courir ni sauter, tourné
vers l'ennemi qui va frapper (sinon le plus proche, à moins de 7 m). Un coup
venu de face (75° de part et d'autre) est arrêté pour `block` d'endurance par
point de dégâts (1,5 : 9 pour un squelette, 15 pour un guerrier) ; s'il n'en
reste pas assez, la garde cède et le coup passe. L'endurance ne revient pas
bouclier levé. **Juste à temps** (levé depuis moins de 0,25 s, après 0,4 s
baissé) : rien à payer, l'ennemi est repoussé et sonné 1,4 s
(`EnemyCamps::stagger`). Bras et bouclier posés par le code devant la poitrine
(dans les gardes de KayKit, il reste à la hanche, caché vu de haut), un peu
éclairés pour se lire la nuit. Sans bouclier : le jeu le dit.
`--block-at <s,s...>` : bouclier levé 1 s (essais).
**Cloche à main** (`App::ringHandBell`, `updateHandBell`,
`CharacterModel::raiseBell`, réglages `[combat]`). Portée une fois le chapitre
`hand_bell` de `story.ini` fini (rien de plus dans la sauvegarde). À pied, même
essoufflé ou au milieu d'un coup, qui est abandonné. Le bras se lève (0,2 s),
puis l'onde part à 12 m/s jusqu'à `bell_range` (8 m) : chaque mort à portée au
départ l'entend à son passage. Squelettes et vagabonds se couchent comme sous
les cloches des chapelles (sans butin, jusqu'à minuit ; ils comptent pour les
quêtes) ; guerriers et chefs sont sonnés 3 s. Les morts déjà abattus à portée
sont couchés eux aussi : rien ne les relève plus. Coûte `bell_mana` (50, il en
revient 1,2 par seconde) ; l'histoire baisse ce coût et allonge la portée
(**Gains**). L'onde est un anneau de lumière dorée qui passe sur
le sol, les arbres et les corps (`glowRings`, `lighting.glsl`). Le modèle est écrit par
`tools/hand_bell.py`, le son est celui de la grande cloche, plus aigu.
`--ring-at <s,s...>` : essais (il faut que le chapitre soit fini).
**Coups appris** (`App::learnMove`, `kMoves`). Les gardes les enseignent dans
l'ordre, après 3 puis 6 quêtes finies (chapitres compris) ; avant, ils disent
combien il en manque. Chaque coup est une entrée du codex (`coup_charge`,
`riposte`) : la connaître, c'est savoir le faire, et la sauvegarde la garde
déjà. **Coup chargé** (`CharacterModel::raise`, `charge`, `raiseWeapon`) :
Attaquer tenu retient l'arme en haut de son élan ; un appui bref frappe comme
avant. Après 0,6 s, un son et le cercle doré disent qu'il est prêt : deux fois
les dégâts, l'endurance de deux coups, et un guerrier de face perd sa garde
(sonné 1,5 s) au lieu d'arrêter le coup (`EnemyCamps::wards`, `heavy`). Être
touché avant de lâcher le fait perdre ; lâché trop tôt, c'est un coup simple.
**Riposte** (`riposteTime_`) : dans la seconde qui suit une parade juste à
temps, un appui porte deux coups vifs, moitié plus forts, pour l'endurance
d'un seul. `--charge-at <s,s...>` : essais.
**Gains** (`QuestBook::gains`, `App::applyGains`). La clé `gain` d'un chapitre de
`story.ini` (« sorte nombre » : `health`, `stamina`, `mana`, `bell_mana`,
`bell_range`) s'ajoute aux 100 de départ une fois le chapitre fini. Tout se
recalcule d'après le numéro du chapitre : rien de plus dans la sauvegarde, et
une partie d'avant en profite. En le recevant, le héros est remis sur pied et
une onde dorée part de lui (celle de la cloche, sans effet sur les morts).
**Forge** (`App::forgeTalk`, `forgePrice`, `forge`). Un objet d'`items.ini` qui a
une clé `forge` (gain d'attaque ou d'armure par niveau) et `forge1` à `forge3`
(prix : « or id nombre... ») se renforce chez tout forgeron, porté ou dans le
sac. Au chargement, chaque niveau devient un objet à part (`longsword_1`,
« Épée longue +1 ») qui garde l'image, le modèle et le poids de l'objet de
base (`base`) : la sauvegarde ne change pas, et il se vend plus cher. Coups
pour abattre un squelette : 3 sans forge, 2 ensuite ; un fidèle ou une
araignée : 3, puis 2 au niveau 2 ; un guerrier : 4, puis 3. Chaque chef, de
prime ou d'histoire, laisse un fer de cloche (`[loot]`, `chief`).
**Coups annoncés** (`EnemyCamps::strikeIn`, `Hud::drawWarning`). Chaque coup
d'ennemi a un élan (`windup` : loup et panthère 0,5 s, sanglier 0,55, vagabond et
fidèle 0,6, squelette et araignée 0,65, guerrier et ours 0,8) pendant lequel l'arme se lève et reste levée ; un
« ! » orange au-dessus de lui, clair et plus grand dans le dernier quart de
seconde (le moment de lever le bouclier). Un bond et une charge aussi.
**Tour de rôle, garde, chefs** (`EnemyCamps::takeTurns`, `wards`, `swing`,
`cast`). Au plus `attackers` ennemis (2, `[enemies]`) se battent à la fois : le
chef d'abord, puis les plus proches ; les autres tournent autour du joueur, à
~3 m, face à lui. Un ennemi touché sursaute, puis encaisse sans broncher
pendant 1,6 s (chef : 3,5 s) : on ne le tient plus sonné en frappant sans
arrêt. **Guerrier** : bouclier levé dès que le joueur est à moins de 5 m, sauf
pour frapper ; il arrête les coups de face (70° de part et d'autre), pivote
lentement, et sa garde cède au troisième coup arrêté (sonné 1,5 s).
**Vagabond** : quand le joueur lance un coup, il saute 2 m en arrière trois fois
sur quatre, puis souffle 2 s. **Chefs de l'histoire** (`story.ini` : `move`,
`health`, chapitres `bounty` et épreuve `keeper`) : toutes les 8 s, bras levés 1,1 s (« ! » orange), puis `glas` (le
Sonneur : une onde pâle, 7 m/s jusqu'à 10 m, qui relève deux de ses morts à
mi-vie, sans butin, sauf ceux qu'une cloche a recouchés), `sermon` (le
Prêcheur : trois cercles de feu de 1,6 m là où est le joueur, qui éclatent
0,9 s après) ou `voix` (la Voix de l'Oracle : ondes et cercles tour à tour, plus
nombreux et plus souvent à mi-vie). Onde : 12 de dégâts, cercle : 16 ; ils
passent le bouclier, pas l'esquive (rouler vers l'onde ou avec elle). Un coup qui
fait sursauter le chef, ou la cloche à main, interrompt son geste. Les primes
ordinaires gardent des chefs simples (plus de vie, coups plus forts).
**Squelettes** (`world/enemies.*`, section `[enemies]`, modèles KayKit
Skeletons CC0 : `assets/models/skeletons/SOURCE.md`). Groupes de 2 à 4 posés
au hasard sur la terre ferme au chargement (~1150 sur Tivia, une grille de
400 m, `camps_per_km2`), jamais à moins de `place_distance` m d'un lieu
habité (ville, fort, auberge...) ni sur une route ; jamais à la demande. Les
lieux dangereux ont en plus leurs gardiens (`world/places.cpp`, `guards`) :
6 squelettes à la nécropole, 4 aux donjons et aux repaires de brigands
(des vagabonds), 3 aux ruines et aux champs de bataille ; à côté du
décor s'il est au bord de l'eau, aucun si le lieu est dans une ville. Trois sortes : squelette (lame, 24 de
vie, 6 de dégâts), guerrier (hache et grand bouclier, 40, 10, plus lent),
vagabond (lame et petit bouclier, 18, 8, plus vif). Ils restent près de leur
camp et errent ; à `sight_distance` m (14), ils voient le joueur (à pied ou
à cheval, pas dans l'eau ni en barque), le poursuivent au pas de course
(3,4 m/s : on les distance en courant), s'arrêtent à portée et frappent (un
coup annoncé, qui porte au bout de l'élan si le joueur est encore devant eux) ;
au-delà de `leash_distance` m de leur camp, ils y retournent et guérissent.
Touchés : sonnés 0,45 s, repoussés, tournés vers le joueur (voir **Tour de
rôle, garde, chefs**) ; une barre de vie
s'affiche au-dessus d'eux 5 s. Morts : ils tombent, le corps reste couché
3,5 s puis s'enfonce dans le sol en 2,5 s (le modèle descend, rien n'est
dessiné sous le sol) et disparaît ; le squelette revient à son camp
`respawn_time` s plus tard, quand le joueur est loin. Couché, son sprite est
mis à la profondeur du bout du corps le plus proche de la caméra (à celle des
pieds, l'herbe devant eux recouvrait le reste du corps : on ne voyait que les
pieds) ; de même pour les chevaux et les loups vus de dos (`bodyDepth`). Collisions avec rochers, troncs, maisons ; ils ne se marchent pas
dessus, et le joueur à pied ne les traverse pas. Seuls ceux à moins de
120 m vivent. Rendu : un modèle par sorte (shader du chevalier), posé juste
avant d'être dessiné (`CharacterModel::pose` : repos, marche, course selon la
vitesse et la foulée, plus coup, coup reçu ou chute), une passe ASCII par
squelette visible (les 6 plus proches du centre de l'écran, debout d'abord). Pour qu'on ne les
prenne pas pour des vivants (même rig KayKit que le héros et les
habitants) : squelette nu, sans habits (`Skeleton_Bare.glb`, fait par
`tools/bare_skeleton.py` à partir du Minion : les trois sortes ne diffèrent
plus que par leurs armes), lumière propre (`undead_light`), dos voûté et tête
relevée (`undead_hunch`, `CharacterModel::hunch`), pas saccadés
(`undead_steps` poses par cycle de marche, `CharacterModel::jerkSteps`), yeux
qui brillent dans le noir (`undead_eyes` : couleur propre de la pièce
`Skeleton_Bare_Eyes`, sans lumière, `CharacterModel::glowMesh` ; yeux grossis
et avancés hors des orbites par l'outil, sinon l'arcade les cache vue d'en
haut).
**Loups et araignées** (modèles Quaternius CC0 :
`assets/models/beasts/SOURCE.md`). Mêmes camps que les squelettes, selon le
pays : meutes de 3 à 5 loups dans les prairies, forêts tempérées, taïga et
toundra (20 de vie, 5 de dégâts, morsure en 0,7 s, 6 m/s : on ne les sème
qu'à cheval), araignées seules ou par deux dans les bois denses et les
marais (30 de vie, 8 de dégâts, 2,5 m/s) ; ~700 loups et ~160 araignées sur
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
**Sangliers, ours, panthères** (`[enemies] beasts_per_km2`). Tirés sur une
grille à part, à 90 m au moins des autres camps, hors des chemins, à 300 m au
moins des lieux habités ; sur Tivia, 201 sangliers, 33 ours et 28 panthères.
Le **sanglier** (36 de vie, 10 de dégâts), par deux ou trois dans les prairies,
les forêts et les marais, voit le joueur à 11 m. De 3,5 à 9 m, il baisse la tête
et gratte le sol 0,75 s, puis fonce à 8 m/s presque tout droit (`Mode::Charge`) :
on s'écarte, on pare, ou on se met derrière un arbre, contre lequel il s'assomme
1,8 s. L'**ours** (90 de vie, 18 de dégâts), seul dans les forêts, la taïga et
la toundra (blanc dans les deux derniers pays du froid), ne s'en prend qu'à
qui l'approche à moins de 9 m, et ne sursaute qu'une fois toutes les 3,5 s. La
**panthère** (34 de vie, 10 de dégâts), seule dans les pays chauds (sur Tivia,
les forêts tropicales), est la plus rapide (6,1 m/s) : elle bondit, puis recule et rôde autour
du joueur près de 2 s avant de recommencer. Aucune ne fuit.
Lumière propre des ennemis (`[enemies] self_light`, shader `character.fs`) :
un fond de clarté et un liseré, pour qu'ils se détachent de la nuit loin de
la lanterne ; 0 par défaut (choix d'ambiance : silhouettes sombres hors de
la lumière, 0,6 les rend bien lisibles).
**Coups reçus et mort.** Un coup de squelette retire sa force, réduite par
l'armure portée (dégâts x 30 / (30 + armure), au moins 1 : avec casque,
cape, cotte, bottes et bouclier du départ, 20 d'armure, un guerrier enlève 6
au lieu de 10). À pied, le chevalier sursaute (Hit_A,
~0,45 s), mais pas pendant un coup ni bouclier levé, et au plus une fois par seconde (une
meute ne le cloue pas sur place), et recule d'un pas ; les bords de l'écran
rougissent un instant ; la jauge de vie garde sa traînée claire. À zéro :
il tombe (Death_A, couché, de cheval s'il était monté), les squelettes
retournent à leur camp, l'écran s'assombrit sur « Vous êtes mort », puis
4,5 s plus tard le jeu reprend la dernière sauvegarde de cette partie
(`App::lastSave_` : écrite ou chargée en dernier, jamais celle d'une autre
partie ; au moins la moitié de la vie) ; sans sauvegarde (ou en capture), au
point de départ, remis sur pied. La sauvegarde automatique attend la fin du combat
(un squelette qui poursuit, frappe ou est sonné à moins de 30 m) et une vie
d'au moins 25 % ; en quittant, de même (le menu prévient, et demande une
2e validation) : on ne reprend jamais au bord de la
mort. Pas de vie qui revient seule : potions, pain, herbes.
**Butin et cueillette** (`world/pickups.*`, `render/pickup_renderer.*`,
section `[loot]` d'`items.ini`). Un ennemi tué laisse un **sac de butin** à
côté de son corps, du côté du joueur : de l'or (squelettes : 2 à 9 pièces)
et des objets tirés selon la table de sa sorte (squelette : potion 12 %, pain
20 %, herbe 15 % ; loup : peau de loup 90 % ; araignée : soie 85 %, herbe
25 % ; sanglier : viande 90 % et défense 50 % ; ours : sa peau et de la viande ;
panthère : sa peau). Pas de sac s'il n'y a rien. Le sac reste 3 min. Des **touffes
d'herbe de rive** poussent au bord des rivières et des lacs, pas de la mer
(~560 sur Tivia, 1 ou 2 brins chacune). Cueillies, elles repoussent au bout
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
scintille. La touffe a 9 brins vert pâle (`ψ ♣ Y`) qui plient au vent et
deux fleurs crème. Les deux sont plus gros que nature et clairs, pour qu'on
les voie la nuit. Celui qu'Interagir prendrait est un peu plus clair. Leurs
glyphes sont avancés de 0,7 m vers la caméra le long du rayon de vue (même
place à l'écran) : sinon, l'herbe haute devant eux les cachait. La partie
garde les sacs au sol (section `[pickups]`, `loot` : place, contenu, temps
qu'il leur reste) et les touffes cueillies (`herbs` : graine de la touffe,
temps avant qu'elle repousse).
**Coffres.** Un camp de squelettes sur trois environ (`[loot] chest_camps`,
0,35 : 134 sur Tivia) a un coffre près de son centre, hors des troncs,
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
centre du lieu : ni maison, ni tronc, ni rocher, ni eau, ni pente raide (sa
graine vient de la position du lieu dans `places.json`, même si le lieu est
déplacé devant la porte de son bâtiment). S'y ajoutent les **marchands de
métier**, un par bâtiment de métier des villes (525 sur Tivia) : le
forgeron à côté de l'enclume, l'aubergiste et le prêtre devant la porte, le
marchand d'étal au bout de son étal (épicier, herboriste ou drapier, tiré
par étal dans `[merchant] stalls`). Devant la porte d'une forge, d'une
auberge, d'une chapelle, aucune maison n'est construite (sa place). Chaque
sorte a sa section `[merchant.<sorte>]` (`kinds`) : titre (`name`), invite
(`talk`), stock et or ; forgeron : armes et armures ; aubergiste : pain,
torches ; prêtre : potions, herbes ; épicier : pain, herbes, torches ;
herboriste : herbes, potions ; drapier : calotte, cape, gants, bottes. Il
est tourné vers le sud (face à la caméra) et joue l'animation de repos.
Apparences : le voyageur (Ranger KayKit, cape, sans carquois) ou le fourreur
(Barbarian, chapeau d'ours), tirés par ville ; forgeron Barbarian, prêtre
Mage, aubergiste Rogue, marchand d'étal Ranger ou Rogue. Rendu comme les
squelettes : un modèle par apparence, posé juste avant d'être dessiné, et une
passe ASCII par marchand visible (les 6 plus proches du centre de l'écran,
prises sur les passes des habitants : même coût en tout).
Le joueur ne le traverse pas. Interagir (« E : parler au forgeron »...) à moins
de 2 m ouvre l'**écran de commerce**, et le jeu est en pause. À gauche, ce
qu'il vend, au prix de la valeur de l'objet. À droite, le sac, que le
marchand rachète à `sell_rate` (50 %) de la valeur. Ce qu'on lui vend, il
le revend. En bas, la fiche de l'objet survolé ou choisi. Un achat ou une
vente porte sur un objet. Double-clic, clic droit ou Entrée pour acheter ou
vendre, haut et bas pour changer de ligne, gauche et droite pour changer de
liste, molette pour faire défiler (le choix suit), Échap ou `E` pour fermer. Un prix qu'on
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
**Quêtes** (`core/quests.*`, `core/quest_screens.*`, textes et réglages dans
`assets/data/quests.ini`). Le forgeron, le prêtre, l'aubergiste,
l'herboriste, le drapier et les gardes donnent du travail : interagir avec
eux ouvre une boîte de dialogue (jeu en pause) avec « Commerce » (ou
« Parler » pour un garde), « Travail » et « Au revoir » ; haut et bas,
Entrée, `E`, `1` à `4` ou clic pour répondre, Échap pour fermer. Les autres
marchands ouvrent le commerce directement. Qui donne quoi :
`[quests] givers.<métier>` ; une sorte tirée parmi celles qui ont quelque
chose à proposer. Cinq sortes :
- **nettoyer un camp** (forgeron : loups, araignées ou ours ; prêtre :
  squelettes ; garde : tous, sangliers et panthères compris) : l'un des trois camps les plus proches du donneur à moins
  de 1,5 km, pas déjà demandé ; tuer autant d'ennemis que le camp en a au
  départ (coups du joueur ou des gardes), puis revenir voir le donneur ;
- **courrier** (aubergiste) : une lettre cachetée (`letter`, `quest = true` :
  ne se vend pas) à porter à un marchand d'une autre ville, entre 400 m et
  3 km ; il paie à la remise (« Remettre la lettre ») ;
- **récolte** (herboriste : 5 à 8 herbes de rive ; drapier : 3 à 5 peaux de
  loup ou écheveaux de soie) : ce qu'on porte compte (sac et raccourcis) ;
  le journal dit où en trouver ; rendus au donneur, ils quittent le sac ;
- **objet à rapporter** (forgeron : sac de minerai d'une mine ; prêtre :
  reliquaire d'une nécropole ou d'un champ de bataille ; aubergiste :
  médaillon de ruines ou d'une grotte) : un lieu à moins de 8 km, hors des
  villes ; l'objet (`ore`, `relic`, `heirloom`, objets de quête) est dans un
  coffre posé sur une place libre près du centre du lieu, souvent gardé ;
- **prime** (garde) : un camp d'au moins deux ennemis, à moins de 2,5 km a un chef nommé (`names.*` :
  « Croc-Gris », « Vorgal aux Os Fendus »...), le premier ennemi du camp, avec
  3 fois plus de vie et des coups une fois et demie plus forts ; son nom et
  sa barre de vie sont toujours affichés au-dessus de lui ; l'abattre, puis
  revenir voir le donneur. Mort, il revient plus tard comme un ennemi
  ordinaire.

**Savoir où aller**. Sous la mini-carte, toujours : l'objectif de la quête
suivie et où il est, par la route (« Parler au prêtre de Bolceston. À 30 m de
route, au nord », `App::currentGoal`, `goalWhere`). La quête suivie est celle
choisie dans le journal (`Entrée`, ou un clic sur la ligne déjà choisie ;
sauvegardée), sinon l'histoire, sinon la première quête. Son chemin est tracé
sur les deux cartes et change à chaque étape (voir « Itinéraire et voyage »).
Si le but est sur une autre terre, il mène d'abord au passeur (« passeur de
Maclifnal, pour Showen »), puis repart du quai d'en face
(`Merchants::ferryToward` : le quai le plus près du but, et le passeur d'ici le
plus commode). Une récolte n'a pas de lieu, donc pas de chemin. Un losange doré, le même
que sur les cartes, flotte au-dessus de celui qu'une quête demande de voir
(donneur du prochain chapitre, donneur d'une quête remplie, destinataire
d'une lettre, passeur à prendre : `App::toSee`). Dans une partie neuve, les premières touches
s'affichent une par une à la place de l'indication (marcher, vent, parler,
journal, grande carte, courir : `App::lessonHint`) ; chacune disparaît dès qu'on s'en
est servi. Ce n'est pas sauvegardé : une partie reprise n'en montre plus.

**Tutoriel de combat** (`App::startTraining`, `updateTraining`, `[training]` de
`npcs.ini`). Le premier chapitre accepté, le prêtre propose de s'exercer ; tout
garde aussi, n'importe quand (« M'exercer »). Un squelette se relève à 5 m, sur
une place libre en vue du joueur (`EnemyCamps::summon`). À chaque étape, une
leçon dans la boîte de dialogue, puis la touche et le compte sous l'écran :
porter trois coups (il ne frappe pas), arrêter deux coups (étape passée sans
bouclier), rouler pendant un « ! », se soigner avec un raccourci (la leçon
suffit si rien n'est à soigner), l'achever. Il frappe pour de bon mais laisse
toujours 1 de vie, ne compte pour aucune quête et ne laisse rien ; les gardes ne
s'en mêlent pas, et l'heure attend (la cloche du crépuscule le recoucherait).
S'éloigner de 25 m arrête l'exercice. Fini, il laisse une entrée du codex (« Se
battre ») et, la première fois, une potion. Qui refuse voit les touches au
premier vrai combat (`App::combatHint` : frapper, esquiver et parer, se soigner
sous la moitié de la vie, reprendre son souffle), avant toute autre indication ;
chacune disparaît une fois réussie, et ne revient dans une partie reprise que si
l'exercice n'a pas été fait.

**Le vent montre où aller** (`G`, `App::callWind`, `updateWind`, `drawWind`).
Une rafale de 5 s souffle droit vers l'arrivée de l'itinéraire en cours (la
quête suivie, ou celui choisi sur la carte), pas le long de la route : on peut
couper à travers champs. Outre-mer, l'arrivée est le passeur à voir d'abord.
La direction est refaite à chaque image, d'où que l'on soit. Le vent du monde
tourne de ce côté et forcit : herbe, arbres, pluie et bruit suivent. Des
traits d'air (`~`) partent d'un peu derrière soi et courent dans ce sens à
10-14 m/s, écartés de 4 m au plus ;
trois sur dix portent une étincelle dorée en tête. Ils s'arrêtent au but. Pas de
seconde rafale avant la fin de la première. Sans quête, ou pour une récolte
(pas de lieu), un avis le dit. Vue 3D : pas de traits, l'herbe seule.

Récompense : `gold_base` plus tant par ennemi, par objet ou par km, et pour
un camp ou une prime un objet tiré dans `items` (sac plein : posé au sol).
Un donneur n'a qu'une quête à la fois, 6 en tout (`max_active`) ; une quête
rendue, il n'a plus rien pendant 10 min de jeu (`rest`). Le choix de la
quête suit la graine du donneur et le nombre de quêtes terminées. Avis en
haut de l'écran, sous le nom du lieu, avec un son : « Nouvelle quête »,
« Objectif rempli » (camp vide, chef abattu, assez d'objets, objet trouvé),
« Quête terminée ». Journal (`J`) : les quêtes en cours à gauche ; à droite,
l'objectif (« Tuer les loups au sud-est de Newleigh : 2 sur 3. »), la
distance et la direction depuis le joueur (récolte : où en trouver), la
récompense ; `Entrée` suit la quête, `Suppr` deux fois l'abandonne (la lettre ou l'objet
trouvé est rendu, le chef redevient ordinaire). Chaque objectif est un
losange doré sur la grande carte et la mini-carte (au bord du cercle s'il
est plus loin) : le camp, le destinataire ou le lieu de l'objet, puis le
donneur quand c'est fait. Les textes ont des mots à remplacer (`{ville}`,
`{camp}`, `{chef}`, `{objet}`, `{direction}`, `{or}`... liste en tête de
`quests.ini`).

**Fidèles de l'Oracle** (`[enemies] cult_*`, modèle KayKit Rogue_Hooded,
masqué, une dague). Des vivants : les cloches ne les couchent pas, le
crépuscule ne les agite pas, ils ne cliquettent pas (cri et chute d'un
humain). Un camp de `cult_size` (4) à côté de chacun des lieux de
`cult_places` (le champ de bataille de Bosfieldge, le château en ruine,
la statue de Winchbridbu, la colonne d'Osterbury, la pyramide en ruine, les
ruines de Modgetown) ;
30 de vie, 8 de dégâts, vifs, ils voient de plus loin que les squelettes.
Lumière propre `cult_light`, teinte des habits `cult_tint` (bleu pétrole sombre :
le vert du modèle les confondait avec les voleurs des villes). Butin : table
`cultist` (le Sermon de l'Oracle, potion, pain, dague) ; rumeur des
habitants : `camp_cult` (npcs.ini).

**Patrouilles de fidèles** (`EnemyCamps::place`, `[enemies] road_patrols`,
`dusk_patrols`, `patrol_size`). Sur les routes et les chemins (pas les rues),
une tous les ~1 / (`road_patrols` + `dusk_patrols`) km (0,2 + 0,2), de
`patrol_size` (3) fidèles : 89 sur Tivia (~370 km de routes et chemins), dont
46 qui ne sortent qu'au crépuscule. Chacune va et vient sur un tronçon de
200 m à 1,2 km (~650 m en moyenne) à au moins 250 m de tout lieu habité ;
son centre avance à ~1 m/s quand elle est près du joueur et qu'aucun des
siens ne se bat, et chaque fidèle le suit à sa place dans le groupe (plus
vite s'il est en retard). Ils voient, poursuivent et frappent comme ceux des
camps, puis rejoignent leur patrouille. Celles du crépuscule sont absentes
le reste du temps : elles sortent au crépuscule (hors de vue du joueur) et se
retirent ensuite dès qu'on ne les voit plus. Groupe 4 : ni coffre, ni
quête de prime, ni rumeur.

**Histoire principale** (`assets/data/story.ini`, « La Cloche des morts »).
La grande cloche de la nécropole de Tutford s'est tue et les morts se
relèvent. Six chapitres qui se suivent : porter une lettre du prêtre de
Bolceston au prêtre de Watch ; rapporter le battant de la cloche, volé, du
repaire des Léopards de Northleach ; le porter au forgeron de Wickneth ;
abattre « le Sonneur », chef du repaire des Ours de Perswestley ; vider la
nécropole de Tutford pour les gardes de Satonsey ; porter la nouvelle au
prêtre de Bolceston (amulette en récompense). Suite, « Les sept éclats »
(chapitres 7 et 8) : abattre le Prêcheur de Monbury, au camp des fidèles de
l'Oracle près du champ de bataille de Bosfieldge (cinématique
`oracle_voice`) ; rapporter au prêtre de Watch les ordres de Monbury, dans un
coffre du château en ruine gardé par d'autres fidèles. Puis (chapitres 9 à
13) : porter ces ordres au prêtre de Newleigh, qui garde la bibliothèque de
Knutshil, de l'autre côté de la mer (cinématique `four_stones`) ; il apprend
au héros à lire la langue du jour, puis l'envoie chercher l'éclat de cloche
de chacun des quatre monuments (Wickhampton, Winchbridbu, Westcking,
Osterbury), chacun avec son **épreuve** (plus bas). Fin
(chapitres 14 à 17) : les éclats du mausolée en ruine et de la pyramide de
Chichia ; les six éclats portés au forgeron de Wickneth, qui refond la
Première Cloche avec le bronze du vieux battant de Tutford (le septième) et
dit le prix de l'aube ; la Voix de l'Oracle, dans les ruines de Modgetown
(le village en ruine de Soleham) : une fois tombée, le héros attend le
crépuscule parmi les ruines et sonne (`ring = true` : le chapitre finit sur
place, à moins de 60 m de sa cible, sans retour au donneur ; l'heure saute au
crépuscule si besoin). Cinématique `dawn` (l'aube monte, plan « Fin »),
puis le jeu est fini : retour à l'écran titre, message `[story] finale` sous
le menu ; Continuer reprend la dernière sauvegarde, d'avant la fin.
Chaque chapitre (`[chapter.*]`)
a un donneur fixe (`giver = chapel @ Bolceston` : le premier prêtre de la
ville ; `guard @ Satonsey` : le premier garde), une sorte (`courier`,
`fetch`, `bounty`, `camp`), une cible (un marchand pour le courrier, sinon un
lieu : le coffre y est posé, ou le camp le plus proche, d'un groupe donné
avec `foes`), ses paroles et sa
récompense. Le donneur du chapitre a une réponse de plus, en premier, avec le
titre du chapitre (« Suite » quand le chapitre suivant est chez lui et
qu'aucune cinématique n'attend la fin du dialogue) ; il
donne aussi du travail ordinaire, sans repos après un chapitre. Avant de lui
parler, le chapitre est dans le journal (« Parler au prêtre de
Bolceston. ») et son donneur est un losange sur les cartes. Abandonné, un
chapitre se redemande au même donneur. La partie garde le chapitre où l'on en
est (`[quests] story`) ; un chapitre en cours est refait d'après `story.ini`
au chargement, avec ce qui était fait.
**Épreuves des éclats** (`Trial`, `App::beginFetch`, `startTrial`,
`updateTrial`). La clé `trial` d'un chapitre `fetch` dit ce qui attend le
joueur sur place ; `trial_start`, `trial_objective` et `trial_done` sont l'avis
du début, l'objectif pendant, puis celui d'après :
- `riddle` : le coffre n'est pas au pied de la pierre mais ~72 m au sud ;
  l'inscription (`riddle`) le dit à demi-mot. À moins de 45 m, l'éclat sonne
  toutes les 3,5 s, plus fort de près. Après 2 min, l'indice et la marque ;
- `runner` : un fidèle du camp porte l'éclat (losange d'or au-dessus de lui) et
  fuit dès qu'il voit le joueur ; il s'essouffle après 4 s, chaque coup le
  relance. L'éclat tombe dans un sac à part, qui ne disparaît pas ;
- `waking` : l'éclat pris, `waves` morts se relèvent autour du joueur ;
- `siege` : le coffre est scellé ; y toucher fait venir les vagues de `waves`
  (3, 4 puis 5 fidèles). S'éloigner de plus de 45 m fait tout recommencer ;
- `unquiet` : à moins de 14 m, `waves` guerriers rejoignent les morts du lieu ;
  tous se relèvent 3,5 s après être tombés, à mi-vie, sauf ceux que la cloche à
  main a couchés. Le coffre s'ouvre quand tous dorment ;
- `keeper` : le chef du camp porte l'éclat et relève `waves` morts à mi-vie.
Les ennemis venus pour une épreuve ne laissent rien et partent avec elle ; tant
qu'ils sont là, une cloche ne met pas le joueur à l'abri au crépuscule.
Rien de plus dans la sauvegarde : une épreuve pas finie recommence au
chargement ; mourir, partir ou abandonner la range de même.
**Cinématiques** (`assets/data/scenes.ini`, `core/cinema.*`). Une scène est
une suite de plans : la caméra vise un lieu de la carte (ou le héros), glisse
lentement, et une phrase s'écrit lettre après lettre dans la bande noire du
bas ; chaque plan commence et finit dans le noir, ce qui cache le chargement
du sol quand on change de lieu. Un plan peut sonner la grande cloche
(`assets/sounds/scene/bell_1.ogg`, fabriquée par `tools/bell_sound.py`, sans
téléchargement). Un chapitre lance une scène quand on l'accepte
(`scene_start`) ou quand il est fini (`scene_done`), dès que la boîte de
dialogue se ferme : « La cloche sonne » à la fin du chapitre 6. « La cloche
s'est tue » (la nécropole de Tutford, puis du héros au prêtre de Bolceston)
ouvre le jeu, dès Nouvelle partie (`[story] opening`). Le jeu est en pause ;
les morts et les habitants autour de la caméra continuent de marcher ; le HUD
et les cartes sont cachés ; Échap passe la scène, et l'on revient au héros
par un fondu. `--scene <id>` joue une scène au lancement.
**Lore en jeu** (`assets/data/lore.ini`, `core/lore.*`, d'après
`docs/lore.md`). Le journal (`J`) a un onglet **Codex** (`Tab`, `←` `→` ou
un clic) : les entrées connues à gauche, avec leur groupe (Monde, Royaumes,
Fois), le texte de l'entrée choisie à droite, et le compte (« 8 entrées sur
61 »). On part avec trois entrées (`[codex] start` : l'Evernight, les morts,
les cloches) ; une entrée s'apprend, avec un avis « Codex : ... » au-dessus
des raccourcis :
- en entrant dans un lieu : l'entrée de son royaume et celle de sa foi (clés
  `realm` et `faith` de `places.json`, noms d'Azgaar), et celle du lieu
  lui-même (`place`, ex. la nécropole de Tutford) ;
- en lisant un **livre** : 8 objets d'`items.ini` (`book = <id>`), lus depuis
  l'inventaire (Entrée, double-clic ou clic droit), une page par boîte de
  dialogue (« Page suivante », « Fermer »). Le prêtre vend *Prières du
  crépuscule* et parfois *La Paix des cloches* ou *De la Dernière Aube*, le
  forgeron parfois *Sur le fer qui sonne* ; les coffres et les squelettes
  laissent de temps en temps *De la Dernière Aube*, *Le Sermon de l'Oracle* ou
  la *Lettre d'un soldat de Bosfieldge* ; le chapitre 1 donne le *Registre de
  la cloche de Tutford*, le chapitre 3 *Le nœud du sonneur* ;
- en écoutant une **rumeur** : une réponse d'habitant sur
  `[codex] rumor_chance` (0,35) est une rumeur du royaume ou de la foi de son
  lieu (`rumor1`, `rumor2`... de l'entrée : la guerre et la Faim à Salner,
  le fer à Wickneth, le culte de l'Oracle à Aldon...), qui fait connaître
  l'entrée `rumor<n>_codex` ; à défaut, les rumeurs de camps et de coffres
  d'`npcs.ini` ;
- en lisant un **monument** : `E` près d'une pierre gravée (« lire
  l'inscription ») montre des signes de la langue du jour tirés par la pierre,
  que personne ne lit, et apprend l'entrée de la langue du jour ; une fois le
  chapitre `translated_after` fini (le 9), le héros les lit
  (`monument_translation`) et apprend l'entrée `translation_codex` (les sept
  éclats). Près d'une
  tombe (« lire la tombe ») : une épitaphe tirée par la tombe (prénom, nom,
  année de la mort, formule ; `[inscriptions]`).
**Habitants** (`world/villagers.*`). Au chargement (même tirage à chaque
fois, pas sauvegardés), selon la taille de la ville (`towns.ini` :
`folk_min`, `folk_max`, `guards`) : hameau 3 à 5 habitants, bourg 6 à 10,
grande ville 12 à 16 et 2 gardes (une capitale en a au moins 2), fort 4
gardes ; maison de marchands 3, auberge 2 ou 3 voyageurs (1 250 sur
Tivia), chacun sur une place libre autour du centre du lieu (`clearSpot` :
terre ferme, pente douce, ni maison, ni tronc, ni rocher à moins de 0,5 m).
Sur les routes et chemins (pas les rues), `[towns] road_travelers`
voyageurs par km (1 : 369 sur Tivia), chope en main : chacun suit sa route
d'Azgaar d'un bout à l'autre (d'une ville à l'autre, point après point, par
les ponts, à 1,1-1,4 m/s), se repose 20 à 40 s au bout, puis revient ;
arrêté ou écarté en chemin, il reprend au point le plus proche de lui ; un
ennemi proche le fait s'éloigner de lui au lieu de rentrer au centre d'un lieu.
Seuls ceux à moins de 120 m vivent. Ils flânent d'un point libre à un autre
dans un rayon de 10 m (hameau), 15 m (bourg), 20 m (grande ville), 12 m (fort) ou 8 m (auberge), à 0,95-1,3 m/s,
avec des pauses de 3 à 10 s ; ils contournent troncs, piliers et maisons ;
sans issue, ou après 8 s sans approcher de leur but, ils s'arrêtent et
repartent ailleurs (un voyageur fait demi-tour). Les gardes font une ronde de 8 m entre leur poste et
un point fixe. Le joueur à moins de 2,5 m : ils s'arrêtent et se tournent
vers lui ; il ne les traverse pas. Apparences (KayKit, même squelette que le
chevalier) : garde (chevalier, épée et bouclier), barbare, rôdeur (sans
carquois), mage, voleur, voleur encapuchonné (sans masque). Rendu comme les
squelettes : une passe ASCII pour chacun des plus proches du centre de
l'écran (8, 16 ou 24, marchands compris : voir **Habitants affichés**). Chacun coûtait ~0,4 ms (pose et rendu)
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
instant : le camp ennemi le plus proche (`camp_<sorte>` : squelettes, loups, ours..., à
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
sont à plus de 150 m des lieux habités (`[enemies] place_distance`) et les ennemis
ne s'en éloignent pas de plus de 40 m (80 m pour les squelettes au crépuscule) ;
les gardes ne combattent donc que si un ennemi entre dans le lieu.
**Inventaire** (`I`, ou menu > Inventaire ; `core/inventory.*`,
`core/inventory_screen.*`, `assets/data/items.ini`). Le jeu est en pause.
Trois panneaux dans le style du menu : le **sac** (onglets Tout, Armes,
Armures, À utiliser, Divers ; grille de 40 cases ; places et poids), l'**équipement**
autour du chevalier (tête, cape, torse, mains, pieds ;
cou, deux anneaux, main droite, main gauche ; 4 raccourcis pour les objets à
utiliser) et la **fiche** (vie, endurance, attaque, armure, poids porté, puis
l'objet survolé ou choisi : catégorie, rareté, valeurs comparées à ce qui est
porté au même endroit en vert ou rouge, poids, valeur, description).
**Jeter** (`InventoryScreen::throwAway`, `App::dropItem`) : `Suppr` sur l'objet
montré, ou le glisser hors du cadre ; toute la pile va dans un sac à ses
pieds, qui y reste 15 min (un sac d'ennemi : 3) et se ramasse. Les objets de
quête ne se jettent pas. Le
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
la direction), Entrée, Tab pour l'onglet. Deux piles du même objet se versent
l'une dans l'autre. Les objets sont décrits dans
`items.ini` (nom, texte, catégorie, emplacement, rareté, poids, valeur,
attaque, armure, soin, pile) avec le contenu de départ (or, sac, objets
portés). Icônes : images en pixel art (`assets/icons/items/<id>.png`, 34 px,
agrandies d'un nombre entier de fois pour rester nettes), tirées par
`tools/item_icons.py` d'un pack CC0 (voir `assets/icons/items/SOURCE.md`) ; à
défaut d'image, un dessin en symboles (`icon1..3` dans `items.ini`). Case
d'équipement vide : silhouette sombre d'un objet qui s'y porte.
**Parties sauvegardées** (`core/save_game.*`). Un fichier texte lisible par
partie dans `saves/` (ignoré par git) : `partie_1.ini` à `partie_3.ini`
(emplacements), `partie_auto.ini` (sauvegarde automatique : toutes les 5 min
de jeu et en quittant), chacun avec l'exploration de sa carte à côté
(`partie_<n>_explored.bin`). On y garde ce qui change en jouant : position et
orientation, vie, mana, endurance, inventaire (or, sac case par case,
équipement, raccourcis ; objets par leur id d'`items.ini`), son cheval
apprivoisé (lequel, où, monté ou non), la barque où l'on est assis, le temps
qu'il fait, le temps de jeu et le lieu, les quêtes en cours (`[quests]` :
donneur et cible par leur graine, ennemis tués, récompense promise, objet à
rapporter), le nombre de quêtes terminées et les donneurs au repos, les
entrées du codex connues (`[codex] known`). Le reste (relief, objets, chevaux
sauvages, barques) est recréé à l'identique au chargement ; les barques et
les chevaux sont remis à leur tirage avant d'appliquer la partie. Au
lancement, l'écran titre propose de reprendre la partie la plus récente de la
carte (Continuer : date écrite dans le fichier). Écriture à côté puis remplacement : un arrêt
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
| `--hour <h>` | heure de départ, 0 à 24 (crépuscule vers 12 h ; sinon celle de la partie) |
| `--no-aa` | sans MSAA ni bords adoucis |
| `--distance <m>` | distance de départ de la caméra |
| `--test-island` | petite île de test au lieu de la carte (aussi avec `--radius`) |
| `--overview` | affiche la grande carte (comme la touche M), pour les captures |
| `--map-zoom <m/px>` | grande carte ouverte à ce zoom, centrée sur le joueur |
| `--map-darkness <0..1>` | ambiance de la carte du jeu : 0 claire, 1 nuit (sinon `[map] darkness`) |
| `--menu <page>` | menu ouvert au départ (`main`, `settings`, `graphics`, `sound`, `controls`, `save`, `load`), pour les captures |
| `--reveal-all` | toute la carte explorée (essais, captures) |
| `--spawn <x,z>` | point de départ du joueur, en mètres (ex. `-2760.7,-444.8` : sur le pont de Bolceston) |
| `--goto <lieu>` | départ dans un lieu de la carte (`places.json`, sans tenir compte des majuscules ; ex. `Portster`) |
| `--route <lieu \| x,z>` | itinéraire tracé dès le départ (comme un clic droit sur la carte) |
| `--travel <lieu>` | voyage vers ce lieu à 1 s (comme Entrée sur la carte) |
| `--scene <id>` | joue cette cinématique de `scenes.ini` au départ (ex. `bell_silent`) |
| `--train` | exercice de combat dès le départ ; ses leçons se ferment seules (avec `--attack-at`, `--block-at`, `--dodge-at`) |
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
| `--charge-at <s,s...>` | essai : tient Attaquer 1 s à ces instants (coup chargé, s'il est connu) |
| `--dodge-at <s,s...>` | essai : esquive à ces instants |
| `--block-at <s,s...>` | essai : lève le bouclier 1 s à ces instants |
| `--ring-at <s,s...>` | essai : sonne la cloche à main à ces instants |
| `--new-game` | nouvelle partie, sans écran titre |
| `--title` | écran titre au départ, même en capture |
| `--sound` | le son joue aussi en capture (sinon silence) |
| `--load <n>` | reprend la partie `n` (0 = automatique, 1 à 3), même en capture |
| `--save <n>` | capture : écrit la partie `n` à la fin (essais de sauvegarde) |
| `--record <dossier>` | enregistre 15 images par seconde pendant `--seconds`, puis quitte |
| `--no-vsync` | images aussi vite que possible (mesure de performance) |
| `--async-chunks` | capture : le sol se charge sans attendre, comme en jeu (mesure de performance) |
| `--help` | liste des options |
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
Modifie une valeur, enregistre, puis appuie sur `F5` dans le jeu : le monde est
reconstruit (environ 3 s). Pendant le développement, le jeu lit ce fichier
directement dans le dépôt ; la copie jouable (`scripts/package.ps1`) ignore `F5`.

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

`tools/place_realms.py` ajoute ensuite à chaque lieu de `places.json` et de
`places.seed.json` son royaume et sa foi (`realm`, `faith` : noms d'Azgaar,
pris dans la cellule du lieu), sans rien changer d'autre ; le codex et les
rumeurs s'en servent :

```powershell
python tools/place_realms.py "map/Tivia Full 2026-11-27-16-32.json" assets/maps/tivia
```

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
(`beach` ; bord en dégradé : chaque symbole du sol tire sa largeur à ± 20 %),
eau où l'on marche, masque de l'eau. Départ : le lieu `spawn` de
`places.json` (Bolceston).

**Carte du jeu** (`render/world_map.*`, `world/exploration.*`,
`shaders/world_map.fs`), dans l'esprit de Zelda ou Genshin. Une mini-carte
ronde en haut à droite (touche N), centrée sur le joueur, nord en haut, 100 m
de rayon ; la grande carte (touche M) : molette pour zoomer autour du
curseur, clic glissé pour se déplacer, espace pour revenir sur soi, clic
droit pour un itinéraire, Entrée sur une ville pour y voyager ; le joueur ne
bouge pas tant qu'elle est ouverte. Les zones explorées (un disque
de `[map] reveal_radius` m autour du joueur, sur une grille de 16 m,
sauvegardée avec chaque partie) sont peintes : couleurs des
zones (biomes d'Azgaar adoucis, aux mêmes frontières sinueuses qu'au sol :
`Island::biomeMix`), relief ombré, courbes de niveau tous les
5 m (plus marquées tous les 20 m ; aucune à 0 m, elle couvrirait les plaines
côtières d'une tache sombre en escalier), eau plus sombre au large, trait de côte,
forêts (plus sombres, tachetées de houppiers ; densité des forêts du monde,
une case par 32 m) et de près des arbres un par un (les vrais sur la
mini-carte ; sur la grande carte, le shader en sème de semblables, car
calculer les objets de kilomètres carrés figeait le jeu), rivières (largeur réelle,
trait fin à la source), routes (d'abord tous les bords, puis les sentiers,
puis les grandes routes : aucun trait en travers des croisements), ponts, et
de près les maisons et les lanternes ; chevaux apprivoisés (disque sombre cerclé d'or) et, de près,
chevaux sauvages (points bruns) ; lieux découverts (icône par sorte, noms
selon le zoom, du plus important au moins important : un nom qui en couvrirait
un autre passe sous son icône, ou attend que l'on zoome), joueur en flèche, zone vue à l'écran. Textes à la
police du jeu ; textes, icônes et marges grandissent avec l'écran (1 à 720 lignes, 2 à 1440). Ailleurs, sur un fond sombre quadrillé (1 km), on ne voit que les
côtes et les frontières des zones en pointillés ; un bord nuageux sépare les
deux. Rendu en deux temps : le contenu exploré dans une image cachée, puis
posé à l'écran par le même shader, mêlé au fond selon la texture des zones
explorées. La côte de la carte est lissée (la grille de 8 m dessinerait des
marches). `--reveal-all` : toute la carte explorée ; `--map-zoom <m/px>` :
grande carte ouverte, centrée sur le joueur. En capture, l'exploration part
de zéro et n'est pas sauvegardée. Si la grille de la carte change de taille
(carte réimportée), la partie commune de l'exploration sauvegardée est
reprise (le fichier garde le coin nord-ouest de sa grille, version 2).

**Itinéraire et voyage** (`world/road_graph.*`). Sans rien faire, l'itinéraire
est celui de la quête suivie. Clic droit sur la grande carte : itinéraire
jusqu'à ce point (ou jusqu'au lieu découvert sous le
curseur), en ligne droite jusqu'à la route la plus proche, par les routes,
puis en ligne droite ; tout droit si c'est plus court (sauf si de l'eau coupe
la ligne droite : il passe alors par le pont) ou si aucune route n'y mène (Tivia a deux continents et des îles, sans routes par la mer). Le
graphe des routes a un point tous les ~6 m (68 000 à Tivia, construit en
~15 ms), relié le long de chaque route et, aux croisements, au point le plus
proche de chaque autre route à moins de 10 m ; A* (distance à vol d'oiseau)
en moins de 1 ms pour 8 km. Le tracé, doré, est sur la carte et la
mini-carte ; il se raccourcit à mesure qu'on avance, se recalcule (au plus
toutes les 3 s ; 30 si aucune route n'y mène) si on s'en écarte de plus de 30 m, s'efface à l'arrivée ou
d'un clic droit sur son arrivée ; celui de la quête suivie revient alors. Il
n'est pas sauvegardé. **Voyage** : d'où
l'on est, Entrée sur une ville découverte de la grande carte y mène (ni en
barque, ni à la nage, ni pendant un combat), avec son cheval s'il est monté
ou à moins de 40 m (mené : posé à côté) : à côté de sa pierre, au sec et
hors des maisons, après un fondu au noir.

**Passeurs** (`Merchants::place`, `App::ferryTalk`). Au bout du quai de
chaque port sur la mer (pas les pontons de rivière ni de lac), sur la rive :
un passeur (`[merchant.ferry]` d'`items.ini` : il ne vend rien). Interagir :
le quai le plus près de la quête suivie si elle est outre-mer, puis les trois
quais les plus proches sur une autre terre, avec la distance et le prix (`[boats] ferry_base` + `ferry_per_km` par km à vol d'oiseau ; 28 or de
Wickneth à Realering). On paie, puis on voyage (fondu au noir) jusqu'à côté
du passeur d'en face, cheval compris ; la ville d'arrivée n'a pas besoin
d'être découverte. Les terres (îles, continents) sont trouvées au
chargement : remplissage d'une grille de 20 m que la mer et les lacs
arrêtent (pas les rivières), parti de la case la plus à l'intérieur des
terres près de chaque passeur ; 17 passeurs sur 5 terres à Tivia (deux
continents, trois îles), ~25 ms. L'île de Chichton n'a pas de passeur (ses
deux ports ont un ponton de rivière).

**Colporteurs** (`App::placeMerchants`). Une part `[towns] road_pedlars`
(0,2) des voyageurs des routes, tirée avec la graine du voyageur : 78 sur
Tivia, soit un tous les ~5 km de route ou de chemin. Mains vides (pas de
chope). Chacun a un marchand (`[merchant.pedlar]` d'`items.ini` : potions,
pain, herbes, torches, et trois objets tirés parmi carte, dague, habits,
amulette et anneau ; 180 or) qui prend sa place à chaque image
(`Merchant::walker`) : Interagir à moins de 2 m ouvre le commerce, et la
partie garde son stock comme celui des autres marchands. Il n'est pas
dessiné (le voyageur l'est), ne donne pas de travail et n'attend pas de
lettre (ni quête de messager, ni rumeur : il bouge). Les marchands sont
donc placés après les habitants.

Ambiance : `[map] darkness` (0 = carte claire façon parchemin, 1 = carte de
nuit, par défaut ; `--map-darkness` pour essayer) assombrit les
couleurs, les désature et les refroidit un peu, pour rester dans
l'ambiance sombre du jeu ; routes, rivières et maisons suivent, les
lanternes restent vives (points de lumière sur la carte).

**Côtes et lacs.** Les côtes d'Azgaar suivent les bords de ses cellules
(lignes droites de ~200 m) : un bruit (`shore_noise`, ±10 m au plus) les rend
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
mètres (~3 m à la source, 4 à 14 m à l'embouchure ; au plus 2 fois
`wade_distance`, irrégularité des berges comprise : on les traverse toutes à
gué, enfoncé jusqu'à la taille au milieu des plus larges). Le tracé est lissé
(Catmull-Rom, puis coins coupés : un point tous les ~3 m) et déplacé de côté
par un bruit (méandres, petits détours).

Azgaar fait passer ses routes par les mêmes centres de cellules. La rivière
contourne donc les routes, les places de ville et les maisons autour (place
+ 8 m), les autres lieux et les carrefours ; les routes ne bougent pas
(`avoidRoads`). Chaque point peut glisser de 30 m de côté, par voies de
1,5 m, et la suite d'écarts la moins chère est cherchée de proche en proche
(programmation dynamique, ~150 ms pour les 196 rivières) : longer une route
de près coûte cher, la couper droit coûte peu. Un affluent finit sur l'axe et
au niveau de la rivière rejointe.

Le niveau de l'eau suit le terrain sous l'axe sans jamais remonter (minimum
depuis la source), un peu en dessous (`drop`) : le relief est creusé jusqu'à
lui (lit au niveau de l'eau, berge en pente douce sur `bank` m), parfois en
gorge quand la vallée remonte. Le plus bas de tous les tronçons proches
l'emporte (`RiverNetwork::carve`). Pour tout ce qui lit la distance à la côte
(sol, joueur, rochers, arbres, roseaux), une rivière est de l'eau comme la
mer, avec des plages étroites comme les lacs. Sa rive avance ou recule de
0,6 m au plus selon un bruit (`bankNoise`, le même dans le moteur et dans le
shader). Rendu : un ruban par rivière à son niveau (qui descend vers l'aval),
découpé par le même shader que la mer ; la distance à la berge vient du ruban
lui-même (bord, axe, bord ; coins en onglet dans les virages ; bouts en
demi-cercle, comme le lit), et les vagues descendent avec le courant
(`flow` : deux copies décalées de quelques secondes se relaient, sinon le
courant, différent d'un point à l'autre, les étirerait sans fin). Dans la mer
ou un lac, le ruban s'efface dès que leur côte est plus
loin que la berge : leur plan prend le relais, sans trait d'écume en travers
de l'embouchure (`coastDistance` et `waterLevelAt` font la même union).

Une rivière née sur la terre (pas d'un lac) part d'une source : un bassin de
2 à 3,5 m bordé de pierres (`Site::Spring`), d'où sort un filet d'eau qui
s'élargit sur 70 m ; ses plages de galets s'amincissent avec elle (ruisseau
de moins de 2 m). La source descend de 320 m au plus le long du tracé pour ne
naître ni sur une route, ni sur une place, ni sous un pont.

**Ponts** (`Island::buildBridges`). Chaque route est parcourue mètre par
mètre : un passage dans une rivière (pas la mer ni un lac) de moins de 45 m
devient un pont droit, qui déborde de 2,5 m sur chaque berge ; un bout dont
un coin touche l'eau recule encore, par pas de 0,5 m. Un passage déjà porté
par le tablier d'une autre route n'a pas de second pont (222 à Tivia). Le
tablier part du sol à chaque bout et fait une bosse (arc) pour passer à 0,9 m
au moins au-dessus de l'eau. Sur le tablier, le joueur est au sec (ni enfoncement ni
anneaux) et peut toujours marcher. Rendu (`buildBridge`) : fond plein `█`
sombre (carrés deux fois plus grands que le pas : le symbole n'occupe que
60 % de sa case), planches `=` en travers, poteaux `|` et garde-corps dont
le symbole suit la direction du pont à l'écran (`| / - \`), couleurs du bois
(`[wood]`). Rien ne pousse sous le tablier.

**Villes** (`[towns]`, `world/streets.*`). La taille vient de la
population d'Azgaar : hameau (32 m de rayon, 8 maisons), bourg (55 m, 22
maisons), grande ville (85 m, 45 maisons) ; les capitales sont des grandes
villes (à Tivia : 32 hameaux, 37 bourgs, 45 grandes villes, et 12 forts à
part). Le rayon est au plus 0,45 fois la distance à la ville la plus proche,
et le nombre de maisons suit la surface. Rues : les routes d'Azgaar qui
arrivent au centre sont les rues principales ; il en faut 2, 3 ou 4 selon
la taille, les autres partent du centre vers les plus grands vides entre
les routes. Sur chacune, une ruelle tous les ~24 m, à peu près en travers,
d'un côté puis de l'autre, qui tourne doucement et s'arrête avant l'eau, le
bord de la ville, une route ou une autre rue. Les rues sont ajoutées au
réseau des routes (rendu en terre battue, carte, lampadaires,
itinéraires) ; 552 à Tivia, tracées en ~75 ms (un damier autour de la
place a été essayé : rues du bord vides, non retenu). Dans les capitales, rues et place sont
pavées (`[paving]` : glyphes `▪■▫□` gris en rangées ; pas sur la pierre).

**Bâtiments de métier** (`assets/data/towns.ini`, `world::Trade`). Chaque
taille de ville (hameau, bourg, grande ville, fort) a son nombre de
chapelles, auberges, forges, écuries et étals. Ils prennent les premiers
emplacements de maison qui leur conviennent (porte au sud, visible) :
chapelle et auberge sur la place ou près du centre (plus loin si rien n'y
tient : rivière, mer, routes), forge le long d'une rue,
écurie vers le bord. Les auberges, halles de guilde, maisons de marchands,
douanes et bibliothèques d'Azgaar situées dans une ville deviennent le
bâtiment de leur métier (une auberge d'Azgaar compte parmi les auberges) ;
leur nom passe sur la porte (carte). Rendu : chapelle en pierre,
vitraux en arc, porte au milieu, croix au faîte, clocher à côté (abat-son,
croix au lieu du fanion ; il remplace la tour ronde) ; forge en pierre,
grande baie au foyer rougeoyant, enclume et étincelles devant, haute
cheminée aux braises ; écurie en planches, stalles à porte basse (un cheval
sur deux), foin, abreuvoir, chaume ; auberge en longère, fenêtres plus
éclairées, lanterne et tonneaux toujours ; étals sur la place, en cercle :
comptoir chargé de marchandises `● ♣ o ♦`, auvent rayé. Enseigne pendue à
une potence près de la porte : `♣` auberge, `⚒` forge, `♞` écurie, `⚜`
guilde, `⚖` marchands, `⚓` douane, `❦` bibliothèque. À Tivia : 114
chapelles, 128 auberges, 136 forges, 78 écuries, 145 étals, 14 bâtiments
nommés.

**Enceintes** (`[towns] walls`, `PropKind::Wall`). Les villes qu'Azgaar
fortifie (`"walls": true` : 75 à Tivia, pas les forts) ont une enceinte
qui suit l'enveloppe convexe des maisons élargie de 5 m, au plus au bord
de la ville (les maisons restent à 4,6 m du bord). Un cercle au bord de la
ville a été essayé : trop large pour les villes en longueur (forêt dans les
murs), non retenu. L'enceinte est faite de tronçons de ~1,2 m, chacun un
obstacle rond de 1 m de rayon (le joueur, les PNJ, les ennemis et les
chevaux s'y arrêtent). Elle s'ouvre en
porte là où passe une route ou une rue principale (les ruelles s'arrêtent
au mur), sur l'eau, les ponts et face au quai ; une muraille de moins de
5 m n'est pas construite. Une tour ronde sans porte à chaque bout de
muraille (de part et d'autre des portes) et toutes les ~22 m. Une muraille
finit toujours par une tour : si la tour ne tient pas au bout (bord de
l'eau, maison), la muraille est raccourcie jusqu'à la première place où
elle tient ; s'il reste moins de 7 tronçons entre les deux tours, la
muraille n'est pas construite. Hauteur
selon la taille : 3,4 m (hameau), 4,2 m (bourg), 5 m (grande ville) ; tour
2,6 à 3,6 m plus haute. Rendu (`buildGlyphWall`), fait pour se lire vu
d'en haut : mur de 2 m d'épaisseur ; face vue en assises de pierre
continues d'un tronçon à l'autre, pied plus sombre, meurtrières sur la face
extérieure ; dessus, de l'extérieur vers la ville, des merlons (0,55 m sur
1 m, 0,65 m de haut) au dessus clair, un chemin de ronde en dalles de
0,7 m sur deux rangées décalées, une bordure basse côté ville ; une teinte
de pierre par ville. Tours d'enceinte (`Prop::battlements`) : pierre de
leur muraille, toit conique en tuiles (une plate-forme crénelée a été
essayée, non retenue). Sur la carte : trait de pierre, tours en rond.

**Quais** (`[towns] piers`, `Island::buildBridges`). Un par port
(`"port": true`), là où la mer ou un lac est le plus près du centre (la
rive est la première eau après 3 m de terre) : 3 m sur la rive, 16 m sur
l'eau libre, tablier à 0,8 m au-dessus de l'eau. Port sur une rivière (pas
de mer à portée) : un ponton jusqu'au tiers de la rivière. Pas de quai sur
une falaise (rive à plus de 2,5 m au-dessus de l'eau). C'est un pont
(`Bridge::pier`) : on y marche au sec ; rendu sans garde-corps, pilotis qui
plongent dans l'eau, lanterne sur un pilier au bout. 28 quais pour 29 ports
à Tivia.

**Bâtiments** (`[places]` : nombre de maisons par sorte de lieu,
`house_style`). Lieu remarquable, fort : les maisons forment une couronne
autour de la place (deux si besoin). Ville : une couronne autour de la
place, puis le long des rues et des routes, du centre vers le bord (un
emplacement tous les ~3 m de chaque côté), en rangées presque jointives
(60 cm), reculées de la rue selon leur coin le plus proche (rue en biais).
Une maison est sautée si elle tomberait sur une rue, un chemin, dans l'eau
(tout le tour de son emprise est testé, un point par mètre : `clearAround`),
sur une pente, hors de la ville ou sur une voisine (à Tivia, 93 % des maisons
voulues trouvent leur place). La porte donne sur la place ou la rue. Quatre sortes (`world::BuildingType`) :
chaumière (soubassement de pierre, colombages, toit raide, cheminée),
maison de ville (rez-de-chaussée en pierre, étage à colombages en
encorbellement, pignon sur rue), longère (deux niveaux, faîte est-ouest),
tour ronde (une par fort : pierre, meurtrières, toit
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
vacillent. À Tivia : ~5 700 façades éclairées, ~12 000 lanternes.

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
(méandres, nuls aux extrémités pour que les routes se rejoignent). Azgaar trace parfois dans l'eau : à moins de 5 m de la mer ou d'un lac, la
route suit la rive, du côté le plus court ; un sentier sans autre issue
s'arrête au bord, et les bouts ainsi coupés sont reliés le long de la rive
(`RoadNetwork::keepDry`). Il oublie aussi des liaisons : un chemin est ajouté
de chaque ville sans route, puis de chaque bout de réseau à part, à la route
la plus proche (320 m au plus), enfin entre deux villes à moins de 1 km si la
route est plus de trois fois plus longue, à 200 m près
(`world::connectRoads` ; 19 à Tivia, ~0,2 s au chargement). Les
segments sont rangés dans une grille de cases de 32 m. La route garde le
rendu des sentiers (terre battue, herbe éclaircie, rochers et décor
écartés) ; le feuillage des arbres aussi s'en écarte (vue de dessus, il la
cachait). Chaque lieu de `places.json` (`[places]`, selon sa sorte :
ville selon sa taille, fort, lieu remarquable) reçoit une clairière (ni arbre, ni
rocher, ni bois mort), un sol aplani à la hauteur de son centre (près de
l'eau, raccordé au rivage entre 2 et 8 m de la rive : `coastDistance` ne
voit plus les rivières au-delà, un raccord plus large faisait une marche
invisible), une place en terre battue et une pierre levée au centre. Les lieux remarquables ont un
décor selon leur sorte (`world::Site`, `PropPlacement::placeSite`, fait des
objets que le jeu dessine déjà) : champ de bataille, rangées de stèles et
deux braseros ; nécropole (`[places] necropolis`, clairière de 40 m), un
enclos de murs bas à chaperon (`Prop::plain`) ouvert au sud entre deux
piliers et deux torchères, une allée jusqu'au grand clocher au nord (15 m,
baie en plein cintre où pend la cloche de bronze, `Prop::bell`), quatre
mausolées (`Trade::Tomb` : pierre, ardoise, croix, grille de fer, sans
fenêtre), deux braseros au milieu de l'allée et des rangées de tombes
(`PropKind::Grave` : stèle arrondie, en croix ou en ogive, parfois cassée,
tertre de terre ou dalle bordée) ; ruines et donjon (`PlaceArea::kind` 5),
murs écroulés d'une grande salle de 14 x 10 m (`Prop::broken` : crête
irrégulière, continue d'un tronçon à l'autre), deux rangées de colonnes
surtout cassées, éboulis et brasero ; bois sacré, cercle de colonnes surtout
cassées autour d'un brasero ; repaire de brigands, palissade
de pieux de 12 m de rayon (`Prop::palisade`) ouverte au sud entre deux
torches, cinq tentes autour du feu de camp (`Trade::Tent` : toile sur un
faîte nord-sud, entrée sombre, mât), troncs ; mine, éboulis, bois de soutènement, torchère et
cabane ; grotte, cercle de gros rochers ouvert au sud ; phare, une tour au
feu allumé au plus près du point (souvent au bord de l'eau) ; auberge,
maison de marchands, guilde, douane, bibliothèque, deux maisons autour d'une
petite place ; statue, un monument (`Grave` sans tombe) : grande stèle
arrondie, en ogive ou obélisque sur un socle à deux marches, gravée de
lignes de signes que personne ne sait lire (comme le disent les notes
d'Azgaar), quelques pierres autour. Un lieu remarquable dans
une ville (guilde, auberge, mine de la ville) n'a que la ville. Les lieux
sans rien à voir (rencontre, mirage, monstre marin, pirates au large, cirque...) sont
retirés au chargement. `--goto <lieu>` y fait partir le joueur ; les infos
techniques (Paramètres > Graphismes) donnent le lieu le plus proche et sa distance.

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
Les forêts couvrent ~27 % des terres de Tivia (`forest` de 0,4 à 0,6 dans
les biomes boisés) : des massifs coupés de prés, plus une mer d'arbres.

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
- **Herbe écartée** (`shaders/glyph.vs`, `App::updateGrassPushers`) : un
  chemin de 16 « pousseurs » (position, rayon, force) : le joueur, puis ses
  15 positions récentes (un point tous les 0,25 à 1,2 m selon la vitesse :
  ~1,8 s de course, du pas au galop), dont la force décroît avec l'âge.
  Chaque brin se couche dans le sens de la marche, à peine vers les bords
  (écarté des deux côtés, il laissait une tranchée de terre nue), avec sa
  part de hasard en direction et en distance : pas de bord net. Rayon et
  force pris le long du segment, le plus fort l'emporte : la traînée est
  continue même au galop, et l'herbe foulée se redresse en moins d'une
  seconde. Seuls les brins dans la boîte du chemin font la recherche.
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
  (ralenti, enfoncé jusqu'à la taille). Sous ses pas naissent des anneaux :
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
  converti en ASCII, puis posé à la profondeur de ses pieds, + 20 cm (l'herbe
  plus au sud passe devant ses jambes). Ses cases s'adaptent au zoom : il garde
  ~22 lignes de symboles (cases jusqu'à 4 px de haut de loin, fond plus
  clair), sa forme reste lisible même caméra très loin. La molette règle la
  hauteur de carte visible (~14 m au départ : caméra loin, texte des objets en
  trame serrée ; ~58 m au plus).
- **Ombres portées** (vue 2D, `src/render/shadow_map.*`, `shaders/shadow2d.*`) :
  les maillages des rochers et colonnes sont « écrasés » sur le sol le long
  des rayons de lumière et dessinés dans une image au quart de la
  résolution : rouge = ombre de la lune (parallèle, `shadow_length` dans
  `[light]` l'allonge ; 30 m au plus, effacée vers le bout, et comptée aussi
  pour ce qui est hors de l'écran), vert = ombre de la lumière qui éclaire le plus le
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
  Dans l'eau, le corps du personnage (ou du cheval) s'efface peu à peu sur
  60 cm sous la surface, bleui, avec un clapotis au bord (`soak`,
  `character.fs`) : la présence est dans l'alpha de l'image cachée, que
  `ascii.fs` reprend.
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
  bras, là où la main entre dans l'eau, et un sillage derrière (voir
  Barques). Le reflet du personnage ne montre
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
  à l'eau à côté (on nage) ; à la nage, Interagir près de la coque fait
  remonter. La coque repousse le nageur (capsule proue-poupe). Coque en glyphes dans le repère de la barque :
  trois rangs de bordés plus larges et plus clairs vers le haut (le haut
  peint d'une couleur tirée par barque), plat-bord clair, fond, trois bancs,
  étrave, tolets ; balancement (monte, roule, tangue, penche en tournant).
  Rames rangées dans la barque, ou sorties : pale dans l'eau en tirant
  (de l'avant vers l'arrière), levée au retour, manche en `| / - \` selon sa
  direction à l'écran. Coup de rame du personnage fabriqué par le code sur
  la pose assise (buste penché en avant à l'attaque, en arrière à la fin,
  bras orientés vers des directions données). Remous des pales à chaque
  coup. **Sillage** continu (barque, nageur, qui marche dans l'eau) : les 16
  dernières positions (`WaterSurface::wake`, un point tous les 0,4 à 1,2 m
  selon la vitesse) vont au shader de l'eau, qui cherche pour chaque case le
  point du chemin le plus proche : bande d'écume au milieu qui s'élargit et
  s'efface en 4 s, et deux crêtes, les bras du V, qui s'écartent à 0,36 fois
  la vitesse (angle de Kelvin) ; dans un virage, le bras extérieur tourne en
  arc. Seules les cases dans la boîte du sillage font la recherche
  (+0,1 ms par image à 1280 x 720). Lot de glyphes refait à chaque image pour les
  barques visibles, dessiné aussi dans le reflet ; hauteurs absolues (le
  relief et le fondu des brins sont coupés pour elles).
- **Robes et habits** (`render/coat.*`, `shaders/character.fs`, sections
  `[coat.<bête>.<nom>]` et `[folk]`) : chaque bête, chaque passant tire ses
  couleurs avec sa graine, toujours les mêmes d'une partie à l'autre ; rien
  n'est sauvegardé. Bêtes : une couleur par matière du modèle (corps, ventre,
  crins, naseaux, sabots), le bas des pattes jusqu'à une hauteur donnée, et des
  taches (bruit 3D dans le repère du corps au repos : elles suivent la peau).
  `biomes` réserve une robe à un pays (loups blancs de la toundra, araignées
  vertes des marais). Gens : la texture des personnages KayKit est une grille
  de 8 x 4 cases en dégradé, rangées de même pour tous (peau, cheveux,
  étoffes) ; le shader remplace la couleur d'une case et garde son dégradé.
  Forgeron et prêtre gardent la tenue de leur métier ; bleu pétrole et noir
  sont laissés aux fidèles de l'Oracle. Cape des gardes : une couleur par ville.
- **Chevaux** (`world/horses.*`, `render/animal_model.*`, `[horses]`) :
  un modèle animé de Quaternius (CC0, `assets/models/animals/SOURCE.md`) et
  onze robes (voir « Robes et habits »). Troupeaux de 2 à 5 posés au hasard dans les
  prairies et les savanes (`herds_per_km2`), et dans les clairières des
  forêts tempérées et de la taïga (`clearing_herds` fois cette densité), loin de
  l'eau, dans un pré dégagé (pas de forêt au centre ni à 20 m autour). Toute
  la carte est remplie au chargement (1 050 chevaux sur Tivia, pas zone par
  zone). Chaque cheval
  broute, se repose, marche dans le pré autour du centre de son troupeau ;
  un cheval sauvage s'enfuit au galop si l'on arrive en courant (moins de
  `flee_distance` m) ou si l'on surgit tout près. Approché au pas, on
  l'apprivoise en appuyant plusieurs fois sur Interagir (`E`) : chaque appui
  remplit une jauge (sous l'indication), qui se vide doucement ; le cheval
  reste calme et regarde le joueur tant qu'on l'apprivoise (environ 9 appuis
  rapides). Jauge pleine, on monte : les touches de déplacement le tournent et
  le font avancer au trot (4,5 m/s), au galop avec la course (9,5 m/s) ; il
  reste sur la terre, les ponts et l'eau où il a pied (à 4 m de la rive, il en a
  jusqu'au ventre), et glisse le long du bord. Rochers, troncs et maisons
  l'arrêtent, monté ou non : son corps est fait de trois disques le long de
  son axe (croupe, ventre, poitrail ; ~2,3 m sur 0,8), repoussés hors des
  emprises comme le joueur ; il glisse le long d'un obstacle frôlé, freine
  de face ; un cheval libre se détourne pour le contourner, et n'est jamais
  posé dans un arbre. `E` à nouveau : on descend à
  côté de lui. `H` : il vient, à la nage s'il le faut (de plus de 120 m, il
  arrive d'abord à 60 m, hors de vue). Seuls les chevaux à moins de 150 m vivent ; les autres
  attendent. Rendu comme le personnage : le modèle 3D (shader du
  personnage, couleurs des matériaux passées en sRGB) est rendu dans une
  image cachée puis converti en symboles, une passe ASCII par cheval visible
  (les 8 bêtes les plus proches du centre de l'écran) ; le cheval monté est dans la
  même image que son cavalier. Repos, broutage, tête basse, pas et galop
  mêlés selon la vitesse. La foulée (`gait`, en cycles) avance chaque image
  de la distance parcourue divisée par la longueur d'une foulée à la vitesse
  du moment (`App::advanceGaits`, aussi pour loups, araignées, squelettes et
  habitants). Avant, les mètres cumulés étaient divisés par cette longueur :
  dès que la vitesse changeait (départ, arrêt, passage au galop), les pattes
  sautaient d'un bout du cycle à l'autre (jusqu'à 30 cycles/s mesurés à
  l'arrêt, contre 1,7 au galop).
  Deux corrections pour ce modèle (export Blender) : le squelette au repos
  est ramené dans le repère des animations (échelle x100, rotation de
  l'armature), et le mélange de deux animations est fait par le jeu (celui
  de raylib faisait disparaître le cheval). Cavalier : pose assise de
  KayKit, cuisses écartées de part et d'autre du dos, mains aux rênes,
  0,3 m en avant du milieu du cheval ; il monte et descend avec les foulées.
- **Autres bêtes paisibles** (`[animal.<nom>]`, `App::placeWildlife`) : mêmes
  troupeaux et mêmes gestes que les chevaux (`world/horses.*`), un modèle et des
  robes par sorte, un tirage à part. `farms` : bêtes de ferme, tant de troupeaux
  par ville ou village, dans les prés à moins de 90 m de son bord (322 vaches,
  399 moutons) ; sinon `herds_per_km2`, `biomes` et `clearing` (place dégagée
  autour du troupeau), à 40 m au moins des villes (2 453 cerfs, biches, rennes
  et antilopes, 451 renards). Une robe peut enlever les cornes, mettre des bois
  (`horns`) ou faire un petit (`size` : faon, veau, agneau). Elles fuient sans
  se laisser apprivoiser. Huit bêtes au plus à l'écran, chevaux compris. Les
  modèles (`tools/beasts.py`) sont le cheval et le loup de Quaternius,
  remodelés le long de leurs os : ils gardent leurs animations. Mesuré :
  4,2 ms par image devant huit moutons, 3,9 dans un pré vide.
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
  `src/render/shader_loader.*` ; les bruits communs sont dans `noise.glsl`) : lune faible et bleutée, ambiante très
  sombre, jusqu'à 8 lumières ponctuelles qui vacillent (lanterne portée ; sur
  l'île de test seulement, brasier de la ruine et petits feux ; les fenêtres,
  lampadaires et feux des camps, bien plus nombreux, passent par une carte de
  lumière). Sur la pierre et le personnage, la lumière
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
  16 fois moins jusqu'à 110 m (les brins s'effacent en fondu). En vue 2D,
  tout l'écran est au même niveau, celui du zoom : sinon un bord droit le
  traverserait, bien visible sur la neige. Seules les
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
  voisines. Seuls les maisons, murailles, lampadaires et décors des lieux (et
  la ruine de l'île de test) sont placés une fois pour toutes, au
  chargement. Chargement : 0,2 s pour une île de 40 m de rayon, 1 s à 2000 m
  (au lieu de 92 s quand tous les objets étaient placés au lancement).
- **Relief** (`Island::heightAt`, section `[terrain]`) : une colline de
  test près du départ, plateau au bord irrégulier, falaise presque verticale
  tout autour sauf d'un côté où une rampe permet de monter. On ne marche pas
  sur une pente de plus de 1 m par mètre : on longe la falaise. Les glyphes
  du sol, objets et arbres sont posés à la hauteur du terrain ; le sol est
  éclairé selon sa pente et l'ombre de la colline (lune), les hauteurs un peu
  plus claires (+ 21 % dès 3 m). Là où la pente dépasse `cliff_slope`, le sol
  devient falaise :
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
  **Feuillage en lettres** (vue 2D) : les masses de feuillage sont des volumes
  (`addTreeFill`, `addMassFill`) rendus dans une image cachée puis convertis
  en lignes de caractères, comme la pierre (`App::treeText_`,
  `shaders/stone_text.fs` ; symboles `text_symbols`, fond `text_background`).
  `shaders/tree_fill.fs` fait le ton : dessus éclairé, touffes de 25 et 60 cm
  avec un côté clair et un creux, contour un peu sombre, bord déchiqueté,
  frémissement au vent. Il ne reste en glyphes que les feuilles du bord, qui
  plient. Chaque arbre a sa clarté (0,72 à 1,27) : deux voisins de même espèce
  se distinguent. La vue `--3d` garde tout le feuillage en glyphes
  (`GroundContext::textLeaves`).
  *Conifère* (pin, sapin, épicéa) : un tronc court, puis des étages de
  branches (`coneTiers`) : des étoiles de 5 à 11 branches qui retombent et se
  recouvrent, claires au bout et sombres au creux, sous l'étage du dessus. En
  lettres, chaque côté a ses symboles (`needle_symbols` : `/` à gauche, `^` au
  milieu, `\` à droite), rangés après ceux des feuilles
  (`AsciiPass::setLeafRamps`). Tout l'arbre se balance avec
  les rafales (`sway`), feuilles et masses ensemble (`shaders/wind.glsl` ; la
  hauteur au-dessus du pied est dans la longueur des normales). Forêts : massifs tirés d'un bruit (`forest_cover`, ou
  `forest` du biome, `forest_scale`), là où il dépasse un seuil choisi pour
  couvrir la part voulue (quantiles du bruit mesurés une fois, table dans
  `PropPlacement::forestFrom`) ; arbres isolés ailleurs. Collision : le tronc
  seulement.
  Ombre portée : un cône invisible dessiné dans l'image des ombres. L'arbre
  est opaque et cache ce qui passe derrière lui.
  *Feuillu* (chêne, bouleau, acacia, saule, géant tropical) : un **squelette
  de branches** visible (`branches` maîtresses réparties autour du tronc
  selon l'angle d'or, qui montent en s'arquant vers le bord de la couronne,
  deux rameaux chacune) et un **bouquet de feuilles** au bout de chaque
  branche et de chaque rameau, plus un au sommet : un ellipsoïde bosselé,
  éclairé comme le reste (lune, lanternes, brouillard) ; entre les bouquets,
  on voit les branches et ce qui est derrière. Couronne plate haut perchée et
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
  feuilles), bouche les trous entre les traits. *Arbre mort* : tronc et branches nues en traits. Couleur claire :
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
- **Crépuscule** (`App::duskAmount`, `App::skyLight`) : le jeu a une heure
  (24 min réelles par jour ; 9 h au début d'une partie ; sauvegardée,
  `[world] hour`). Vers midi (de 11 h 30 à 12 h 30, fondu adouci d'une
  demi-heure avant et après), le soleil approche de l'horizon sans le
  franchir (docs/lore.md) : la lumière de la lune glisse vers une lueur
  rouge, basse et venue du sud (direction, couleur, intensité), l'ambiante
  et le brouillard rougissent, les ombres s'allongent vers le nord, et une
  bande rouge monte du bas de l'écran (le sud, vu de dessus). Les nuages
  l'affaiblissent comme la lune. Sous la mini-carte : « Crépuscule » au lieu
  de « Nuit » ; au premier crépuscule, l'entrée du codex s'apprend. L'heure
  s'arrête quand le jeu est en pause. Réglages : section `[dusk]`.
- **Cloches** (`App::ringBells`, `EnemyCamps::layDown`) : quand le crépuscule
  commence, chaque chapelle sonne ; les squelettes dont le camp est à moins
  de 250 m tombent (sans butin) et ne reviennent pas avant minuit (`laid`).
  La grande cloche (lieu `great`, la nécropole de Tutford) reste muette tant
  que l'histoire ne l'a pas réparée (story.ini `great_bell` : après ce
  chapitre) ; ensuite elle couche les morts à 3 km. Le joueur entend 3 coups
  de la cloche la plus proche, s'il est assez près. Dans une cinématique,
  un plan qui sonne à la grande cloche réparée couche aussi ses morts. Les
  morts couchés ne sont pas sauvegardés (aucun ennemi ne l'est). Réglages :
  section `[bells]`.
- **Aube et fin du jeu** (`App::dayAmount`, `QuestBook::dawnRisen`,
  `App::returnToTitle`) : une fois le chapitre `[story] dawn` fini (la
  Première Cloche a sonné), l'aube monte en 26 s pendant la cinématique
  `dawn` : la lueur rouge s'efface, un soleil doré (levé de 6 h à 19 h, de
  l'est à l'ouest, plus chaud à l'horizon) éclaire le monde ; ambiante,
  brouillard (le ciel) et ombres suivent, en tons chauds. Les plans qui
  sonnent couchent les morts qu'on voit. Après le dernier plan (« Fin »), le
  jeu est fini : écran titre, message `[story] finale` sous le menu, et le
  monde redevient la partie neuve écrite au lancement (`partie_neuve.ini`,
  jamais listée) ; rien n'est sauvegardé après la cloche, Continuer reprend
  avant. Réglages : section `[dawn]`.
- **Conséquences du crépuscule** (`EnemyCamps::rise`, `setRestless`,
  `App::underBell`) : au son des cloches, les squelettes abattus que les
  cloches n'ont pas couchés se relèvent à leur camp ; tant que dure le
  crépuscule, ceux qui sont debout voient et poursuivent deux fois plus loin
  (`restless`). À portée d'une cloche qui sonne (250 m d'une chapelle, 3 km
  de la grande cloche réparée), le joueur est à l'abri : rien ne le
  poursuit. Au premier crépuscule passé dehors, le codex apprend « Les morts
  sans cloche » ; passé à l'abri, « Le refuge des villes ». Leurs rumeurs, et
  celle des cloches, peuvent venir de n'importe quel habitant
  (lore.ini `[codex] common`).
- **Monde** (`src/world/`) : forme de l'île, objets, joueur, météo, sans
  aucune notion d'affichage.

## Arborescence

```
src/core/     boucle, entrées (touches assignables), menu, réglages, temps
src/world/    carte, entités, collisions (ne connaît rien du rendu)
src/render/   atlas, instances, recettes de matières, passes d'effets
shaders/      GLSL
assets/       polices, icônes, sons, carte importée, données (.ini), modèles .glb
tools/        scripts Python : import de la carte, modèles (Blender), icônes, sons
scripts/      compilation, dossier jouable
docs/         le monde et son histoire (lore.md)
map/          la carte dessinée dans Azgaar
```

## Crédits

- Police [DejaVu Sans Mono](https://dejavu-fonts.github.io/) : licence libre,
  voir `assets/fonts/DejaVuSansMono-LICENSE.txt`.
- Chevalier et animations : KayKit de Kay Lousberg (www.kaylousberg.com),
  licence CC0, voir `assets/models/kaykit/SOURCE.md`.
- Cheval, loup, araignée, et les bêtes qui en sont tirées : Quaternius, licence
  CC0, voir `assets/models/animals/SOURCE.md` et `assets/models/beasts/SOURCE.md`.
- Icônes des objets : Henrique Lazarini (7Soul1), licence CC0, voir
  `assets/icons/items/SOURCE.md`.
- Sons et musiques : licence CC0 ou domaine public, auteurs dans
  `assets/sounds/SOURCE.md` ; cris des bêtes : National Park Service et
  bibliothèque sonore de l'USC, entre autres.
- Technique inspirée du travail d'[Ansenjeo](https://www.tiktok.com/@ansenjeo)
  (symboles arrangés en motifs, une grille par matière). Univers, assets et
  code sont originaux.
