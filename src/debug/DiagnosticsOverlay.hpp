#pragma once

#include <SDL3/SDL_rect.h>

struct SDL_Renderer;
class Scene;

// Technical readout (feet, route, camera, viewport, clip). Tools only: DebugOverlay draws it
// while the editor is active, so a build without tools never shows it.
namespace DiagnosticsOverlay {
// Where the readout sits in the viewport: other debug labels keep out of it (DebugOverlay).
inline constexpr SDL_FRect kPanelRect{12.0F, 12.0F, 444.0F, 224.0F};
void draw(SDL_Renderer* renderer, const Scene& scene, float interpolation);
}
