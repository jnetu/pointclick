#pragma once

#include <SDL3/SDL_rect.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

struct Room;
struct RoomParameter;

// One adjustable row of the panel, also the target of `set <key> <value>`: every RoomParameters
// entry, then the parallax of each [layer] of the room in play, in file order
// (layer.<id>.scroll_x and layer.<id>.scroll_y). The layer keys exist only in the tools: they
// edit RoomLayer::scrollFactor, which the .room file keeps as `scroll_factor = x, y`.
struct EditorParameter {
    std::string key;
    std::string_view description;
    float minimum = 0.0F;
    float maximum = 0.0F;
    float step = 0.0F;
    float value = 0.0F; // in the room it was listed from
    // The catalog entry behind the row, or null for a layer's factor (layer + axis).
    const RoomParameter* roomParameter = nullptr;
    std::size_t layer = 0;
    float SDL_FPoint::* axis = &SDL_FPoint::x;

    // `room` must have the layers of the room the row was listed from.
    void write(Room& room, float newValue) const;
    // One step up (+1) or down (-1), without the binary noise repeated float steps gather
    // (0.35000002): `save` writes the shortest text that reads back the same.
    [[nodiscard]] float stepped(int direction) const;
};

// Never empty: the RoomParameters rows are always there.
[[nodiscard]] std::vector<EditorParameter> editorParameters(const Room& room);
