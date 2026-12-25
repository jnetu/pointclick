#include "game/TriggerCatalog.hpp"

#include <algorithm>
#include <iterator>

namespace {
constexpr TriggerDescriptor kTriggers[]{
    {InteractionTriggerKind::interact, "interact", "Clique no objeto", {ArgType::objectId}, true},
    {InteractionTriggerKind::useItem,
     "use_item",
     "Usa um item do inventario no objeto",
     {ArgType::itemId, ArgType::objectId},
     true},
    {InteractionTriggerKind::look, "look", "Olha o objeto de longe", {ArgType::objectId}, false},
};

// InteractionTrigger has one field per argument type, and triggerDescriptor indexes by kind.
constexpr bool wellFormed() {
    for (std::size_t i = 0; i < std::size(kTriggers); ++i) {
        const TriggerDescriptor& trigger = kTriggers[i];
        const auto types = trigger.args.view();
        if (static_cast<std::size_t>(trigger.kind) != i) return false;
        if (types.size() > kMaxTriggerArguments || trigger.args.required != types.size()) {
            return false;
        }
        for (std::size_t j = 0; j < types.size(); ++j) {
            if (types[j] != ArgType::objectId && types[j] != ArgType::itemId) return false;
            if (j > 0 && types[j] == types[j - 1]) return false;
        }
    }
    return true;
}
static_assert(wellFormed());
} // namespace

std::span<const TriggerDescriptor> triggerCatalog() {
    return kTriggers;
}

const TriggerDescriptor& triggerDescriptor(const InteractionTriggerKind kind) noexcept {
    return kTriggers[static_cast<std::size_t>(kind)];
}

const TriggerDescriptor* findTrigger(const std::string_view keyword) {
    const auto found = std::ranges::find(kTriggers, keyword, &TriggerDescriptor::keyword);
    return found == std::end(kTriggers) ? nullptr : found;
}

std::string triggerUsage(const TriggerDescriptor& trigger) {
    std::string usage = "[" + std::string(trigger.keyword);
    for (const ArgType type : trigger.args.view()) {
        usage += ' ';
        usage += argPlaceholder(type);
    }
    return usage + ']';
}

std::string triggerUsages() {
    std::string usages;
    for (std::size_t i = 0; i < std::size(kTriggers); ++i) {
        if (i > 0) usages += i + 1 == std::size(kTriggers) ? " ou " : ", ";
        usages += triggerUsage(kTriggers[i]);
    }
    return usages;
}

std::string_view triggerArgumentName(const ArgType type) {
    const std::string_view placeholder = argPlaceholder(type); // "<item>"
    return placeholder.substr(1, placeholder.size() - 2);
}
