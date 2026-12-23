#pragma once

#include "render/ground_builder.h"

#include <raylib.h>

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

namespace render {

class GlyphAtlas;
class GlyphRenderer;
class StoneRenderer;

// Sol découpé en zones carrées de 16 m, générées à la demande.
//  - Génération : des fils de calcul (threads) fabriquent les glyphes d'une
//    zone en arrière-plan ; le fil principal ne fait que l'envoi au GPU
//    (OpenGL n'accepte que lui). Le jeu ne se fige pas en marchant.
//  - Niveau de détail (LOD) selon la distance à la caméra : complet (0),
//    4 fois moins de glyphes (1), 16 fois moins (2). Au-delà : zone libérée.
//    Vue 2D : le même pour tout l'écran, selon le zoom.
//  - On ne dessine que les zones devant la caméra et pas trop loin.
// Le coût d'une image ne dépend donc plus de la taille de la carte.
class GroundChunks {
public:
    static constexpr float kChunkSize = 16.0f;   // m

    struct Settings {
        float lod0Distance = 40.0f;   // m (caméra -> centre de la zone) ; brins jusqu'à 42 m
        float lod1Distance = 70.0f;
        float maxDistance = 110.0f;   // au-delà : rien (le brouillard cache)
        float reflectionDistance = 40.0f;   // brins rendus dans le reflet de l'eau
        // Vue 2D : un point à la hauteur y s'affiche heightScale x (y - viewCenterY)
        // plus haut que le centre de l'écran (0 = vue 3D). Réglés à chaque image.
        float heightScale = 0.0f;
        float viewCenterY = 0.0f;
    };

    GroundChunks();
    ~GroundChunks();
    GroundChunks(const GroundChunks&) = delete;
    GroundChunks& operator=(const GroundChunks&) = delete;

    // Nouvelle île ou nouveaux réglages : oublie toutes les zones.
    void reset(std::shared_ptr<const GroundContext> context);
    // Choisit les zones et leurs niveaux, lance les générations, envoie au GPU
    // celles qui sont prêtes. `wait` : attend toutes les zones demandées
    // (chargement, captures reproductibles).
    void update(const Camera3D& camera, bool wait);
    void unload();   // libère les données GPU (avant de fermer la fenêtre)

    void drawFlat(const GlyphRenderer& renderer, const GlyphAtlas& atlas, const Camera3D& camera, float time) const;
    void drawUpright(const GlyphRenderer& renderer, const GlyphAtlas& atlas, const Camera3D& camera, float time,
                     bool reflection) const;
    void drawStone(const StoneRenderer& renderer, const GlyphAtlas& atlas, const Camera3D& camera, bool reflection) const;
    void drawMoss(const GlyphRenderer& renderer, const GlyphAtlas& atlas, const Camera3D& camera, float time,
                  bool reflection) const;
    // Appelle fn pour chaque maillage qui projette une ombre, dans les zones
    // visibles (ou dont l'ombre, de `cast` (x, z) au plus, entre à l'écran) :
    // pierre et cônes des arbres (ombres portées de la vue 2D).
    void forEachStone(const Camera3D& camera, Vector2 cast, const std::function<void(const Mesh&)>& fn) const;
    // Relief opaque de la couleur du fond (à dessiner avant les glyphes du
    // sol) : cache ce qui est derrière une colline, même entre les glyphes.
    void drawUnderlay(const Camera3D& camera, Color color) const;
    // Silhouettes pleines des arbres (vue 2D) : couleur des sommets ; shader
    // tree_fill (voir à travers), sinon celui par défaut.
    void drawTreeFill(const Camera3D& camera, const Shader& shader) const;
    // Arbres (glyphes). Le rendu doit avoir treeSway réglé, sans bladeFade.
    void drawTrees(const GlyphRenderer& renderer, const GlyphAtlas& atlas, const Camera3D& camera, float time,
                   bool reflection) const;

    int chunkCount() const { return static_cast<int>(chunks_.size()); }
    int glyphCount() const;
    int pendingCount() const;
    int lodCount(int lod) const;
    int mossCount() const;

    Settings settings;

private:
    struct Chunk {
        int lod = -1;            // niveau affiché (-1 = rien encore)
        int requestedLod = -1;   // niveau en cours de génération
        GlyphBatch flat;
        GlyphBatch upright;
        GlyphBatch moss;
        GlyphBatch trees;
        Mesh stone{};            // pierre des objets de la zone (vide : vertexCount = 0)
        Mesh treeShadow{};       // cônes des arbres : ne servent qu'aux ombres portées
        Mesh underlay{};         // relief opaque, couleur du fond
        Mesh cliff{};            // falaises (pierre, sans ombre portée propre)
        Mesh treeFill{};         // silhouettes pleines des arbres (vue 2D)
        float minY = 0.0f, maxY = 10.0f;   // hauteurs du sol et de ce qui s'y dresse (m)
        float reach = 0.75f * kChunkSize;  // m : de son milieu au bout de ce qu'elle dessine (un pont dépasse)
        void release();
    };
    struct Job {
        int cx, cz, lod;
        std::uint32_t generation;
        float priority;   // distance : les plus proches d'abord
        std::shared_ptr<const GroundContext> context;
    };
    struct Result {
        int cx, cz, lod;
        std::uint32_t generation;
        GroundGlyphs glyphs;
    };

    static std::uint64_t key(int cx, int cz) {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(cx)) << 32) | static_cast<std::uint32_t>(cz);
    }
    int desiredLod(float distance, int currentLod) const;
    // cast : jusqu'où (x, z, m) va l'ombre de ce qu'elle porte, si elle compte (vue 2D).
    bool visible(int cx, int cz, const Camera3D& camera, float maxDistance, const Chunk& chunk, Vector2 cast = {}) const;
    // Zones à dessiner : à l'écran (reflet de l'eau : les proches seulement).
    template <class F>
    void forEachVisible(const Camera3D& camera, bool reflection, F&& fn, Vector2 cast = {}) const;
    void workerLoop();
    void applyResults(size_t glyphBudget);   // envoie les zones prêtes, jusqu'à ce nombre de glyphes

    std::shared_ptr<const GroundContext> context_;
    std::uint32_t generation_ = 0;
    std::unordered_map<std::uint64_t, Chunk> chunks_;

    std::vector<std::thread> workers_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;       // nouveau travail ou arrêt
    std::condition_variable resultReady_;
    std::deque<Job> jobs_;
    std::vector<Result> results_;
    int busy_ = 0;                       // fils en train de générer
    bool stop_ = false;
};

}  // namespace render
