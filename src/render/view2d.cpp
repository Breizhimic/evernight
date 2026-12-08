#include "render/view2d.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>

namespace render {

namespace {
// Profondeur : de 1 à 200 m « devant » un plan placé 100 m au sud du centre.
constexpr float kDepthOffset = 100.0f;
constexpr float kNear = 1.0f;
constexpr float kFar = 200.0f;
}  // namespace

void View2D::set(Vector3 center, float viewHeight, int screenWidth, int screenHeight) {
    center_ = center;
    viewHeight_ = std::max(viewHeight, 0.5f);
    width_ = std::max(screenWidth, 1);
    height_ = std::max(screenHeight, 1);
    ppm_ = static_cast<float>(height_) / viewHeight_;
}

Matrix View2D::viewMatrix(bool mirrored, float depthBias) const {
    // Monde -> repère de la vue :
    //   x' = x - cx                       (est vers la droite)
    //   y' = k (y - cy) - (z - cz)        (nord et hauteur vers le haut)
    //   z' = (z - cz) - 100               (plus au sud = plus près)
    // Reflet : y remplacé par 2 mirrorLevel - y (symétrique sous le plan de
    // l'eau : le point descend d'autant qu'il dépasse de la surface).
    // raylib range ses matrices par colonnes : m0 m4 m8 m12 = 1re ligne.
    const float k = heightScale;
    Matrix m{};
    m.m0 = 1.0f;  m.m4 = 0.0f;  m.m8 = 0.0f;   m.m12 = -center_.x;
    m.m1 = 0.0f;  m.m5 = mirrored ? -k : k;    m.m9 = -1.0f;
    m.m13 = -k * center_.y + center_.z + (mirrored ? 2.0f * k * mirrorLevel : 0.0f);
    m.m2 = 0.0f;  m.m6 = 0.0f;  m.m10 = 1.0f;  m.m14 = -center_.z - kDepthOffset - depthBias;
    m.m3 = 0.0f;  m.m7 = 0.0f;  m.m11 = 0.0f;  m.m15 = 1.0f;
    return m;
}

Matrix View2D::projectionMatrix() const {
    const double halfH = 0.5 * viewHeight_;
    const double halfW = halfH * static_cast<double>(width_) / static_cast<double>(height_);
    return MatrixOrtho(-halfW, halfW, -halfH, halfH, kNear, kFar);
}

void View2D::begin(bool mirrored, float depthBias) const {
    rlDrawRenderBatchActive();
    rlMatrixMode(RL_PROJECTION);
    rlPushMatrix();
    rlLoadIdentity();
    rlMultMatrixf(MatrixToFloat(projectionMatrix()));
    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
    rlMultMatrixf(MatrixToFloat(viewMatrix(mirrored, depthBias)));
    rlEnableDepthTest();
    rlSetCullFace(mirrored ? RL_CULL_FACE_FRONT : RL_CULL_FACE_BACK);
}

void View2D::end() const {
    rlDrawRenderBatchActive();
    rlMatrixMode(RL_PROJECTION);
    rlPopMatrix();
    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
    rlDisableDepthTest();
    rlSetCullFace(RL_CULL_FACE_BACK);
}

Vector2 View2D::toScreen(Vector3 p) const {
    const float x = p.x - center_.x;
    const float up = heightScale * (p.y - center_.y) - (p.z - center_.z);
    return Vector2{0.5f * static_cast<float>(width_) + x * ppm_, 0.5f * static_cast<float>(height_) - up * ppm_};
}

float View2D::depthOf(Vector3 p) const {
    // Même calcul que la matrice : profondeur = -z' entre kNear et kFar,
    // ramenée à 0..1 (projection orthographique : linéaire).
    const float distance = kDepthOffset - (p.z - center_.z);
    return std::clamp((distance - kNear) / (kFar - kNear), 0.0f, 1.0f);
}

Camera3D View2D::cullCamera(float lodDistance) const {
    Camera3D c{};
    c.target = Vector3{center_.x, 0.0f, center_.z};
    c.position = Vector3{center_.x, lodDistance, center_.z};
    c.up = Vector3{0.0f, 0.0f, -1.0f};   // nord en haut de l'écran
    c.fovy = viewHeight_;
    c.projection = CAMERA_ORTHOGRAPHIC;
    return c;
}

Camera3D View2D::billboardCamera() const {
    Camera3D c{};
    c.target = center_;
    c.position = Vector3{center_.x, center_.y, center_.z + 20.0f};
    c.up = Vector3{0.0f, 1.0f, 0.0f};
    c.fovy = viewHeight_;
    c.projection = CAMERA_ORTHOGRAPHIC;
    return c;
}

}  // namespace render
