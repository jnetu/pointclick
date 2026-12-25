#include "debug/DebugOverlay.hpp"
#include "debug/CommandCatalog.hpp"
#include "debug/DiagnosticsOverlay.hpp"
#include "debug/EditorParameters.hpp"
#include "debug/DebugEditor.hpp"
#include "game/Game.hpp"
#include "game/World.hpp"
#include "content/TextFormat.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

std::vector<std::string> wrapPanelText(const std::string_view text, const std::size_t maxRows) {
    std::vector<std::string> rows;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t newline = text.find('\n', start);
        std::string_view line = text.substr(start, newline == std::string_view::npos
                                                           ? std::string_view::npos
                                                           : newline - start);
        do {
            std::size_t cut = std::min(line.size(), kPanelColumns);
            if (cut < line.size()) {
                const std::size_t space = line.rfind(' ', cut);
                if (space != std::string_view::npos && space > 0) cut = space;
            }
            rows.emplace_back(line.substr(0, cut));
            line.remove_prefix(cut);
            if (!line.empty() && line.front() == ' ') line.remove_prefix(1);
        } while (!line.empty());
        if (newline == std::string_view::npos) break;
        start = newline + 1;
    }
    if (rows.size() > maxRows && maxRows > 0) {
        // Something did not fit: say so on the last row instead of cutting it silently.
        rows.resize(maxRows);
        std::string& last = rows.back();
        last.resize(std::min(last.size(), kPanelColumns - 3));
        last += "...";
    }
    return rows;
}

namespace {
// The route still to walk and a cross on its destination.
void drawRoute(SDL_Renderer* renderer, const Player& player, const SDL_FPoint cameraOffset,
               const float interpolation) {
    if (!player.moving()) return;
    SDL_FPoint segmentStart = player.interpolatedFeet(interpolation);
    SDL_SetRenderDrawColor(renderer, 237, 224, 157, 255);
    for (const SDL_FPoint waypoint : player.remainingPath()) {
        SDL_RenderLine(renderer,
                       segmentStart.x - cameraOffset.x, segmentStart.y - cameraOffset.y,
                       waypoint.x - cameraOffset.x, waypoint.y - cameraOffset.y);
        segmentStart = waypoint;
    }
    const float destX = player.destination().x - cameraOffset.x;
    const float destY = player.destination().y - cameraOffset.y;
    SDL_SetRenderDrawColor(renderer, 246, 206, 124, 255);
    SDL_RenderLine(renderer, destX - 7.0F, destY, destX + 7.0F, destY);
    SDL_RenderLine(renderer, destX, destY - 7.0F, destX, destY + 7.0F);
}

// Each [hotspot] (invisible in the game): its outline and ID, dimmer and marked when hidden. The
// collision base of a solid one is drawn with the other objects', whatever this view says.
void drawHotspots(SDL_Renderer* renderer, const Scene& scene, const SDL_FPoint cameraOffset) {
    for (const SceneObject& object : scene.room().scenery) {
        if (!object.hotspot) continue;
        const bool visible = scene.isObjectVisible(object.id);
        if (visible) {
            SDL_SetRenderDrawColor(renderer, 96, 220, 230, 255);
        } else {
            SDL_SetRenderDrawColor(renderer, 90, 130, 140, 255);
        }
        const SDL_FRect bounds{object.bounds.x - cameraOffset.x, object.bounds.y - cameraOffset.y,
                               object.bounds.w, object.bounds.h};
        SDL_RenderRect(renderer, &bounds);
        SDL_RenderDebugTextFormat(renderer, bounds.x, bounds.y - 12, visible ? "%s" : "%s (oculto)",
                                  object.id.c_str());
    }
}

// Each [layer] where it is drawn this frame (layerRect: the parallax shift included), `back` and
// `front` in two colours, with "<id> <plane> x<factor>" inside its top-left corner on screen.
// Layers often share that corner (every `position = 0, 0` layer lands on 4, 4): their labels
// stack one row apart, in file order. With the readout on (`avoid`), a corner it would cover
// moves to just below it.
void drawLayers(SDL_Renderer* renderer, const Room& room, const SDL_FPoint cameraOffset,
                const SDL_FRect* avoid) {
    using TextFormat::number;
    constexpr float kLabelRow = 12.0F;
    struct Corner {
        SDL_FPoint anchor;
        int rows;
    };
    thread_local std::vector<Corner> corners;
    corners.clear();
    for (const RoomLayer& layer : room.layers) {
        const bool back = layer.plane == LayerPlane::back;
        if (back) {
            SDL_SetRenderDrawColor(renderer, 214, 120, 255, 255);
        } else {
            SDL_SetRenderDrawColor(renderer, 255, 150, 90, 255);
        }
        const SDL_FRect rect = layerRect(layer, room, cameraOffset);
        if (!World::intersectsViewport(rect)) continue;
        SDL_RenderRect(renderer, &rect);
        const std::string label = layer.id + (back ? " back x" : " front x")
                                  + number(layer.scrollFactor.x) + ","
                                  + number(layer.scrollFactor.y);
        SDL_FPoint anchor{std::max(rect.x, 0.0F) + 4.0F, std::max(rect.y, 0.0F) + 4.0F};
        if (avoid && anchor.x < avoid->x + avoid->w && anchor.y < avoid->y + avoid->h) {
            anchor.y = avoid->y + avoid->h + 4.0F;
        }
        auto corner = std::ranges::find_if(corners, [&](const Corner& entry) {
            return entry.anchor.x == anchor.x && entry.anchor.y == anchor.y;
        });
        if (corner == corners.end()) corner = corners.insert(corners.end(), {anchor, 0});
        SDL_RenderDebugText(renderer, anchor.x,
                            anchor.y + static_cast<float>(corner->rows++) * kLabelRow,
                            label.c_str());
    }
}
} // namespace

void DebugOverlay::draw(SDL_Renderer* renderer, const Game& game,
                        const float interpolation) const {
    const DebugEditor& editor = editor_;
    if (!editor.active()) {
        if (editor.views().hint) {
            SDL_SetRenderDrawColor(renderer, 160, 175, 190, 255);
            SDL_RenderDebugText(renderer, World::width - 272.0F - 12.0F,
                                World::height - 18.0F - 12.0F,
                                "DEBUG / F1 / Select: editar sala");
        }
        return;
    }
    const SDL_FPoint cameraOffset = game.scene().camera().interpolatedPosition(interpolation);
    if (editor.views().route) {
        drawRoute(renderer, game.scene().player(), cameraOffset, interpolation);
    }
    if (editor.views().diagnostics) {
        DiagnosticsOverlay::draw(renderer, game.scene(), interpolation);
    }
    if (editor.views().layers) {
        drawLayers(renderer, game.scene().room(), cameraOffset,
                   editor.views().diagnostics ? &DiagnosticsOverlay::kPanelRect : nullptr);
    }
    // Before the collision bases, so a base that shares an edge with its hotspot stays on top.
    if (editor.views().hotspots) drawHotspots(renderer, game.scene(), cameraOffset);
    SDL_SetRenderDrawColor(renderer, 255, 231, 116, 255);
    for (const auto& object : game.scene().room().scenery) {
        if (game.scene().isObjectSolid(object)) {
            auto base = effectiveCollisionFootprint(object);
            base.x -= cameraOffset.x;
            base.y -= cameraOffset.y;
            SDL_RenderRect(renderer, &base);
        }
        // A hotspot's ID is drawn by its own view (drawHotspots), never twice.
        if (object.hotspot) continue;
        if (game.scene().isObjectVisible(object.id)) {
            SDL_RenderDebugText(renderer, object.bounds.x - cameraOffset.x,
                                object.bounds.y - 12 - cameraOffset.y, object.id.c_str());
        } else {
            SDL_SetRenderDrawColor(renderer, 150, 155, 165, 255);
            SDL_RenderDebugTextFormat(renderer, object.bounds.x - cameraOffset.x,
                                      object.bounds.y - 12 - cameraOffset.y, "%s (oculto)",
                                      object.id.c_str());
            SDL_SetRenderDrawColor(renderer, 255, 231, 116, 255);
        }
    }
    if (!editor.panelVisible()) {
        const SDL_FRect badge{844, 12, 424, 28};
        SDL_SetRenderDrawColor(renderer, 12, 18, 28, 255);
        SDL_RenderFillRect(renderer, &badge);
        SDL_SetRenderDrawColor(renderer, 242, 217, 139, 255);
        SDL_RenderDebugText(renderer, badge.x + 8, badge.y + 10,
                            "DEBUG ativo | TAB: painel | ESC: sair");
        return;
    }
    SDL_SetRenderDrawColor(renderer, 12, 18, 28, 255);
    const SDL_FRect panel = DebugEditor::panelRect();
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 113, 171, 223, 255);
    SDL_RenderRect(renderer, &panel);
    const float x = panel.x + 12;
    const float y = panel.y + 12;
    SDL_SetRenderDrawColor(renderer, 242, 217, 139, 255);
    SDL_RenderDebugTextFormat(renderer, x, y, "DEBUG | sala: %s | ESC/F1: sair", game.scene().room().id.c_str());
    SDL_SetRenderDrawColor(renderer, 214, 223, 232, 255);
    SDL_RenderDebugText(renderer, x, y + 40, "TAB/X: ocultar painel e testar a sala inteira.");
    const std::vector<EditorParameter> parameters = editorParameters(game.scene().room());
    const std::size_t selectedRow = std::min(editor.selected(), parameters.size() - 1);
    constexpr std::size_t pageSize = 16;
    const auto first = (selectedRow / pageSize) * pageSize;
    SDL_RenderDebugTextFormat(renderer, x, y + 24,
                              "CIMA/BAIXO: selecionar | ESQ/DIR: alterar | pagina %d/%d",
                              static_cast<int>(first / pageSize) + 1,
                              static_cast<int>((parameters.size() - 1) / pageSize) + 1);
    for (std::size_t i = first; i < std::min(first + pageSize, parameters.size()); ++i) {
        const auto& parameter = parameters[i];
        const float rowY = y + 70 + static_cast<float>(i - first) * 20;
        if (selectedRow == i) {
            SDL_SetRenderDrawColor(renderer, 38, 63, 90, 255);
            const SDL_FRect highlight{x - 4, rowY - 4, panel.w - 20, 18};
            SDL_RenderFillRect(renderer, &highlight);
        }
        SDL_SetRenderDrawColor(renderer, 226, 233, 241, 255);
        SDL_RenderDebugTextFormat(renderer, x, rowY, "%s %-25s %8.2f", selectedRow == i ? ">" : " ",
                                  parameter.key.c_str(), parameter.value);
    }
    const auto& selected = parameters[selectedRow];
    SDL_SetRenderDrawColor(renderer, 165, 195, 218, 255);
    SDL_RenderDebugText(renderer, x, y + 402, selected.description.data());
    SDL_RenderDebugTextFormat(renderer, x, y + 420, "Intervalo: %.2f a %.2f | Passo: %.2f",
                              selected.minimum, selected.maximum, selected.step);
    // The command list comes from debug/CommandCatalog; `help <comando>` shows the usage.
    const std::vector<std::string> commands = wrapPanelText("Comandos: " + commandNames(), 4);
    for (std::size_t row = 0; row < commands.size(); ++row) {
        SDL_RenderDebugText(renderer, x, y + 450 + static_cast<float>(row) * 18,
                            commands[row].c_str());
    }
    SDL_RenderDebugText(renderer, x, y + 522, "help <comando>: uso e descricao");
    SDL_SetRenderDrawColor(renderer, 242, 217, 139, 255);
    const auto visibleCommand = editor.command().size() > 60
                                ? editor.command().substr(editor.command().size() - 60) : editor.command();
    SDL_RenderDebugTextFormat(renderer, x, y + 542, "> %s_", visibleCommand.c_str());
    SDL_RenderDebugText(renderer, x, y + 560, "ENTER: aplicar | BACKSPACE: apagar");
    SDL_SetRenderDrawColor(renderer, 202, 215, 228, 255);
    // Five rows: `state` (sala, flags, itens, objetos, escolhas) fits when its lines are short.
    const std::vector<std::string> status = wrapPanelText(editor.status(), 5);
    for (std::size_t row = 0; row < status.size(); ++row) {
        SDL_RenderDebugText(renderer, x, y + 590 + static_cast<float>(row) * 16,
                            status[row].c_str());
    }
    const auto utf8 = editor.roomDirectory().u8string();
    std::string directory(reinterpret_cast<const char*>(utf8.data()), utf8.size());
    if (directory.size() > 55) directory = "..." + directory.substr(directory.size() - 52);
    SDL_SetRenderDrawColor(renderer, 142, 161, 180, 255);
    SDL_RenderDebugTextFormat(renderer, x, y + 672, "Pasta: %s", directory.c_str());
}
