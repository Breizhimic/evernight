#include "render/ground_chunks.h"

#include "render/glyph_renderer.h"
#include "render/prop_mesh.h"
#include "render/stone_renderer.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace render {

namespace {

constexpr float kLodHysteresis = 4.0f;   // m : évite d'alterner deux niveaux à la frontière

Vector3 chunkCenter(int cx, int cz) {
    const float s = GroundChunks::kChunkSize;
    return Vector3{(static_cast<float>(cx) + 0.5f) * s, 0.0f, (static_cast<float>(cz) + 0.5f) * s};
}

}  // namespace

GroundChunks::GroundChunks() {
    // Laisse un cœur au fil principal (et un au pilote graphique).
    const unsigned int cores = std::max(2U, std::thread::hardware_concurrency());
    const unsigned int count = std::clamp(cores - 2U, 1U, 6U);
    for (unsigned int i = 0; i < count; ++i) workers_.emplace_back([this] { workerLoop(); });
}

GroundChunks::~GroundChunks() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
        jobs_.clear();
    }
    wake_.notify_all();
    for (std::thread& t : workers_) t.join();
    unload();
}

void GroundChunks::reset(std::shared_ptr<const GroundContext> context) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++generation_;   // les résultats en cours de calcul seront ignorés
        jobs_.clear();
        results_.clear();
    }
    unload();
    context_ = std::move(context);
}

void GroundChunks::Chunk::release() {
    flat.unload();
    upright.unload();
    moss.unload();
    trees.unload();
    if (stone.vertexCount > 0) UnloadMesh(stone);
    stone = Mesh{};
    if (treeShadow.vertexCount > 0) UnloadMesh(treeShadow);
    treeShadow = Mesh{};
    if (underlay.vertexCount > 0) UnloadMesh(underlay);
    underlay = Mesh{};
    if (cliff.vertexCount > 0) UnloadMesh(cliff);
    cliff = Mesh{};
    if (treeFill.vertexCount > 0) UnloadMesh(treeFill);
    treeFill = Mesh{};
}

void GroundChunks::unload() {
    for (auto& [k, chunk] : chunks_) chunk.release();
    chunks_.clear();
}

int GroundChunks::desiredLod(float distance, int currentLod) const {
    // Hystérésis : on ne passe à un niveau plus grossier qu'un peu après la
    // frontière, pour ne pas basculer sans cesse en marchant le long.
    const float margin0 = currentLod == 0 ? kLodHysteresis : 0.0f;
    const float margin1 = currentLod >= 0 && currentLod <= 1 ? kLodHysteresis : 0.0f;
    const float margin2 = currentLod >= 0 ? kLodHysteresis : 0.0f;
    if (distance < settings.lod0Distance + margin0) return 0;
    if (distance < settings.lod1Distance + margin1) return 1;
    if (distance < settings.maxDistance + margin2) return 2;
    return -1;
}

bool GroundChunks::visible(int cx, int cz, const Camera3D& camera, float maxDistance, const Chunk& chunk) const {
    const Vector3 c = chunkCenter(cx, cz);
    const float radius = kChunkSize * 0.75f;   // demi-diagonale arrondie
    const Vector2 toChunk{c.x - camera.position.x, c.z - camera.position.z};
    const float d = Vector2Length(toChunk);
    if (d - radius > maxDistance) return false;
    if (camera.projection == CAMERA_ORTHOGRAPHIC && settings.heightScale > 0.0f) {
        // Vue 2D : x à droite ; vers le haut de l'écran, -z + k (y - centre).
        // La zone couvre un intervalle de hauteurs (sol, arbres) : elle est
        // visible si l'intervalle qu'elle occupe à l'écran croise l'écran.
        const float halfH = 0.5f * camera.fovy;
        const float halfW = halfH * static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(GetScreenHeight(), 1));
        if (std::fabs(c.x - camera.target.x) >= halfW + radius) return false;
        const float dz = c.z - camera.target.z;
        const float k = settings.heightScale;
        const float low = -dz + k * (chunk.minY - settings.viewCenterY);
        const float high = -dz + k * (chunk.maxY - settings.viewCenterY);
        return high > -(halfH + radius) && low < halfH + radius;
    }
    if (camera.projection == CAMERA_ORTHOGRAPHIC) {
        // Vue orthographique : l'écran montre un rectangle de monde autour
        // de la cible (fovy = sa hauteur). La zone est visible si son centre,
        // projeté sur les axes de l'écran, tombe dans ce rectangle agrandi de
        // la taille de la zone (et de la hauteur des colonnes).
        const Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
        const Vector3 up = Vector3CrossProduct(right, forward);
        const Vector3 rel = Vector3Subtract(c, camera.target);
        const float halfH = 0.5f * camera.fovy;
        const float halfW = halfH * static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(GetScreenHeight(), 1));
        return std::fabs(Vector3DotProduct(rel, right)) < halfW + radius &&
               std::fabs(Vector3DotProduct(rel, up)) < halfH + radius + 4.0f;
    }
    if (d < radius * 1.5f) return true;
    // Devant la caméra ? (angle horizontal, large : le champ de vision
    // horizontal fait ~70° ; on garde 60° de chaque côté + la taille de la zone)
    const Vector2 forward = Vector2Normalize(Vector2{camera.target.x - camera.position.x, camera.target.z - camera.position.z});
    const float cosAngle = Vector2DotProduct(Vector2Scale(toChunk, 1.0f / d), forward);
    const float angle = std::acos(std::clamp(cosAngle, -1.0f, 1.0f));
    return angle < 60.0f * DEG2RAD + std::asin(std::min(radius / d, 1.0f));
}

void GroundChunks::update(const Camera3D& camera, bool wait) {
    if (!context_) return;
    const world::Island& island = context_->island;
    // Zone utile : la carte (ou l'île de test), sans rien au-delà.
    const world::Bounds b = island.bounds();
    const float reach = settings.maxDistance + kLodHysteresis;

    // 1. Zones voulues et leur niveau.
    const int cx0 = static_cast<int>(std::floor(std::max(camera.position.x - reach, b.x0) / kChunkSize));
    const int cx1 = static_cast<int>(std::floor(std::min(camera.position.x + reach, b.x1) / kChunkSize));
    const int cz0 = static_cast<int>(std::floor(std::max(camera.position.z - reach, b.z0) / kChunkSize));
    const int cz1 = static_cast<int>(std::floor(std::min(camera.position.z + reach, b.z1) / kChunkSize));

    std::vector<Job> newJobs;
    std::unordered_map<std::uint64_t, bool> wanted;
    for (int cz = cz0; cz <= cz1; ++cz) {
        for (int cx = cx0; cx <= cx1; ++cx) {
            const Vector3 center = chunkCenter(cx, cz);
            const float distance = Vector3Distance(center, camera.position);
            const std::uint64_t k = key(cx, cz);
            const auto it = chunks_.find(k);
            const int current = it == chunks_.end() ? -1 : it->second.lod;
            const int lod = desiredLod(distance, current);
            if (lod < 0) continue;
            wanted[k] = true;
            const bool created = chunks_.find(k) == chunks_.end();
            Chunk& chunk = chunks_[k];
            if (created) {
                // Hauteurs couvertes par la zone (vue 2D) : sol en 9 points
                // (marge pour les bosses), + 9 m pour les arbres et colonnes.
                float lo = 1e9f, hi = -1e9f;
                for (int sz = 0; sz <= 2; ++sz) {
                    for (int sx = 0; sx <= 2; ++sx) {
                        const float h = island.heightAt(static_cast<float>(cx) * kChunkSize + sx * kChunkSize * 0.5f,
                                                        static_cast<float>(cz) * kChunkSize + sz * kChunkSize * 0.5f);
                        lo = std::min(lo, h);
                        hi = std::max(hi, h);
                    }
                }
                chunk.minY = lo - 3.0f;
                chunk.maxY = hi + 3.0f + 9.0f;
            }
            if (chunk.lod == lod || chunk.requestedLod == lod) continue;
            chunk.requestedLod = lod;
            newJobs.push_back(Job{cx, cz, lod, generation_, distance, context_});
        }
    }

    // 2. Zones trop loin : libérées.
    for (auto it = chunks_.begin(); it != chunks_.end();) {
        if (wanted.count(it->first) == 0) {
            it->second.release();
            it = chunks_.erase(it);
        } else {
            ++it;
        }
    }

    // 3. Nouvelles générations, les plus proches en tête de file.
    if (!newJobs.empty()) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (Job& j : newJobs) jobs_.push_back(std::move(j));
        std::sort(jobs_.begin(), jobs_.end(), [](const Job& a, const Job& b) { return a.priority < b.priority; });
    }
    wake_.notify_all();

    // 4. Envoi au GPU des zones prêtes : au plus ~120 000 glyphes par image
    //    (~5 Mo ; une zone proche en compte parfois plus de 100 000), au
    //    moins une zone, pour ne pas créer d'à-coup ; toutes si on attend.
    if (wait) {
        std::unique_lock<std::mutex> lock(mutex_);
        resultReady_.wait(lock, [this] { return jobs_.empty() && busy_ == 0; });
        lock.unlock();
        applyResults(SIZE_MAX);
    } else {
        applyResults(120000);
    }
}

void GroundChunks::applyResults(size_t glyphBudget) {
    std::vector<Result> ready;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (results_.empty()) return;
        // Les plus proches d'abord : les résultats sont arrivés dans cet ordre.
        int count = 0;
        size_t glyphs = 0;
        while (count < static_cast<int>(results_.size()) && (count == 0 || glyphs < glyphBudget)) {
            const GroundGlyphs& g = results_[static_cast<size_t>(count)].glyphs;
            glyphs += g.flat.size() + g.upright.size() + g.moss.size() + g.trees.size();
            ++count;
        }
        ready.assign(std::make_move_iterator(results_.begin()), std::make_move_iterator(results_.begin() + count));
        results_.erase(results_.begin(), results_.begin() + count);
    }
    for (Result& r : ready) {
        if (r.generation != generation_) continue;
        const auto it = chunks_.find(key(r.cx, r.cz));
        if (it == chunks_.end() || it->second.requestedLod != r.lod) continue;   // plus voulue
        Chunk& chunk = it->second;
        chunk.flat.upload(r.glyphs.flat);
        chunk.upright.upload(r.glyphs.upright);
        chunk.moss.upload(r.glyphs.moss);
        if (chunk.stone.vertexCount > 0) UnloadMesh(chunk.stone);
        chunk.stone = r.glyphs.stone.positions.empty() ? Mesh{} : uploadPropMesh(r.glyphs.stone);
        chunk.trees.upload(r.glyphs.trees);
        if (chunk.treeShadow.vertexCount > 0) UnloadMesh(chunk.treeShadow);
        chunk.treeShadow = r.glyphs.treeShadow.positions.empty() ? Mesh{} : uploadPropMesh(r.glyphs.treeShadow);
        if (chunk.underlay.vertexCount > 0) UnloadMesh(chunk.underlay);
        chunk.underlay = r.glyphs.underlay.positions.empty() ? Mesh{} : uploadPropMesh(r.glyphs.underlay);
        if (chunk.cliff.vertexCount > 0) UnloadMesh(chunk.cliff);
        chunk.cliff = r.glyphs.cliff.positions.empty() ? Mesh{} : uploadPropMesh(r.glyphs.cliff);
        if (chunk.treeFill.vertexCount > 0) UnloadMesh(chunk.treeFill);
        chunk.treeFill = r.glyphs.treeFill.positions.empty() ? Mesh{} : uploadPropMesh(r.glyphs.treeFill);
        chunk.lod = r.lod;
        chunk.requestedLod = -1;
    }
}

void GroundChunks::workerLoop() {
    for (;;) {
        Job job;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return stop_ || !jobs_.empty(); });
            if (stop_) return;
            job = std::move(jobs_.front());
            jobs_.pop_front();
            ++busy_;
        }
        Result result{job.cx, job.cz, job.lod, job.generation,
                      buildGroundChunk(*job.context, static_cast<float>(job.cx) * kChunkSize,
                                       static_cast<float>(job.cz) * kChunkSize, kChunkSize, job.lod)};
        {
            std::lock_guard<std::mutex> lock(mutex_);
            --busy_;
            if (result.generation == generation_) results_.push_back(std::move(result));
        }
        resultReady_.notify_all();
    }
}

void GroundChunks::drawFlat(const GlyphRenderer& renderer, const GlyphAtlas& atlas, const Camera3D& camera,
                            float time) const {
    for (const auto& [k, chunk] : chunks_) {
        if (chunk.flat.count() == 0) continue;
        const int cx = static_cast<int>(static_cast<std::int32_t>(k >> 32));
        const int cz = static_cast<int>(static_cast<std::int32_t>(k & 0xffffffffU));
        if (!visible(cx, cz, camera, settings.maxDistance, chunk)) continue;
        renderer.draw(chunk.flat, atlas, time);
    }
}

void GroundChunks::drawUpright(const GlyphRenderer& renderer, const GlyphAtlas& atlas, const Camera3D& camera,
                               float time, bool reflection) const {
    const float limit = reflection ? settings.reflectionDistance : settings.maxDistance;
    for (const auto& [k, chunk] : chunks_) {
        if (chunk.upright.count() == 0) continue;
        const int cx = static_cast<int>(static_cast<std::int32_t>(k >> 32));
        const int cz = static_cast<int>(static_cast<std::int32_t>(k & 0xffffffffU));
        if (!visible(cx, cz, camera, limit, chunk)) continue;
        renderer.draw(chunk.upright, atlas, time);
    }
}

void GroundChunks::drawStone(const StoneRenderer& renderer, const GlyphAtlas& atlas, const Camera3D& camera,
                             bool reflection) const {
    const float limit = reflection ? settings.reflectionDistance : settings.maxDistance;
    for (const auto& [k, chunk] : chunks_) {
        if (chunk.stone.vertexCount == 0 && chunk.cliff.vertexCount == 0) continue;
        const int cx = static_cast<int>(static_cast<std::int32_t>(k >> 32));
        const int cz = static_cast<int>(static_cast<std::int32_t>(k & 0xffffffffU));
        if (!visible(cx, cz, camera, limit, chunk)) continue;
        if (chunk.stone.vertexCount > 0) renderer.draw(chunk.stone, atlas);
        if (chunk.cliff.vertexCount > 0) renderer.draw(chunk.cliff, atlas);
    }
}

void GroundChunks::forEachStone(const Camera3D& camera, const std::function<void(const Mesh&)>& fn) const {
    for (const auto& [k, chunk] : chunks_) {
        const int cx = static_cast<int>(static_cast<std::int32_t>(k >> 32));
        const int cz = static_cast<int>(static_cast<std::int32_t>(k & 0xffffffffU));
        if (!visible(cx, cz, camera, settings.maxDistance, chunk)) continue;
        if (chunk.stone.vertexCount > 0) fn(chunk.stone);
        if (chunk.treeShadow.vertexCount > 0) fn(chunk.treeShadow);
    }
}

void GroundChunks::drawUnderlay(const Camera3D& camera, Color color) const {
    bool any = false;
    for (const auto& [k, chunk] : chunks_) any = any || chunk.underlay.vertexCount > 0;
    if (!any) return;
    // Matériau simple (shader par défaut) : couleur unie, sans lumière.
    static Material material = LoadMaterialDefault();
    material.maps[MATERIAL_MAP_DIFFUSE].color = color;
    for (const auto& [k, chunk] : chunks_) {
        if (chunk.underlay.vertexCount == 0) continue;
        const int cx = static_cast<int>(static_cast<std::int32_t>(k >> 32));
        const int cz = static_cast<int>(static_cast<std::int32_t>(k & 0xffffffffU));
        if (!visible(cx, cz, camera, settings.maxDistance, chunk)) continue;
        DrawMesh(chunk.underlay, material, MatrixIdentity());
    }
}

void GroundChunks::drawTreeFill(const Camera3D& camera, const Shader& shader) const {
    static Material material = LoadMaterialDefault();   // couleur des sommets, sans lumière
    static const Shader defaultShader = material.shader;
    material.shader = shader.id != 0 ? shader : defaultShader;
    material.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    rlDisableBackfaceCulling();   // triangles aplatis : les deux faces
    for (const auto& [k, chunk] : chunks_) {
        if (chunk.treeFill.vertexCount == 0) continue;
        const int cx = static_cast<int>(static_cast<std::int32_t>(k >> 32));
        const int cz = static_cast<int>(static_cast<std::int32_t>(k & 0xffffffffU));
        if (!visible(cx, cz, camera, settings.maxDistance, chunk)) continue;
        DrawMesh(chunk.treeFill, material, MatrixIdentity());
    }
    rlEnableBackfaceCulling();
}

void GroundChunks::drawTrees(const GlyphRenderer& renderer, const GlyphAtlas& atlas, const Camera3D& camera,
                             float time, bool reflection) const {
    const float limit = reflection ? settings.reflectionDistance : settings.maxDistance;
    for (const auto& [k, chunk] : chunks_) {
        if (chunk.trees.count() == 0) continue;
        const int cx = static_cast<int>(static_cast<std::int32_t>(k >> 32));
        const int cz = static_cast<int>(static_cast<std::int32_t>(k & 0xffffffffU));
        if (!visible(cx, cz, camera, limit, chunk)) continue;
        renderer.draw(chunk.trees, atlas, time);
    }
}

void GroundChunks::drawMoss(const GlyphRenderer& renderer, const GlyphAtlas& atlas, const Camera3D& camera,
                            float time, bool reflection) const {
    const float limit = reflection ? settings.reflectionDistance : settings.maxDistance;
    for (const auto& [k, chunk] : chunks_) {
        if (chunk.moss.count() == 0) continue;
        const int cx = static_cast<int>(static_cast<std::int32_t>(k >> 32));
        const int cz = static_cast<int>(static_cast<std::int32_t>(k & 0xffffffffU));
        if (!visible(cx, cz, camera, limit, chunk)) continue;
        renderer.draw(chunk.moss, atlas, time);
    }
}

int GroundChunks::mossCount() const {
    int total = 0;
    for (const auto& [k, chunk] : chunks_) total += chunk.moss.count();
    return total;
}

int GroundChunks::stoneTriangles() const {
    int total = 0;
    for (const auto& [k, chunk] : chunks_) total += chunk.stone.triangleCount;
    return total;
}

int GroundChunks::glyphCount() const {
    int total = 0;
    for (const auto& [k, chunk] : chunks_) total += chunk.flat.count() + chunk.upright.count() + chunk.trees.count();
    return total;
}

int GroundChunks::pendingCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<int>(jobs_.size()) + busy_ + static_cast<int>(results_.size());
}

int GroundChunks::lodCount(int lod) const {
    int n = 0;
    for (const auto& [k, chunk] : chunks_) n += chunk.lod == lod ? 1 : 0;
    return n;
}

}  // namespace render
