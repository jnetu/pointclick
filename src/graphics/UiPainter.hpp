#pragma once

#include <cstdint>

struct SDL_Renderer;
class Game;
class TextRenderer;

// Where a gameplay UI goes in the frame, back to front. Speech is part of the scene (below all of
// them); the tools' RenderOverlay come between `menu` and `cursor`.
enum class UiLayer : std::uint8_t {
    hud,    // never modal: labels and hints
    menu,   // panels that take the input: dialogue choices, inventory, pause
    cursor, // over everything, the tools included
};

// What a painter gets each frame. A new resource is a field here, not a parameter everywhere.
struct UiFrame {
    SDL_Renderer* renderer;
    TextRenderer& text;
    const Game& game;
    float interpolation;
};

// Draws one gameplay UI in viewport space. Read only: layout, hit-test and decisions belong to
// ui/ (ViewportUiConsumer). Registered once with Renderer::addUi; it decides by itself whether
// there is anything to draw in this frame.
class UiPainter {
public:
    virtual ~UiPainter() = default;
    virtual void draw(const UiFrame& frame) const = 0;
};
