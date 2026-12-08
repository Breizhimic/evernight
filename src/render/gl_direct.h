#pragma once

// Quelques fonctions OpenGL 1.x appelées directement, car rlgl ne les expose
// pas. Sous Windows, opengl32.dll les exporte : pas besoin de chargeur.
// On les déclare à la main pour éviter <windows.h>, dont les noms (DrawText,
// CloseWindow...) entrent en conflit avec raylib.

#ifdef _WIN32
extern "C" {
__declspec(dllimport) const unsigned char* __stdcall glGetString(unsigned int name);
__declspec(dllimport) void __stdcall glEnable(unsigned int cap);
__declspec(dllimport) void __stdcall glDisable(unsigned int cap);
}
#else
#include <GL/gl.h>
#endif

namespace render::gl {
constexpr unsigned int kRenderer = 0x1F01;               // GL_RENDERER
constexpr unsigned int kSampleAlphaToCoverage = 0x809E;  // GL_SAMPLE_ALPHA_TO_COVERAGE
constexpr unsigned int kSampleAlphaToOne = 0x809F;       // GL_SAMPLE_ALPHA_TO_ONE
}  // namespace render::gl
