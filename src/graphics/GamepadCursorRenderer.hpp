#pragma once

#include "graphics/UiPainter.hpp"

class InputSystem;

// The gamepad's virtual cursor: drawn only while the gamepad is the active device.
class GamepadCursorRenderer final : public UiPainter {
public:
    // The input system is not owned and must outlive the painter.
    explicit GamepadCursorRenderer(const InputSystem& input) : input_(input) {}
    void draw(const UiFrame& frame) const override;

private:
    const InputSystem& input_;
};
