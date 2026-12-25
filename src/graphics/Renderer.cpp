#include "graphics/Renderer.hpp"
#include "graphics/SceneRenderer.hpp"
#include "graphics/RenderOverlay.hpp"
#include "graphics/UiPainter.hpp"
#include "game/World.hpp"
#include "game/Game.hpp"
#include <SDL3/SDL.h>

#include <algorithm>

bool Renderer::initialize(SDL_Window* window) {
    window_ = window;
    renderer_ = SDL_CreateRenderer(window, nullptr);
    if (renderer_ == nullptr) {
        SDL_Log("Could not create the renderer: %s", SDL_GetError());
        return false;
    }
    if (!SDL_SetRenderLogicalPresentation(renderer_, World::width, World::height,
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
        SDL_Log("Could not set logical presentation: %s", SDL_GetError());
        return false;
    }
    // The display paces the frames; without VSync the application's limiter does.
    vsync_ = SDL_SetRenderVSync(renderer_, 1);
    if (!vsync_) SDL_Log("VSync unavailable, using the frame limiter: %s", SDL_GetError());
    sprites_.initialize(renderer_);
    text_.initialize(renderer_);
    return true;
}

void Renderer::setSpriteRoot(std::filesystem::path root) {
    sprites_.setRoot(std::move(root));
}

bool Renderer::setFontRoot(std::filesystem::path root) {
    return text_.setFontRoot(std::move(root));
}

void Renderer::invalidateTextures() {
    sprites_.clear();
    text_.invalidate();
}

bool Renderer::windowToViewport(const float x, const float y, SDL_FPoint& result) const {
    return SDL_RenderCoordinatesFromWindow(renderer_, x, y, &result.x, &result.y);
}

bool Renderer::touchToViewport(const float normalizedX, const float normalizedY,
                               SDL_FPoint& result) const {
    if (window_ == nullptr) {
        return false;
    }
    int windowWidth = 0;
    int windowHeight = 0;
    if (!SDL_GetWindowSize(window_, &windowWidth, &windowHeight)
        || windowWidth <= 0 || windowHeight <= 0) {
        return false;
    }
    return windowToViewport(normalizedX * static_cast<float>(windowWidth),
                            normalizedY * static_cast<float>(windowHeight), result);
}

bool Renderer::windowToWorld(const float x, const float y, SDL_FPoint& result,
                             const SDL_FPoint cameraOffset) const {
    if (!windowToViewport(x, y, result)) {
        return false;
    }
    result.x += cameraOffset.x;
    result.y += cameraOffset.y;
    return true;
}

ViewportCoordinateMapper Renderer::viewportMapper() const noexcept {
    return {
        .context = this,
        .windowToViewport = [](const void* ctx, const float wx, const float wy,
                               SDL_FPoint& out) {
            return static_cast<const Renderer*>(ctx)->windowToViewport(wx, wy, out);
        },
        .touchToViewport = [](const void* ctx, const float nx, const float ny,
                              SDL_FPoint& out) {
            return static_cast<const Renderer*>(ctx)->touchToViewport(nx, ny, out);
        },
    };
}

bool Renderer::containsViewportPoint(const SDL_FPoint viewportPoint) {
    return World::containsViewportPoint(viewportPoint);
}

void Renderer::addUi(const UiLayer layer, const UiPainter* painter) {
    if (painter == nullptr) return;
    const auto after = std::ranges::upper_bound(uis_, layer, {}, &UiEntry::layer);
    uis_.insert(after, {layer, painter});
}

void Renderer::addOverlay(const RenderOverlay* overlay) {
    if (overlay != nullptr) overlays_.push_back(overlay);
}

void Renderer::render(const Game& game, const float interpolation) {
    SDL_SetRenderDrawColor(renderer_, 8, 10, 16, 255);
    SDL_RenderClear(renderer_);
    // Edits bump roomRevision but reuse the same files: keep the cache. A different room
    // starts a cache generation instead of wiping it.
    if (game.scene().room().id != lastRoomId_) {
        lastRoomId_ = game.scene().room().id;
        sprites_.beginRoom();
    }
    text_.beginFrame();
    SceneRenderer::draw(renderer_, sprites_, game.scene(), interpolation);
    speech_.draw(text_, game.scene(), interpolation);
    const UiFrame frame{renderer_, text_, game, interpolation};
    const auto cursors = std::ranges::lower_bound(uis_, UiLayer::cursor, {}, &UiEntry::layer);
    for (auto ui = uis_.begin(); ui != cursors; ++ui) ui->painter->draw(frame);
    for (const RenderOverlay* overlay : overlays_) overlay->draw(renderer_, game, interpolation);
    for (auto ui = cursors; ui != uis_.end(); ++ui) ui->painter->draw(frame);
    SDL_RenderPresent(renderer_);
}

void Renderer::shutdown() {
    sprites_.clear();
    text_.shutdown(); // before the renderer: the text engine owns renderer textures
    if (renderer_ != nullptr) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    vsync_ = false;
    window_ = nullptr;
}
