#include "render/prop_mesh.h"

#include "render/glb_materials.h"
#include "world/noise.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <utility>

namespace render {

namespace {

struct Triangle {
    int a, b, c;
};

// Icosaèdre (20 faces) puis subdivision : chaque triangle est coupé en 4,
// les nouveaux sommets sont remis sur la sphère. 2 niveaux = 320 faces.
void icosphere(int subdivisions, std::vector<Vector3>& verts, std::vector<Triangle>& tris) {
    const float t = (1.0f + std::sqrt(5.0f)) / 2.0f;
    verts = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t},
             {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    for (Vector3& v : verts) v = Vector3Normalize(v);
    tris = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4},
            {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8},
            {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    for (int s = 0; s < subdivisions; ++s) {
        std::map<std::pair<int, int>, int> midpoints;   // arête -> sommet du milieu
        auto middle = [&](int i, int j) {
            const auto key = std::minmax(i, j);
            const auto it = midpoints.find(key);
            if (it != midpoints.end()) return it->second;
            verts.push_back(Vector3Normalize(Vector3Lerp(verts[i], verts[j], 0.5f)));
            const int index = static_cast<int>(verts.size()) - 1;
            midpoints[key] = index;
            return index;
        };
        std::vector<Triangle> next;
        for (const Triangle& tri : tris) {
            const int ab = middle(tri.a, tri.b), bc = middle(tri.b, tri.c), ca = middle(tri.c, tri.a);
            next.push_back({tri.a, ab, ca});
            next.push_back({tri.b, bc, ab});
            next.push_back({tri.c, ca, bc});
            next.push_back({ab, bc, ca});
        }
        tris = std::move(next);
    }
}

// Ajoute un triangle avec sa normale de face. `outward` indique grossièrement
// l'extérieur : si la normale pointe à l'opposé, on inverse l'ordre des
// sommets. Les faces vues de l'extérieur sont ainsi toutes dans le sens
// trigonométrique (sinon le GPU les éliminerait comme « faces arrière »).
void addTriangle(PropGeometry& g, Vector3 a, Vector3 b, Vector3 c, Color color, Vector3 outward,
                 Surface surface = Surface::StoneMossy) {
    Vector3 n = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
    const float len = Vector3Length(n);
    if (len < 1e-8f) return;
    n = Vector3Scale(n, 1.0f / len);
    if (Vector3DotProduct(n, outward) < 0.0f) {
        std::swap(b, c);
        n = Vector3Negate(n);
    }
    for (const Vector3& v : {a, b, c}) {
        g.positions.push_back(v);
        g.normals.push_back(n);
        g.colors.push_back(color);
    }
    g.surfaces.push_back(surface);
}

Color shade(Color c, float k) {
    auto ch = [k](unsigned char v) { return static_cast<unsigned char>(std::clamp(v * k, 0.0f, 255.0f)); };
    return Color{ch(c.r), ch(c.g), ch(c.b), 255};
}

void addRock(PropGeometry& g, const world::Prop& p, Color tint) {
    std::vector<Vector3> verts;
    std::vector<Triangle> tris;
    icosphere(1, verts, tris);   // 80 faces : grandes facettes, rocher anguleux

    const float seedOffset = static_cast<float>(p.seed % 1000U) * 1.37f;
    const float sx = p.radius * (0.85f + 0.15f * world::unitFloat(world::hash32(p.seed + 1U)));
    const float sz = p.radius * (0.85f + 0.15f * world::unitFloat(world::hash32(p.seed + 2U)));
    const float sy = p.height * 0.75f;
    const float c = std::cos(p.yaw), s = std::sin(p.yaw);

    // Déformation : chaque sommet est poussé vers l'intérieur ou l'extérieur
    // selon un bruit 3D lu à sa direction : bosses et creux.
    for (Vector3& v : verts) {
        const float n = world::fbm3(v.x * 1.8f + seedOffset, v.y * 1.8f, v.z * 1.8f - seedOffset, p.seed, 3);
        const float k = 0.6f + 0.55f * n;
        Vector3 w{v.x * k * sx, v.y * k * sy, v.z * k * sz};
        // Rotation autour de la verticale, puis placement (enfoncé dans le sol).
        v = Vector3{p.x + w.x * c + w.z * s, w.y + sy * 0.25f, p.z - w.x * s + w.z * c};
    }
    const Color color = shade(tint, 0.9f + 0.2f * world::unitFloat(world::hash32(p.seed + 3U)));
    const Vector3 center{p.x, sy * 0.25f, p.z};
    for (const Triangle& t : tris) {
        const Vector3 mid = Vector3Scale(Vector3Add(Vector3Add(verts[t.a], verts[t.b]), verts[t.c]), 1.0f / 3.0f);
        addTriangle(g, verts[t.a], verts[t.b], verts[t.c], color, Vector3Subtract(mid, center));
    }
}

// Tronc de prisme vertical à `sides` côtés, entre y0 et y1. Sommet dentelé si
// `jagged` > 0 (hauteur aléatoire de chaque sommet du haut).
void addPrism(PropGeometry& g, Vector3 base, float y0, float y1, float r0, float r1, int sides, float yaw,
              float jagged, std::uint32_t seed, Color color) {
    std::vector<Vector3> bottom, top;
    for (int i = 0; i < sides; ++i) {
        const float a = yaw + 2.0f * PI * static_cast<float>(i) / static_cast<float>(sides);
        const float ca = std::cos(a), sa = std::sin(a);
        const float dent = jagged * (world::unitFloat(world::hash32(seed + static_cast<std::uint32_t>(i))) - 0.5f);
        bottom.push_back({base.x + ca * r0, y0, base.z + sa * r0});
        top.push_back({base.x + ca * r1, y1 + dent, base.z + sa * r1});
    }
    const Vector3 topCenter{base.x, y1 - jagged * 0.3f, base.z};
    const Vector3 up{0.0f, 1.0f, 0.0f};
    for (int i = 0; i < sides; ++i) {
        const int j = (i + 1) % sides;
        const Vector3 mid = Vector3Scale(Vector3Add(bottom[i], top[j]), 0.5f);
        const Vector3 out{mid.x - base.x, 0.0f, mid.z - base.z};   // côté : vers l'extérieur de l'axe
        addTriangle(g, bottom[i], top[j], bottom[j], color, out);
        addTriangle(g, bottom[i], top[i], top[j], color, out);
        addTriangle(g, topCenter, top[j], top[i], color, up);      // dessus
    }
}

void addColumn(PropGeometry& g, const world::Prop& p, Color tint) {
    const float shaft = p.radius / 1.35f;   // rayon du fût
    const Vector3 at{p.x, 0.0f, p.z};
    const Color color = shade(tint, 0.9f + 0.2f * world::unitFloat(world::hash32(p.seed + 3U)));

    // Socle (plus large), puis tambours empilés légèrement décalés (usure).
    addPrism(g, at, -0.05f, 0.18f, p.radius, p.radius * 0.95f, 8, p.yaw, 0.0f, p.seed, shade(color, 0.85f));
    const float capital = p.broken ? 0.0f : 0.24f;
    const float shaftTop = p.height - capital;
    const int drums = std::max(1, static_cast<int>(std::lround((shaftTop - 0.18f) / 0.55f)));
    const float drumHeight = (shaftTop - 0.18f) / static_cast<float>(drums);
    for (int d = 0; d < drums; ++d) {
        const std::uint32_t ds = world::hash32(p.seed + 17U * static_cast<std::uint32_t>(d + 1));
        const float wobble = 0.015f;
        const Vector3 c{at.x + (world::unitFloat(ds) - 0.5f) * wobble, 0.0f,
                        at.z + (world::unitFloat(ds + 1U) - 0.5f) * wobble};
        const float r = shaft * (0.94f + 0.06f * world::unitFloat(ds + 2U));
        const float y0 = 0.18f + drumHeight * static_cast<float>(d);
        const bool last = d == drums - 1;
        const float jagged = (last && p.broken) ? 0.35f : 0.0f;
        addPrism(g, c, y0, y0 + drumHeight, r, r * 0.98f, 12, p.yaw + world::unitFloat(ds + 3U) * 0.4f, jagged, ds,
                 color);
    }
    if (!p.broken) {
        addPrism(g, at, shaftTop, shaftTop + 0.08f, shaft, p.radius * 1.0f, 8, p.yaw, 0.0f, p.seed, color);
        addPrism(g, at, shaftTop + 0.08f, p.height, p.radius * 1.0f, p.radius * 1.0f, 8, p.yaw, 0.0f, p.seed,
                 shade(color, 1.05f));
    }
}

void addModel(PropGeometry& g, const world::Prop& p, const PropModel& model, Color stoneTint, Color mossTint) {
    const float c = std::cos(p.yaw), s = std::sin(p.yaw);
    auto place = [&](Vector3 v) {
        v = Vector3Scale(v, p.scale);
        return Vector3{p.x + v.x * c + v.z * s, v.y, p.z - v.x * s + v.z * c};
    };
    const Color stone = shade(stoneTint, 0.9f + 0.2f * world::unitFloat(world::hash32(p.seed + 3U)));
    for (size_t t = 0; t < model.surfaces.size(); ++t) {
        const Vector3 a = place(model.positions[t * 3]);
        const Vector3 b = place(model.positions[t * 3 + 1]);
        const Vector3 d = place(model.positions[t * 3 + 2]);
        // Le .glb est déjà dans le bon sens (glTF : faces avant dans le sens
        // trigonométrique) : on garde l'ordre en donnant sa propre normale.
        const Vector3 n = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(d, a));
        const Surface surface = model.surfaces[t];
        addTriangle(g, a, b, d, surface == Surface::Moss ? mossTint : stone, n, surface);
    }
}

// Couleurs des maisons (enduit, toit), tirées par maison.
Color houseWall(std::uint32_t seed) {
    static const Color kWalls[] = {{196, 178, 140, 255}, {170, 150, 120, 255}, {206, 196, 170, 255}, {150, 120, 90, 255}};
    return kWalls[world::hash32(seed + 11U) % 4U];
}
Color houseRoof(std::uint32_t seed) {
    static const Color kRoofs[] = {{150, 70, 50, 255}, {96, 96, 110, 255}, {140, 110, 60, 255}, {120, 60, 45, 255}};
    return kRoofs[world::hash32(seed + 23U) % 4U];
}

// Maison (style « blocs de texte ») : murs, toit à deux pans (faîte
// est-ouest, débord de 30 cm), fenêtres (quadrilatères chauds posés 2 cm
// devant les murs sud et nord).
void addHouse(PropGeometry& g, const world::Prop& p) {
    const float x0 = p.x - p.halfX, x1 = p.x + p.halfX, z0 = p.z - p.halfZ, z1 = p.z + p.halfZ;
    const float h = p.height, top = p.height + p.roof, o = 0.3f;
    const Color wall = houseWall(p.seed), roof = houseRoof(p.seed), timber{70, 50, 34, 255}, window{255, 196, 110, 255};
    auto quad = [&](Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color, Vector3 out) {
        addTriangle(g, a, b, c, color, out, Surface::Stone);
        addTriangle(g, a, c, d, color, out, Surface::Stone);
    };
    // Murs.
    quad({x0, 0, z1}, {x1, 0, z1}, {x1, h, z1}, {x0, h, z1}, wall, {0, 0, 1});
    quad({x0, 0, z0}, {x1, 0, z0}, {x1, h, z0}, {x0, h, z0}, shade(wall, 0.9f), {0, 0, -1});
    quad({x0, 0, z0}, {x0, 0, z1}, {x0, h, z1}, {x0, h, z0}, shade(wall, 0.95f), {-1, 0, 0});
    quad({x1, 0, z0}, {x1, 0, z1}, {x1, h, z1}, {x1, h, z0}, shade(wall, 0.95f), {1, 0, 0});
    // Pignons et toit.
    addTriangle(g, {x0, h, z0}, {x0, h, z1}, {x0, top, p.z}, shade(wall, 0.9f), {-1, 0, 0}, Surface::Stone);
    addTriangle(g, {x1, h, z0}, {x1, h, z1}, {x1, top, p.z}, shade(wall, 0.9f), {1, 0, 0}, Surface::Stone);
    const float drop = o * p.roof / std::max(p.halfZ, 0.1f);
    quad({x0 - o, h - drop, z1 + o}, {x1 + o, h - drop, z1 + o}, {x1 + o, top, p.z}, {x0 - o, top, p.z}, roof, {0, 1, 1});
    quad({x0 - o, h - drop, z0 - o}, {x1 + o, h - drop, z0 - o}, {x1 + o, top, p.z}, {x0 - o, top, p.z}, shade(roof, 1.1f), {0, 1, -1});
    // Porte (sud) et fenêtres (sud et nord), un peu devant les murs.
    const float door = p.x + (world::unitFloat(world::hash32(p.seed + 5U)) - 0.5f) * p.halfX;
    quad({door - 0.45f, 0.0f, z1 + 0.02f}, {door + 0.45f, 0.0f, z1 + 0.02f}, {door + 0.45f, 1.9f, z1 + 0.02f},
         {door - 0.45f, 1.9f, z1 + 0.02f}, timber, {0, 0, 1});
    for (float side : {1.0f, -1.0f}) {
        const float z = side > 0.0f ? z1 + 0.02f : z0 - 0.02f;
        for (float wx = x0 + 1.1f; wx < x1 - 0.6f; wx += 1.8f) {
            if (side > 0.0f && std::fabs(wx - door) < 1.0f) continue;
            quad({wx - 0.35f, 1.0f, z}, {wx + 0.35f, 1.0f, z}, {wx + 0.35f, 1.7f, z}, {wx - 0.35f, 1.7f, z}, window, {0, 0, side});
        }
    }
}

}  // namespace

std::vector<PropModel> loadPropModels(const std::string& folder) {
    std::vector<PropModel> models;
    if (!DirectoryExists(folder.c_str())) return models;
    FilePathList files = LoadDirectoryFilesEx(folder.c_str(), ".glb", false);
    for (unsigned int f = 0; f < files.count; ++f) {
        const std::string path = files.paths[f];
        const std::vector<std::string> names = readGlbMaterialNames(path);
        Model raw = LoadModel(path.c_str());
        PropModel model;
        model.name = GetFileName(path.c_str());
        float minY = 1e9f, maxY = -1e9f;
        for (int m = 0; m < raw.meshCount; ++m) {
            // Matériau du morceau -> nature des faces.
            const int gltfIndex = raw.meshMaterial[m] - 1;
            const std::string name = (gltfIndex >= 0 && gltfIndex < static_cast<int>(names.size())) ? names[gltfIndex] : "";
            Surface surface = Surface::Stone;
            if (name == "moss") surface = Surface::Moss;
            else if (name != "stone") TraceLog(LOG_WARNING, "PROPS: [%s] unknown material '%s', treated as stone", model.name.c_str(), name.c_str());

            const Mesh& mesh = raw.meshes[m];
            const int triangles = mesh.triangleCount;
            for (int t = 0; t < triangles; ++t) {
                for (int k = 0; k < 3; ++k) {
                    const int index = mesh.indices != nullptr ? mesh.indices[t * 3 + k] : t * 3 + k;
                    const Vector3 v{mesh.vertices[index * 3], mesh.vertices[index * 3 + 1], mesh.vertices[index * 3 + 2]};
                    model.positions.push_back(v);
                    minY = std::min(minY, v.y);
                    maxY = std::max(maxY, v.y);
                }
                model.surfaces.push_back(surface);
            }
        }
        UnloadModel(raw);

        // Emprise au sol : rayon horizontal maximal des sommets proches du sol
        // (le bas du rocher, qui touche l'herbe et le joueur).
        const float lowY = minY + (maxY - minY) * 0.45f;
        float footprint = 0.0f;
        for (const Vector3& v : model.positions) {
            if (v.y <= lowY) footprint = std::max(footprint, std::sqrt(v.x * v.x + v.z * v.z));
        }
        model.footprint = footprint > 0.0f ? footprint : 1.0f;
        TraceLog(LOG_INFO, "PROPS: model [%s] %d triangles, footprint %.2f m", model.name.c_str(),
                 static_cast<int>(model.surfaces.size()), static_cast<double>(model.footprint));
        models.push_back(std::move(model));
    }
    UnloadDirectoryFiles(files);
    return models;
}

PropGeometry buildPropGeometry(const std::vector<world::Prop>& props, const std::vector<PropModel>& models,
                               Color rockTint, Color columnTint, Color mossTint) {
    PropGeometry g;
    for (const world::Prop& p : props) {
        const size_t first = g.positions.size();
        switch (p.kind) {
            case world::PropKind::Rock: addRock(g, p, rockTint); break;
            case world::PropKind::Column: addColumn(g, p, columnTint); break;
            case world::PropKind::Model:
                if (p.model >= 0 && p.model < static_cast<int>(models.size())) {
                    addModel(g, p, models[static_cast<size_t>(p.model)], rockTint, mossTint);
                }
                break;
            case world::PropKind::Building: addHouse(g, p); break;   // style « blocs de texte »
            case world::PropKind::Lamp:   // lampadaires, enceintes : glyphes (ground_builder)
            case world::PropKind::Wall:
            case world::PropKind::Grave:
            case world::PropKind::Tree:   // arbres, bois mort : glyphes (ground_builder)
            case world::PropKind::Stump:
            case world::PropKind::Log: break;
        }
        // Formes construites au niveau 0 : posées à la hauteur du terrain.
        for (size_t i = first; i < g.positions.size(); ++i) g.positions[i].y += p.y;
    }
    return g;
}

Mesh uploadPropMesh(const PropGeometry& geometry) {
    Mesh mesh{};
    const int count = static_cast<int>(geometry.positions.size());
    if (count == 0) return mesh;
    mesh.vertexCount = count;
    mesh.triangleCount = count / 3;
    // Mémoire allouée par raylib (MemAlloc) : libérée par UnloadMesh.
    mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(count * 3 * sizeof(float))));
    mesh.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(count * 3 * sizeof(float))));
    mesh.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(count * 4)));
    std::memcpy(mesh.vertices, geometry.positions.data(), static_cast<size_t>(count) * 3 * sizeof(float));
    std::memcpy(mesh.normals, geometry.normals.data(), static_cast<size_t>(count) * 3 * sizeof(float));
    std::memcpy(mesh.colors, geometry.colors.data(), static_cast<size_t>(count) * 4);
    UploadMesh(&mesh, false);
    return mesh;
}

}  // namespace render
