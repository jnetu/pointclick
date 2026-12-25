#pragma once

#include "graphics/UiPainter.hpp"

class DialogueMenu;

// Draws the open dialogue choices in viewport space, using DialogueMenu's layout. Read only.
class DialogueMenuRenderer final : public UiPainter {
public:
    // The menu is not owned and must outlive the painter.
    explicit DialogueMenuRenderer(const DialogueMenu& menu) : menu_(menu) {}
    void draw(const UiFrame& frame) const override;

private:
    const DialogueMenu& menu_;
};
