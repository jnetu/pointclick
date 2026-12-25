#pragma once

#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_rect.h>
#include <optional>
#include <string>
#include "game/Animation.hpp"

enum class SceneObjectType { decoration, solid };

struct SceneObject {
    SDL_FRect bounds;
    SDL_Color color;
    SceneObjectType type = SceneObjectType::decoration;
    // Local to bounds. Only the object's base needs to block the player's feet.
    SDL_FRect collisionFootprint{};
    std::string id;
    // Empty means the colored placeholder. Gameplay selects an animation by name.
    AnimationSet animations;
    std::string initialAnimation = "idle";
    // Local to the top of bounds (D4): where the object meets the floor for depth. Unset = bounds.h.
    // The `{}` keeps Clang's -Wmissing-field-initializers quiet for aggregates that stop before it.
    std::optional<float> baseline{};
    // [hotspot <id>] (D2): an invisible clickable area over painted art, sharing the objects' IDs.
    // It has no clips (Room::validationIssue) and is never drawn; the rest works as in any object.
    bool hotspot = false;
    // How the object starts (`visible = 0`: hidden until show_object). A definition only: what
    // the scripts changed is SessionState's override, so ask SessionState::isObjectVisible.
    bool visible = true;

    [[nodiscard]] float depth() const { return bounds.y + baseline.value_or(bounds.h); }
    [[nodiscard]] SDL_FRect worldCollisionFootprint() const {
        return {bounds.x + collisionFootprint.x, bounds.y + collisionFootprint.y,
                collisionFootprint.w, collisionFootprint.h};
    }
};
