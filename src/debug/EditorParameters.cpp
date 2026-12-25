#include "debug/EditorParameters.hpp"

#include "game/Room.hpp"
#include "game/RoomParameters.hpp"

#include <cmath>

void EditorParameter::write(Room& room, const float newValue) const {
    if (roomParameter) {
        roomParameter->write(room, newValue);
    } else {
        room.layers[layer].scrollFactor.*axis = newValue;
    }
}

float EditorParameter::stepped(const int direction) const {
    const double next = static_cast<double>(value) + static_cast<double>(step) * direction;
    return static_cast<float>(std::round(next * 1000.0) / 1000.0);
}

std::vector<EditorParameter> editorParameters(const Room& room) {
    std::vector<EditorParameter> rows;
    rows.reserve(roomParameters().size() + room.layers.size() * 2);
    for (const RoomParameter& parameter : roomParameters()) {
        rows.push_back({std::string(parameter.key), parameter.description, parameter.minimum,
                        parameter.maximum, parameter.step, parameter.read(room), &parameter});
    }
    for (std::size_t index = 0; index < room.layers.size(); ++index) {
        const RoomLayer& layer = room.layers[index];
        const auto add = [&](const std::string_view suffix, const std::string_view description,
                             float SDL_FPoint::* axis) {
            rows.push_back({"layer." + layer.id + std::string(suffix), description, 0.0F,
                            Room::maxScrollFactor, 0.05F, layer.scrollFactor.*axis, nullptr, index,
                            axis});
        };
        add(".scroll_x", "Paralaxe horizontal (0 = parada, 1 = com a sala)", &SDL_FPoint::x);
        add(".scroll_y", "Paralaxe vertical (so em sala mais alta que a tela)", &SDL_FPoint::y);
    }
    return rows;
}
