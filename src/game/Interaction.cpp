#include "game/Interaction.hpp"

#include "game/Identifier.hpp"
#include "game/Navigation.hpp"
#include "game/Room.hpp"
#include "game/SessionState.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {
constexpr float kMaxInteractionReachPixels = static_cast<float>(Navigation::cellSize) * 3.0F;

SDL_FRect paddedObstacleRect(const Room& room, const SceneObject& object) {
    const SDL_FRect base = effectiveCollisionFootprint(object);
    return {base.x - room.collisionPaddingX,
            base.y - room.collisionPaddingY,
            base.w + room.collisionPaddingX * 2.0F,
            base.h + room.collisionPaddingY * 2.0F};
}

float distanceToRect(const SDL_FPoint point, const SDL_FRect& rect) {
    const float dx = std::max({rect.x - point.x, 0.0F, point.x - (rect.x + rect.w)});
    const float dy = std::max({rect.y - point.y, 0.0F, point.y - (rect.y + rect.h)});
    return std::hypot(dx, dy);
}
} // namespace

InteractionTrigger InteractionTrigger::interact(std::string objectId) {
    return {InteractionTriggerKind::interact, std::move(objectId), {}};
}

InteractionTrigger InteractionTrigger::useItem(std::string itemId, std::string objectId) {
    return {InteractionTriggerKind::useItem, std::move(objectId), std::move(itemId)};
}

InteractionTrigger InteractionTrigger::look(std::string objectId) {
    return {InteractionTriggerKind::look, std::move(objectId), {}};
}

bool InteractionTrigger::matches(const InteractionTrigger& event) const noexcept {
    if (kind != event.kind) return false;
    return std::ranges::all_of(descriptor().args.view(), [&](const ArgType type) {
        return argument(type) == wildcard || argument(type) == event.argument(type);
    });
}

int InteractionTrigger::wildcardLevel() const noexcept {
    // One bit per argument, the first one the lightest: `use_item * obj` = 1, `item *` = 2.
    int level = 0;
    int weight = 1;
    for (const ArgType type : descriptor().args.view()) {
        if (argument(type) == wildcard) level += weight;
        weight *= 2;
    }
    return level;
}

std::string InteractionTrigger::validationError(const Room* room) const {
    const TriggerDescriptor& entry = descriptor();
    for (const ArgType type : {ArgType::objectId, ArgType::itemId}) {
        const std::string& value = argument(type);
        const std::string name(triggerArgumentName(type));
        if (!entry.args.contains(type)) {
            if (value.empty()) continue;
            return "Gatilho " + std::string(entry.keyword) + " nao aceita " + name;
        }
        if (value != wildcard && !validIdentifier(value)) {
            return "Identificador de " + name + " invalido no gatilho";
        }
    }
    if (room && entry.args.contains(ArgType::objectId) && objectId != wildcard
        && !room->findObject(objectId)) {
        return "Objeto desconhecido na sala: " + objectId;
    }
    return {};
}

InteractionCondition InteractionCondition::make(const std::string_view keyword,
                                                std::vector<std::string> args) {
    const ConditionDescriptor* condition = findCondition(keyword);
    if (!condition) {
        throw std::invalid_argument("Condicao desconhecida: " + std::string(keyword));
    }
    return {condition, std::move(args)};
}

bool InteractionCondition::evaluate(const SessionState& session, const Room& room) const {
    return condition && condition->evaluate(args, session, room);
}

std::string InteractionCondition::validationError(const Room* room) const {
    if (!condition) return "Condicao sem tipo";
    return argumentsError(condition->keyword, condition->args, args, room);
}

InteractionEffect InteractionEffect::make(const std::string_view keyword,
                                          std::vector<std::string> args) {
    const EffectDescriptor* effect = findEffect(keyword);
    if (!effect) {
        throw std::invalid_argument("Efeito desconhecido: " + std::string(keyword));
    }
    return {effect, std::move(args)};
}

std::string InteractionEffect::validationError(const Room* room) const {
    if (!effect) return "Efeito sem tipo";
    return effectArgumentsError(*effect, args, room);
}

std::string InteractionRule::validationError(const Room* room) const {
    if (std::string error = trigger.validationError(room); !error.empty()) return error;
    for (const InteractionCondition& condition : conditions) {
        if (std::string error = condition.validationError(room); !error.empty()) return error;
    }
    if (effects.empty()) {
        return "Regra sem efeitos";
    }
    for (const InteractionEffect& effect : effects) {
        if (std::string error = effect.validationError(room); !error.empty()) return error;
    }
    return {};
}

bool RoomInteractions::hasRulesForObject(const std::string_view objectId) const {
    return std::any_of(rules.begin(), rules.end(), [&](const InteractionRule& rule) {
        return rule.trigger.objectId == objectId
               || rule.trigger.objectId == InteractionTrigger::wildcard;
    });
}

const InteractionRule* RoomInteractions::findMatchingRule(const InteractionTrigger& trigger,
                                                          const SessionState& session,
                                                          const Room& room) const {
    // The most specific level wins regardless of file order; within a level, the first rule
    // whose conditions hold. A specific rule whose conditions fail falls through to wildcards.
    for (int level = 0; level <= InteractionTrigger::maxWildcardLevel; ++level) {
        for (const InteractionRule& rule : rules) {
            if (rule.trigger.wildcardLevel() != level || !rule.trigger.matches(trigger)) {
                continue;
            }
            const bool allConditionsMet = std::all_of(rule.conditions.begin(),
                                                      rule.conditions.end(),
                                                      [&](const InteractionCondition& condition) {
                                                          return condition.evaluate(session, room);
                                                      });
            if (allConditionsMet) {
                return &rule;
            }
        }
    }
    return nullptr;
}

std::string RoomInteractions::validationError(const Room* room) const {
    for (const InteractionRule& rule : rules) {
        if (const std::string error = rule.validationError(room); !error.empty()) {
            return error;
        }
    }
    return {};
}

SDL_FRect effectiveCollisionFootprint(const SceneObject& object) {
    if (object.collisionFootprint.w > 0.0F && object.collisionFootprint.h > 0.0F) {
        return object.worldCollisionFootprint();
    }
    return object.bounds;
}

const SceneObject* pickInteractiveObject(const Room& room,
                                         const SessionState& session,
                                         const RoomInteractions& interactions,
                                         const SDL_FPoint worldPoint) {
    const SceneObject* best = nullptr;
    float bestDepth = -std::numeric_limits<float>::infinity();
    for (const SceneObject& object : room.scenery) {
        if (!session.isObjectVisible(room.id, object)) continue;
        if (!interactions.hasRulesForObject(object.id)) continue;
        if (!SDL_PointInRectFloat(&worldPoint, &object.bounds)) continue;
        // SceneRenderer uses std::stable_sort by ascending depth(); later equal-depth
        // entries draw on top, so >= picks in exact inverse visual order.
        if (const float depth = object.depth(); depth >= bestDepth) {
            bestDepth = depth;
            best = &object;
        }
    }
    return best;
}

SDL_FPoint interactionApproachPoint(const Room& room,
                                    const SceneObject& object,
                                    const SessionState& session) {
    if (session.isObjectSolid(room.id, object)) {
        const SDL_FRect base = effectiveCollisionFootprint(object);
        return room.clampDestination({base.x + base.w * 0.5F, base.y + base.h});
    }
    // Non-solid: where the object stands for depth (D5); without baseline, the foot of bounds.
    return room.clampDestination({object.bounds.x + object.bounds.w * 0.5F, object.depth()});
}

bool isWithinInteractionReach(const Room& room,
                              const SceneObject& object,
                              const SessionState& session,
                              const SDL_FPoint feet) {
    const SDL_FPoint desired = interactionApproachPoint(room, object, session);
    if (std::hypot(feet.x - desired.x, feet.y - desired.y) <= kMaxInteractionReachPixels) {
        return true;
    }
    if (session.isObjectSolid(room.id, object)) {
        return distanceToRect(feet, paddedObstacleRect(room, object)) <= kMaxInteractionReachPixels;
    }
    // Support decorative pickups placed on top of a solid surface (e.g. a key on a table).
    for (const SceneObject& other : room.scenery) {
        if (!session.isObjectSolid(room.id, other)) continue;
        const SDL_FRect padded = paddedObstacleRect(room, other);
        if (SDL_PointInRectFloat(&desired, &padded)
            && distanceToRect(feet, padded) <= kMaxInteractionReachPixels) {
            return true;
        }
    }
    return false;
}
