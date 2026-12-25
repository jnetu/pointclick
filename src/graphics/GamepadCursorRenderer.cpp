#include "graphics/GamepadCursorRenderer.hpp"

#include "input/InputSystem.hpp"

#include <SDL3/SDL.h>

void GamepadCursorRenderer::draw(const UiFrame& frame) const {
    if (input_.activeDevice() != InputDevice::gamepad) return;
    SDL_Renderer* renderer = frame.renderer;
    const SDL_FPoint cursor = input_.cursorViewport();
    SDL_SetRenderDrawColor(renderer, 12, 18, 28, 220);
    const SDL_FRect centerBox{cursor.x - 2.0F, cursor.y - 2.0F, 5.0F, 5.0F};
    SDL_RenderFillRect(renderer, &centerBox);
    SDL_SetRenderDrawColor(renderer, 255, 240, 168, 255);
    SDL_RenderLine(renderer, cursor.x - 10.0F, cursor.y, cursor.x - 3.0F, cursor.y);
    SDL_RenderLine(renderer, cursor.x + 3.0F, cursor.y, cursor.x + 10.0F, cursor.y);
    SDL_RenderLine(renderer, cursor.x, cursor.y - 10.0F, cursor.x, cursor.y - 3.0F);
    SDL_RenderLine(renderer, cursor.x, cursor.y + 3.0F, cursor.x, cursor.y + 10.0F);
}
