cmake_minimum_required(VERSION 3.25)

project(GlyphEngine VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Runtime C++ lié dans l'exécutable (/MT) : Evernight.exe se lance sur un PC
# sans le « Visual C++ Redistributable ». Avant raylib : même runtime partout.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(WIN32)
    enable_language(RC)   # icône et version de l'exécutable (src/evernight.rc)
endif()

# ---------------------------------------------------------------------------
# raylib, téléchargé et compilé avec le projet.
# Version figée : archive du tag 6.2 + empreinte SHA256 (le téléchargement
# échoue si l'archive change). Pour changer de version, modifier les deux.
# ---------------------------------------------------------------------------
include(FetchContent)

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(OPENGL_VERSION "3.3" CACHE STRING "" FORCE)   # shaders en GLSL 330

FetchContent_Declare(
    raylib
    URL      https://github.com/raysan5/raylib/archive/refs/tags/6.2.tar.gz
    URL_HASH SHA256=df7a13129b1bec9e73a6962efff170beba310ee6eab8f94cd000b7316b4db5ee
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SYSTEM   # en-têtes raylib traités comme externes : pas d'avertissements /W4
)
FetchContent_MakeAvailable(raylib)

# SDF des polices plus étalé que par défaut (±8 px au lieu de ±2) : il reste
# exploitable dans les mipmaps, quand un glyphe est petit à l'écran.
# FONT_SDF_PIXEL_DIST_SCALE doit rester égal à GlyphAtlas::kSdfScale.
target_compile_definitions(raylib PRIVATE
    FONT_SDF_CHAR_PADDING=8
    FONT_SDF_PIXEL_DIST_SCALE=16.0f
)

# ---------------------------------------------------------------------------
# Exécutable du jeu
# ---------------------------------------------------------------------------
add_executable(glyphs
    src/main.cpp
    src/core/app.cpp
    src/core/audio.cpp
    src/core/controls.cpp
    src/core/dialogue.cpp
    src/core/game_menu.cpp
    src/core/hud.cpp
    src/core/ini_file.cpp
    src/core/input.cpp
    src/core/inventory.cpp
    src/core/inventory_screen.cpp
    src/core/trade_screen.cpp
    src/core/paths.cpp
    src/core/save_game.cpp
    src/core/settings.cpp
    src/world/boats.cpp
    src/world/enemies.cpp
    src/world/exploration.cpp
    src/world/horses.cpp
    src/world/merchants.cpp
    src/world/pickups.cpp
    src/world/villagers.cpp
    src/world/island.cpp
    src/world/player.cpp
    src/world/places.cpp
    src/world/prop_grid.cpp
    src/world/rivers.cpp
    src/world/roads.cpp
    src/world/weather.cpp
    src/world/props.cpp
    src/render/animal_model.cpp
    src/render/ascii_pass.cpp
    src/render/atmosphere.cpp
    src/render/boat_renderer.cpp
    src/render/character_model.cpp
    src/render/camera_rig.cpp
    src/render/glb_materials.cpp
    src/render/glyph_atlas.cpp
    src/render/glyph_batch.cpp
    src/render/glyph_renderer.cpp
    src/render/ground_builder.cpp
    src/render/ground_chunks.cpp
    src/render/lighting.cpp
    src/render/light_map.cpp
    src/render/world_map.cpp
    src/render/materials.cpp
    src/render/shadow_map.cpp
    src/render/terrain_map.cpp
    src/render/view2d.cpp
    src/render/pickup_renderer.cpp
    src/render/prop_mesh.cpp
    src/render/shader_loader.cpp
    src/render/stone_renderer.cpp
    src/render/water_surface.cpp
)
if(WIN32)
    target_sources(glyphs PRIVATE src/evernight.rc)
endif()
# Le jeu s'appelle Evernight : build/<preset>/Evernight.exe (cible CMake : glyphs).
set_target_properties(glyphs PROPERTIES OUTPUT_NAME Evernight)

# Dossier du dépôt : en développement, le jeu y lit directement les fichiers
# de réglages (assets/data/...) pour qu'on puisse les modifier sans recompiler.
target_compile_definitions(glyphs PRIVATE GLYPHS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

target_include_directories(glyphs PRIVATE src)
target_link_libraries(glyphs PRIVATE raylib)

if(MSVC)
    # /utf-8 : sources et chaînes en UTF-8 ; /permissive- : C++ standard strict
    target_compile_options(glyphs PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(glyphs PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Shaders et assets copiés à côté de l'exécutable après chaque compilation,
# pour que le jeu les trouve quel que soit le dossier de lancement.
add_custom_command(TARGET glyphs POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            ${CMAKE_SOURCE_DIR}/shaders $<TARGET_FILE_DIR:glyphs>/shaders
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            ${CMAKE_SOURCE_DIR}/assets  $<TARGET_FILE_DIR:glyphs>/assets
    VERBATIM
)
# Shaders : aussi recopiés quand seul un shader a changé (la copie ci-dessus
# n'a lieu que si l'exécutable est refait).
add_custom_target(copy_shaders ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            ${CMAKE_SOURCE_DIR}/shaders $<TARGET_FILE_DIR:glyphs>/shaders
    VERBATIM
)
add_dependencies(copy_shaders glyphs)
