#pragma once

#include "game/ActionCatalog.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

// What starts a rule: the `[keyword <args>]` header of a .rules block. Same idea as the
// ActionCatalog: parser, writer, validation, matching and wildcard order read this table, so a new
// trigger is one enumerator, one entry and whoever fires it (Game).
enum class InteractionTriggerKind : std::uint8_t {
    interact,
    useItem,
    look,
};

struct TriggerDescriptor {
    InteractionTriggerKind kind;
    std::string_view keyword;
    std::string_view description;
    // Header arguments in file order: objectId and itemId, each at most once. Any of them may be
    // `*` in a rule, and a later argument weighs more in InteractionTrigger::wildcardLevel.
    ArgSignature args;
    // The player walks up to the object first; otherwise the rule runs from where they stand.
    bool walksToObject;
};

inline constexpr std::size_t kMaxTriggerArguments = 2;

[[nodiscard]] std::span<const TriggerDescriptor> triggerCatalog();
[[nodiscard]] const TriggerDescriptor& triggerDescriptor(InteractionTriggerKind kind) noexcept;
[[nodiscard]] const TriggerDescriptor* findTrigger(std::string_view keyword);

// "[use_item <item> <objeto>]", from the signature.
[[nodiscard]] std::string triggerUsage(const TriggerDescriptor& trigger);
// Every usage, for the error of a file that does not start with one: "[a] ou [b]".
[[nodiscard]] std::string triggerUsages();
// "item" or "objeto", for the messages about one argument.
[[nodiscard]] std::string_view triggerArgumentName(ArgType type);
