#pragma once

#include "world/props.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace render {

// Nature d'une face, d'après son matériau :
//  - Stone      : pierre nue (matériau Blender « stone ») ;
//  - StoneMossy : pierre générée par le code, mousse selon la pente ;
//  - Moss       : face couverte de mousse (matériau Blender « moss »).
enum class Surface : unsigned char { Stone, StoneMossy, Moss };

// Triangles de tous les rochers et colonnes, en coordonnées monde, avec une
// normale par face (facettes nettes : chaque face reçoit un éclairage uniforme).
struct PropGeometry {
    std::vector<Vector3> positions;   // 3 sommets par triangle
    std::vector<Vector3> normals;     // normale de la face, répétée 3 fois
    std::vector<Color> colors;        // teinte de l'objet, répétée 3 fois
    std::vector<Surface> surfaces;    // un par triangle
};

// Modèle chargé depuis un .glb (assets/models/rocks), en coordonnées locales.
struct PropModel {
    std::string name;                 // nom du fichier
    std::vector<Vector3> positions;   // 3 sommets par triangle
    std::vector<Surface> surfaces;    // un par triangle
    float footprint = 1.0f;           // rayon de l'emprise au sol à l'échelle 1 (m)
};

// Charge tous les .glb d'un dossier. Le nom de chaque matériau Blender choisit
// la nature des faces : « stone » ou « moss » (autre nom : pierre + avertissement).
std::vector<PropModel> loadPropModels(const std::string& folder);

// Rocher : sphère subdivisée déformée par un bruit 3D, aplatie, enfoncée.
// Colonne : socle, fût en tambours, chapiteau ; sommet dentelé si cassée.
// Modèle : copie d'un PropModel, tournée et mise à l'échelle.
PropGeometry buildPropGeometry(const std::vector<world::Prop>& props, const std::vector<PropModel>& models,
                               Color rockTint, Color columnTint, Color mossTint);

// Copie la géométrie dans un Mesh raylib et l'envoie au GPU.
Mesh uploadPropMesh(const PropGeometry& geometry);

}  // namespace render
