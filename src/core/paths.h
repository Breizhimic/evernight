#pragma once

#include <string>

namespace core {

// Chemin complet d'un fichier livré avec le jeu (shaders/, assets/), construit
// à partir du dossier de l'exécutable : le jeu se lance de n'importe où.
std::string dataPath(const std::string& relative);

// Fichier (ou dossier) de données modifiable sans recompiler : pendant le
// développement, on lit directement celui du dépôt (assets/...) s'il existe ;
// sinon (ou dans le dossier jouable) la copie placée à côté de l'exécutable.
std::string editableDataPath(const std::string& relative);

// Dossier jouable (scripts/package.ps1) : un fichier « evernight.dist » à côté
// de l'exécutable. Le jeu n'y lit que ses propres fichiers (pas le dépôt) et
// écrit parties, réglages et journal dans %APPDATA%\Evernight.
bool packagedBuild();

// Fichier de l'utilisateur (parties, réglages, exploration, journal) :
// pendant le développement, dans saves/ du dépôt ; dossier jouable :
// %APPDATA%\Evernight\ ; sinon saves/ à côté de l'exécutable. Le dossier est
// créé s'il manque.
std::string savePath(const std::string& relative);

}  // namespace core
