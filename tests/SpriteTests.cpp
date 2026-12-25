#include "content/ActorFiles.hpp"
#include "content/ArtCheck.hpp"
#include "content/RoomLibrary.hpp"
#include "content/RoomFiles.hpp"
#include "support/RoomPresets.hpp"
#include "game/Game.hpp"
#include "game/World.hpp"
#include "graphics/EntityRenderer.hpp"
#include "graphics/FontLibrary.hpp"
#include "graphics/GamepadCursorRenderer.hpp"
#include "graphics/LayerRenderer.hpp"
#include "graphics/RenderOverlay.hpp"
#include "graphics/Renderer.hpp"
#include "graphics/SpriteLibrary.hpp"

#include "support/TempDirectory.hpp"
#include "support/WalkthroughDriver.hpp"

#include <doctest/doctest.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {
const AnimationSet& sharedPlayerArt() {
    static const AnimationSet art = [] {
        const auto loaded = ActorFiles::load(std::filesystem::path(POINTCLICK_SOURCE_DIR)
                                             / "assets/actors/player.actor");
        REQUIRE(loaded.animations);
        return *loaded.animations;
    }();
    return art;
}

SDL_Color pixel(SDL_Surface* surface, const int x, const int y) {
    SDL_Color result{};
    REQUIRE(SDL_ReadSurfacePixel(surface, x, y, &result.r, &result.g, &result.b, &result.a));
    return result;
}

void expectColor(const SDL_Color actual, const Uint8 red, const Uint8 green, const Uint8 blue) {
    REQUIRE((actual.r == red && actual.g == green && actual.b == blue));
}

TEST_CASE("testClipDefinition") {
    const TempDirectory testDirectory("pointclick-sprites");
    const std::filesystem::path& directory = testDirectory.path();
    SpriteClip clip{.file = "player_esquerda.png", .frameWidth = 4, .frameHeight = 4,
                    .frames = 4, .columns = 2, .marginX = 1, .marginY = 1,
                    .spacingX = 1, .spacingY = 1, .fps = 2};
    REQUIRE(clip.validationError().empty());
    REQUIRE(clip.frameAt(0.0F) == 0);
    REQUIRE(clip.frameAt(0.6F) == 1);
    REQUIRE(clip.frameAt(1.1F) == 2);
    REQUIRE(clip.frameAt(2.0F) == 0);
    clip.loop = false;
    REQUIRE(clip.frameAt(3.0F) == 3);
    clip.displayWidth = 60;
    clip.displayHeight = 90;
    clip.offsetX = 5;
    const auto target = clip.targetRect({100, 200}, 48, 80, 0.5F);
    REQUIRE((target.x == 87.5F && target.y == 155 && target.w == 30 && target.h == 45));

    Room room = RoomPresets::firstRoom();
    room.playerAnimations["left"] = clip;
    room.playerAnimations["right"] = SpriteClip{.file = "player_direita.png", .frameWidth = 4,
                                           .frameHeight = 4, .frames = 2};
    room.playerAnimations["up"] = SpriteClip{.file = "player_cima.png", .frameWidth = 6,
                                        .frameHeight = 8, .frames = 3};
    room.playerAnimations["wave"] = SpriteClip{.file = "player_wave.png", .frameWidth = 8,
                                                 .frameHeight = 8, .frames = 2};
    room.scenery[0].animations["idle"] = SpriteClip{.file = "props/flag.png"};
    room.scenery[0].animations["wave"] = SpriteClip{.file = "props/flag_wave.png",
                                                      .frameWidth = 8, .frameHeight = 8,
                                                      .frames = 3, .loop = false};
    room.scenery[1].animations["idle"] = SpriteClip{.file = "props/red_box.png"};
    room.scenery[1].animations["glow"] = SpriteClip{.file = "props/red_box_glow.png"};
    room.scenery[1].initialAnimation = "glow";
    std::string error;
    const auto path = directory / "sprite_room.room";
    REQUIRE(RoomFiles::save(path, room, error));
    const auto loaded = RoomFiles::load(path);
    REQUIRE(loaded.room);
    REQUIRE(loaded.room->playerAnimations.at("left").frameWidth == 4);
    REQUIRE(loaded.room->playerAnimations.at("left").frames == 4);
    REQUIRE(loaded.room->playerAnimations.at("right").file == "player_direita.png");
    REQUIRE(loaded.room->playerAnimations.at("right").frames == 2);
    REQUIRE(loaded.room->playerAnimations.at("up").frameWidth == 6);
    REQUIRE(loaded.room->playerAnimations.at("up").frameHeight == 8);
    REQUIRE(loaded.room->playerAnimations.at("wave").frames == 2);
    REQUIRE(loaded.room->scenery[0].animations.at("idle").file == "props/flag.png");
    REQUIRE(loaded.room->scenery[0].animations.at("idle").frameWidth == 0);
    REQUIRE(loaded.room->scenery[0].animations.at("wave").frames == 3);
    REQUIRE(!loaded.room->scenery[0].animations.at("wave").loop);
    REQUIRE(loaded.room->scenery[1].initialAnimation == "glow");
    Game game(*loaded.room);
    REQUIRE(game.scene().objectAnimation("blue_box"));
    REQUIRE(game.scene().objectAnimation("blue_box")->name() == "idle");
    REQUIRE(game.scene().objectAnimation("red_box")->name() == "glow");
    REQUIRE(game.playObjectAnimation("blue_box", "wave", false, error));
    game.tick(0.5F);
    REQUIRE(game.scene().objectAnimation("blue_box")->name() == "wave");
    REQUIRE(game.scene().objectAnimation("blue_box")->elapsed() == 0.5F);
    REQUIRE(game.scene().objectAnimation("red_box")->elapsed() == 0.5F);
    REQUIRE(game.scene()
                    .objectAnimation("blue_box")
                    ->finished(loaded.room->scenery[0].animations.at("wave")));
    REQUIRE(game.playObjectAnimation("blue_box", "wave", true, error));
    REQUIRE(game.scene().objectAnimation("blue_box")->elapsed() == 0.0F);
    REQUIRE(game.scene().objectAnimation("red_box")->elapsed() == 0.5F);
    REQUIRE(!game.playObjectAnimation("blue_box", "missing", false, error));
    REQUIRE(game.scene().objectAnimation("blue_box")->name() == "wave");
    REQUIRE(game.applyRoom(*loaded.room, false, error));
    REQUIRE(game.scene().objectAnimation("blue_box")->elapsed() == 0.0F);
    REQUIRE(game.applyRoom(*loaded.room, true, error));
    REQUIRE(game.scene().objectAnimation("blue_box")->name() == "idle");
    game.onClick({300, 360});
    game.tick(0.05F);
    REQUIRE(game.scene().player().pose() == PlayerPose::left);
    game.onClick({900, 360});
    game.tick(0.05F);
    REQUIRE(game.scene().player().pose() == PlayerPose::right);
    game.onClick({game.scene().player().feet().x, 320});
    game.tick(0.05F);
    REQUIRE(game.scene().player().pose() == PlayerPose::up);
    game.onClick({game.scene().player().feet().x, 600});
    game.tick(0.05F);
    REQUIRE(game.scene().player().pose() == PlayerPose::down);
    for (int i = 0; i < 200; ++i) game.tick(0.05F);
    REQUIRE(game.scene().player().pose() == PlayerPose::idle);

    room.playerAnimations["left"].frameHeight = 0;
    REQUIRE(!RoomFiles::save(path, room, error));
    REQUIRE(RoomFiles::load(path).room->playerAnimations.at("left").frameHeight == 4);

    const auto oldFormat = directory / "legacy_flag.room";
    std::ofstream out(oldFormat);
    out << "[room]\nid = legacy\n[object flag]\nbounds = 10, 10, 40, 40\n"
           "type = decoration\nsprite.file = props/flag.png\n";
    out.close();
    // A room without player clips inherits the shared actor art, like the shipped rooms.
    REQUIRE(!RoomFiles::load(oldFormat).room);
    const auto legacy = RoomFiles::load(oldFormat, &sharedPlayerArt());
    REQUIRE(legacy.room);
    REQUIRE(legacy.room->scenery[0].animations.at("idle").file == "props/flag.png");
    std::ofstream duplicate(oldFormat, std::ios::app);
    duplicate << "animation.idle.file = props/other.png\n";
    duplicate.close();
    REQUIRE(!RoomFiles::load(oldFormat, &sharedPlayerArt()).room);

    // Inherited clips stay out of a saved room; a field the room overrides is kept.
    Room inherits = *legacy.room;
    inherits.playerAnimations["idle"].fps = 3.0F;
    const auto inheritsPath = directory / "inherits.room";
    REQUIRE(RoomFiles::save(inheritsPath, inherits, error, &sharedPlayerArt()));
    std::ifstream saved(inheritsPath);
    const std::string savedText((std::istreambuf_iterator<char>(saved)), {});
    REQUIRE(savedText.find("player.left.") == std::string::npos);
    REQUIRE(savedText.find("player.idle.fps = 3") != std::string::npos);
    const auto reloaded = RoomFiles::load(inheritsPath, &sharedPlayerArt());
    REQUIRE((reloaded.room && reloaded.room->playerAnimations == inherits.playerAnimations));
}

// The 11x11 sheet (four 4x4 frames, 1px margin and spacing) that several cases cut. Each case
// writes its own copy, so any of them runs alone under a doctest filter.
// Frame colours of the sheet, in frame order.
constexpr SDL_Color colors[4]{
    {250, 20, 20, 255}, {20, 240, 20, 255}, {20, 20, 240, 255}, {250, 220, 20, 255}};

void writeSheetPng(const std::filesystem::path& directory) {
    SDL_Surface* sheet = SDL_CreateSurface(11, 11, SDL_PIXELFORMAT_RGBA32);
    REQUIRE(sheet);
    SDL_FillSurfaceRect(sheet, nullptr, SDL_MapSurfaceRGBA(sheet, 0, 0, 0, 0));
    for (int frame = 0; frame < 4; ++frame) {
        const SDL_Rect rect{1 + (frame % 2) * 5, 1 + (frame / 2) * 5, 4, 4};
        REQUIRE(SDL_FillSurfaceRect(
                sheet, &rect,
                SDL_MapSurfaceRGBA(sheet, colors[frame].r, colors[frame].g, colors[frame].b, 255)));
    }
    const SDL_Rect distinctivePixel{6, 1, 1, 4};
    REQUIRE(SDL_FillSurfaceRect(sheet, &distinctivePixel,
                                SDL_MapSurfaceRGBA(sheet, 255, 255, 255, 255)));
    const auto file = directory / "sheet.png";
    REQUIRE(SDL_SavePNG(sheet, file.string().c_str()));
    SDL_DestroySurface(sheet);
}

TEST_CASE("testPngRendering") {
    const TempDirectory testDirectory("pointclick-sprites");
    const std::filesystem::path& directory = testDirectory.path();
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    writeSheetPng(directory);

    SDL_Surface* output = SDL_CreateSurface(64, 64, SDL_PIXELFORMAT_RGBA32);
    REQUIRE(output);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(output);
    REQUIRE(renderer);
    SpriteLibrary sprites;
    sprites.initialize(renderer);
    sprites.setRoot(directory);
    SpriteClip clip{.file = "sheet.png", .frameWidth = 4, .frameHeight = 4,
                    .frames = 4, .columns = 2, .marginX = 1, .marginY = 1,
                    .spacingX = 1, .spacingY = 1, .fps = 2};
    for (int frame = 0; frame < 4; ++frame) {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        REQUIRE(sprites.draw(clip, {0, 0, 40, 40}, static_cast<float>(frame) * 0.5F));
        SDL_RenderPresent(renderer);
        const auto color = colors[frame];
        expectColor(pixel(output, 20, 20), color.r, color.g, color.b);
    }
    REQUIRE(sprites.draw(clip, {0, 0, 40, 40}, 0.5F));
    SDL_RenderPresent(renderer);
    expectColor(pixel(output, 2, 20), 255, 255, 255);
    expectColor(pixel(output, 37, 20), 20, 240, 20);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    REQUIRE(sprites.draw(clip, {0, 0, 40, 40}, 0.5F, true));
    SDL_RenderPresent(renderer);
    expectColor(pixel(output, 20, 20), 20, 240, 20);
    expectColor(pixel(output, 2, 20), 20, 240, 20);
    expectColor(pixel(output, 37, 20), 255, 255, 255);

    // flip_x on the clip mirrors the same way; with the caller's flip they cancel out.
    SpriteClip mirrored = clip;
    mirrored.flipX = true;
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    REQUIRE(sprites.draw(mirrored, {0, 0, 40, 40}, 0.5F));
    SDL_RenderPresent(renderer);
    expectColor(pixel(output, 2, 20), 20, 240, 20);
    expectColor(pixel(output, 37, 20), 255, 255, 255);
    SDL_RenderClear(renderer);
    REQUIRE(sprites.draw(mirrored, {0, 0, 40, 40}, 0.5F, true));
    SDL_RenderPresent(renderer);
    expectColor(pixel(output, 2, 20), 255, 255, 255);
    expectColor(pixel(output, 37, 20), 20, 240, 20);

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SpriteClip staticImage{.file = "sheet.png"};
    REQUIRE(sprites.draw(staticImage, {0, 0, 44, 44}, 0));
    SDL_RenderPresent(renderer);
    expectColor(pixel(output, 10, 10), 250, 20, 20);
    expectColor(pixel(output, 30, 10), 20, 240, 20);

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    clip.columns = 0;
    REQUIRE(sprites.draw(clip, {0, 0, 40, 40}, 1.0F));
    SDL_RenderPresent(renderer);
    expectColor(pixel(output, 20, 20), 20, 20, 240);

    SpriteClip intermediateOutside = clip;
    intermediateOutside.columns = 3;
    REQUIRE(!sprites.draw(intermediateOutside, {0, 0, 40, 40}, 0));
    SDL_RenderPresent(renderer);
    expectColor(pixel(output, 6, 6), 145, 0, 190);

    SpriteClip invalid = clip;
    invalid.frames = 8; // The PNG contains only four cutouts.
    REQUIRE(!sprites.draw(invalid, {0, 0, 40, 40}, 0));
    SDL_RenderPresent(renderer);
    expectColor(pixel(output, 6, 6), 145, 0, 190);
    expectColor(pixel(output, 18, 6), 10, 7, 17);
    SpriteClip missing{.file = "future.png"};
    REQUIRE(!sprites.draw(missing, {0, 0, 40, 40}, 0));
    SDL_RenderPresent(renderer);
    expectColor(pixel(output, 6, 6), 145, 0, 190);

    // Room changes keep what the current and previous rooms used; only stale files go.
    REQUIRE(sprites.cachedImageCount() == 2); // sheet.png + the failed future.png
    sprites.beginRoom();
    sprites.beginRoom();
    REQUIRE(sprites.cachedImageCount() == 2); // A -> B -> A must not reload
    REQUIRE(sprites.draw(clip, {0, 0, 40, 40}, 0));
    sprites.beginRoom();
    REQUIRE(sprites.cachedImageCount() == 1); // future.png unused for two room changes

    // A PNG changed on disk keeps its cached texture until the cache is cleared, which is what
    // the editor's `load` and `reload` (and a render device reset) ask for.
    const auto repaintedFile = directory / "repainted.png";
    const auto paint = [&](const Uint8 red, const Uint8 green, const Uint8 blue) {
        SDL_Surface* image = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
        REQUIRE(image);
        REQUIRE(SDL_FillSurfaceRect(image, nullptr,
                                    SDL_MapSurfaceRGBA(image, red, green, blue, 255)));
        REQUIRE(SDL_SavePNG(image, repaintedFile.string().c_str()));
        SDL_DestroySurface(image);
    };
    const SpriteClip repainted{.file = "repainted.png"};
    const auto drawn = [&] {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        REQUIRE(sprites.draw(repainted, {0, 0, 40, 40}, 0));
        SDL_RenderPresent(renderer);
        return pixel(output, 20, 20);
    };
    paint(250, 20, 20);
    expectColor(drawn(), 250, 20, 20);
    paint(12, 200, 180);
    expectColor(drawn(), 250, 20, 20); // still the cached texture
    sprites.clear();
    expectColor(drawn(), 12, 200, 180);

    sprites.clear();
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(output);
    SDL_Quit();
}

TEST_CASE("testEntityAnimationSelection") {
    const TempDirectory testDirectory("pointclick-sprites");
    const std::filesystem::path& directory = testDirectory.path();
    writeSheetPng(directory);
    Room room = RoomPresets::firstRoom();
    SceneObject& object = room.scenery[0];
    object.bounds = {0, 0, 40, 40};
    object.animations["idle"] = SpriteClip{.file = "sheet.png", .frameWidth = 4,
                                            .frameHeight = 4, .frames = 1, .columns = 2,
                                            .marginX = 1, .marginY = 1,
                                            .spacingX = 1, .spacingY = 1};
    object.animations["open"] = object.animations.at("idle");
    object.animations["open"].firstFrame = 1;
    Game game(room);

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Surface* output = SDL_CreateSurface(40, 40, SDL_PIXELFORMAT_RGBA32);
    REQUIRE(output);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(output);
    REQUIRE(renderer);
    SpriteLibrary sprites;
    sprites.initialize(renderer);
    sprites.setRoot(directory);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    EntityRenderer::drawObject(renderer, sprites, game.scene().room().scenery[0],
                               game.scene().objectAnimation("blue_box"));
    SDL_RenderPresent(renderer);
    expectColor(pixel(output, 20, 20), 250, 20, 20);

    std::string error;
    REQUIRE(game.playObjectAnimation("blue_box", "open", false, error));
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    EntityRenderer::drawObject(renderer, sprites, game.scene().room().scenery[0],
                               game.scene().objectAnimation("blue_box"));
    SDL_RenderPresent(renderer);
    expectColor(pixel(output, 20, 20), 20, 240, 20);
    sprites.clear();
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(output);
    SDL_Quit();
}

TEST_CASE("testPlayerArtwork") {
    const auto assets = std::filesystem::path(POINTCLICK_SOURCE_DIR) / "assets";
    const auto art = ActorFiles::load(assets / "actors" / "player.actor");
    REQUIRE(art.animations);
    const auto loaded = RoomFiles::load(assets / "rooms" / "first.room", &*art.animations);
    REQUIRE(loaded.room);
    const auto& clips = loaded.room->playerAnimations;
    const SpriteClip* animations[]{&clips.at("idle"), &clips.at("left"),
                                    &clips.at("right"), &clips.at("up"), &clips.at("down")};
    REQUIRE((clips.at("idle").frames == 8 && clips.at("idle").columns == 1));
    for (const auto* clip : animations) {
        REQUIRE((clip->frameWidth == 32 && clip->frameHeight == 48));
        REQUIRE(clip->frames == (clip == &clips.at("idle") ? 8 : 7));
        REQUIRE(clip->columns == (clip == &clips.at("idle") ? 1 : 7));
        REQUIRE(clip->spacingX == (clip == &clips.at("idle") ? 0 : 1));
    }

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Surface* output = SDL_CreateSurface(64, 96, SDL_PIXELFORMAT_RGBA32);
    REQUIRE(output);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(output);
    REQUIRE(renderer);
    SpriteLibrary sprites;
    sprites.initialize(renderer);
    sprites.setRoot(assets / "sprites");
    for (const auto* clip : animations) {
        for (int frame = 0; frame < clip->frames; ++frame) {
            REQUIRE(sprites.draw(*clip, {0, 0, 64, 96}, static_cast<float>(frame) / clip->fps));
        }
    }
    sprites.clear();
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(output);
    SDL_Quit();
}
}

// graphics/ alone (a build without tools) draws the game and nothing else: no route, destination
// cross, technical readout, editor hint or collision base of a solid object. Those live in
// debug/, behind the editor.
TEST_CASE("testGameFrameHasNoDebugDrawing") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("Game frame test", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    Renderer renderer;
    REQUIRE(renderer.initialize(window));
    renderer.setSpriteRoot(std::filesystem::path(POINTCLICK_SOURCE_DIR) / "assets/sprites");
    // A solid hotspot too (M2-23): its outline, ID and collision base are debug drawing.
    Room room = RoomPresets::firstRoom();
    SceneObject hotspot{};
    hotspot.bounds = {120.0F, 320.0F, 140.0F, 160.0F};
    hotspot.type = SceneObjectType::solid;
    hotspot.collisionFootprint = {0.0F, 110.0F, 140.0F, 50.0F};
    hotspot.id = "invisible_wall";
    hotspot.hotspot = true;
    room.scenery.push_back(hotspot);
    // And a small `front` layer (M2-27): LayerRenderer draws it, never its outline or label.
    // No PNG: it draws the missing-art checkerboard, away from the wall and red_box samples.
    // Only `front`: a `back` layer would replace the procedural wall sampled below (D8).
    RoomLayer strip;
    strip.id = "strip";
    strip.plane = LayerPlane::front;
    strip.position = {20.0F, 640.0F};
    strip.size = {120.0F, 60.0F};
    room.layers.push_back(strip);
    REQUIRE(room.validationError().empty());
    Game game(room);
    game.onClick({900.0F, 600.0F});
    game.tick(0.05F);
    REQUIRE(game.scene().player().moving());
    // red_box: solid, with a collision base and no sprite, so it is drawn as a placeholder.
    const SceneObject& solid = game.scene().room().scenery[1];
    REQUIRE((game.scene().isObjectSolid(solid) && !game.scene().objectAnimation(solid.id)));
    REQUIRE((solid.collisionFootprint.w > 0.0F && solid.collisionFootprint.h > 0.0F));
    renderer.render(game, 1.0F);
    SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
    REQUIRE((frame && frame->w == 1280 && frame->h == 720));
    const SDL_Color debugColors[]{
        {130, 42, 39, 255},   // collision base of a solid object (D10)
        {237, 224, 157, 255}, // route
        {246, 206, 124, 255}, // destination cross
        {9, 12, 19, 255},     // readout panel
        {198, 215, 231, 255}, // readout text
        {160, 175, 190, 255}, // editor hint
        {96, 220, 230, 255},  // hotspot outline and ID
        {90, 130, 140, 255},  // hidden hotspot
        {255, 231, 116, 255}, // object IDs and collision bases in the editor
        {214, 120, 255, 255}, // `back` layer outline (M2-27)
        {255, 150, 90, 255},  // `front` layer outline
    };
    for (int y = 0; y < frame->h; ++y) {
        for (int x = 0; x < frame->w; ++x) {
            const SDL_Color color = pixel(frame, x, y);
            for (const SDL_Color debug : debugColors) {
                REQUIRE((color.r != debug.r || color.g != debug.g || color.b != debug.b));
            }
        }
    }
    expectColor(pixel(frame, 640, 100), 171, 62, 67); // the wall: the scene itself was drawn
    // The placeholder is one flat rectangle: where the base sits it has the object's own color.
    const SDL_FRect base = solid.worldCollisionFootprint();
    expectColor(pixel(frame, static_cast<int>(base.x + base.w * 0.5F),
                      static_cast<int>(base.y + base.h * 0.5F)),
                solid.color.r, solid.color.g, solid.color.b);
    // The front layer was drawn (its checkerboard), so the check above covered a layer too.
    const SDL_Color inStrip = pixel(frame, 80, 670);
    REQUIRE(((inStrip.r == 145 && inStrip.g == 0 && inStrip.b == 190)
             || (inStrip.r == 10 && inStrip.g == 7 && inStrip.b == 17)));
    SDL_DestroySurface(frame);
    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// M2-02 (caracterização): o fundo procedural de hoje, sala sem camadas e sem objetos. Valores de
// hoje, travam o fundo procedural (M2 D8); vêm de Room::wallColor etc. e da geometria de
// RoomBackdropRenderer::draw (raios do ponto de fuga a cada floorRaySpacing, guias em
// wallBottomY + f² * (height - wallBottomY), friso em wallBottomY). A parede (640,100) já está
// em testGameFrameHasNoDebugDrawing.
TEST_CASE("testBackdropPixelsWithoutLayers") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("Backdrop test", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    Renderer renderer;
    REQUIRE(renderer.initialize(window));
    renderer.setSpriteRoot(std::filesystem::path(POINTCLICK_SOURCE_DIR) / "assets/sprites");
    const auto frameColor = [&](const Game& game, const int x, const int y) {
        renderer.render(game, 1.0F);
        SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
        REQUIRE((frame && frame->w == 1280 && frame->h == 720));
        const SDL_Color color = pixel(frame, x, y);
        SDL_DestroySurface(frame);
        INFO("pixel " << x << "," << y << " = " << int(color.r) << "," << int(color.g) << ","
                      << int(color.b));
        return color;
    };

    // Sala padrão 1280 x 720, câmera parada em (0, 0). O player (pé em 640,360) fica longe das
    // amostras.
    Room room;
    room.id = "backdrop";
    room.playerAnimations = sharedPlayerArt();
    const Game standard(room);
    REQUIRE((standard.scene().camera().position().x == 0.0F
             && standard.scene().camera().position().y == 0.0F));
    // Centro do chão, longe dos raios (x = 640 e 727 nessa altura) e das guias (y 449 e 598).
    expectColor(frameColor(standard, 700, 520), 42, 102, 175);
    // O raio que vai do ponto de fuga (640, 280) a (640, 720) é a coluna x = 640 do chão.
    expectColor(frameColor(standard, 640, 500), 68, 124, 190);
    // Guia de fração 0.62: y = 280 + 0.3844 * 440 = 449.1.
    expectColor(frameColor(standard, 670, 449), 68, 124, 190);
    // O friso entre parede e chão, desenhado por último, longe do ponto de fuga.
    expectColor(frameColor(standard, 100, 280), 109, 39, 48);

    // Sala 2560 x 1440 com o player no canto: a câmera vai a (1280, 720), o limite da sala.
    room.width = 2560.0F;
    room.height = 1440.0F;
    room.vanishingPointX = 1920.0F;
    room.playerStart = {2200.0F, 1300.0F};
    const Game scrolled(room);
    REQUIRE((scrolled.scene().camera().position().x == 1280.0F
             && scrolled.scene().camera().position().y == 720.0F));
    // O topo da tela é chão (y de mundo 720 > wallBottomY 280): a parede ficou para cima.
    expectColor(frameColor(scrolled, 700, 60), 42, 102, 175);
    // O raio vertical do ponto de fuga (x de mundo 1920) aparece na coluna x = 640 da tela.
    expectColor(frameColor(scrolled, 640, 400), 68, 124, 190);
    expectColor(frameColor(scrolled, 660, 400), 42, 102, 175);
    // Guia de fração 0.85: y de mundo 280 + 0.7225 * 1160 = 1118.1, na tela y = 398.1. Longe do
    // raio vertical, ela atravessa a tela na linha 398.
    expectColor(frameColor(scrolled, 900, 398), 68, 124, 190);

    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// M2-02 (caracterização): a ordem de desenho de hoje, por pixels, antes do `baseline` (M2 F3).
// SceneRenderer ordena por depth() = bounds.y + bounds.h (std::stable_sort ascendente, o player
// entra com feet.y); a mesma ordem pública está em testDepthOrderAndPickingOverlap.
TEST_CASE("testDepthDrawOrderPixels") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("Depth order test", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    Renderer renderer;
    REQUIRE(renderer.initialize(window));
    renderer.setSpriteRoot(std::filesystem::path(POINTCLICK_SOURCE_DIR) / "assets/sprites");

    Room room;
    room.id = "depth";
    room.playerAnimations = sharedPlayerArt();
    // Placeholders sem clip; a ordem do vetor (front, back, tie) não é a de profundidade.
    room.scenery = {
        {{500.0F, 350.0F, 200.0F, 200.0F},
         {40, 200, 40, 255},
         SceneObjectType::decoration,
         {},
         "front",
         {},
         "idle"},
        {{400.0F, 300.0F, 200.0F, 200.0F},
         {200, 40, 40, 255},
         SceneObjectType::decoration,
         {},
         "back",
         {},
         "idle"},
        // Mesma base de front (550), declarado depois: no empate desenha por cima.
        {{550.0F, 400.0F, 100.0F, 150.0F},
         {40, 40, 200, 255},
         SceneObjectType::decoration,
         {},
         "tie",
         {},
         "idle"},
    };
    const SceneObject& front = room.scenery[0];
    // Pixels de front dentro de rect (na tela, câmera em 0) que não têm a cor de front.
    const auto coveredByOthers = [&](SDL_Surface* frame, const SDL_FRect& rect) {
        int count = 0;
        for (int y = static_cast<int>(rect.y) + 2; y < static_cast<int>(rect.y + rect.h) - 2; ++y) {
            for (int x = static_cast<int>(rect.x) + 2; x < static_cast<int>(rect.x + rect.w) - 2;
                 ++x) {
                const SDL_FPoint point{static_cast<float>(x), static_cast<float>(y)};
                const SDL_FRect inner{front.bounds.x + 1.0F, front.bounds.y + 1.0F,
                                      front.bounds.w - 2.0F, front.bounds.h - 2.0F};
                if (!SDL_PointInRectFloat(&point, &inner) || point.x >= 550.0F) continue;
                const SDL_Color color = pixel(frame, x, y);
                if (color.r != 40 || color.g != 200 || color.b != 40) ++count;
            }
        }
        return count;
    };
    const auto renderWithPlayerAt = [&](const SDL_FPoint feet, SDL_FRect& playerRect) {
        room.playerStart = feet;
        const Game game(room);
        REQUIRE(game.scene().camera().position().x == 0.0F);
        playerRect = EntityRenderer::playerRect(game.scene().room(), game.scene().player(), feet,
                                                {0.0F, 0.0F});
        renderer.render(game, 1.0F);
        SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
        REQUIRE((frame && frame->w == 1280 && frame->h == 720));
        return frame;
    };

    // Pé em 520: entre back (500) e front (550). front cobre o player inteiro.
    SDL_FRect playerRect{};
    SDL_Surface* behind = renderWithPlayerAt({525.0F, 520.0F}, playerRect);
    // Sobreposição back x front: front (550) desenha por cima de back (500).
    expectColor(pixel(behind, 520, 380), 40, 200, 40);
    expectColor(pixel(behind, 450, 320), 200, 40, 40);
    // Empate front x tie (550): vale a ordem do vetor, tie por cima.
    expectColor(pixel(behind, 620, 450), 40, 40, 200);
    REQUIRE(coveredByOthers(behind, playerRect) == 0);
    SDL_DestroySurface(behind);

    // Pé em 600: abaixo de todas as bases, o player desenha por cima de front.
    SDL_Surface* inFront = renderWithPlayerAt({525.0F, 600.0F}, playerRect);
    REQUIRE(coveredByOthers(inFront, playerRect) > 0);
    SDL_DestroySurface(inFront);

    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// M2-19: com `baseline`, o player passa atrás do objeto alto só enquanto os pés estiverem acima da
// baseline (depth() = bounds.y + baseline), não do pé de bounds. No empate o player desenha por
// cima: entra por último na lista do std::stable_sort de SceneRenderer.
TEST_CASE("testBaselineDrawOrderPixels") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("Baseline order test", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    Renderer renderer;
    REQUIRE(renderer.initialize(window));
    renderer.setSpriteRoot(std::filesystem::path(POINTCLICK_SOURCE_DIR) / "assets/sprites");

    Room room;
    room.id = "baseline";
    room.playerAnimations = sharedPlayerArt();
    // Pilar alto sem clip: pé de bounds em 550, baseline em 150 + 250 = 400.
    room.scenery = {
        {{500.0F, 150.0F, 200.0F, 400.0F},
         {40, 200, 40, 255},
         SceneObjectType::decoration,
         {},
         "pillar",
         {},
         "idle",
         250.0F},
    };
    const SceneObject& pillar = room.scenery[0];
    REQUIRE(pillar.depth() == 400.0F);

    // Pixels do player visíveis dentro do pilar: os de playerRect, dentro do pilar (sem a borda),
    // que não têm a cor do pilar.
    const auto playerPixelsOverPillar = [&](const SDL_FPoint feet) {
        room.playerStart = feet;
        const Game game(room);
        REQUIRE(game.scene().camera().position().x == 0.0F);
        const SDL_FRect playerRect = EntityRenderer::playerRect(
                game.scene().room(), game.scene().player(), feet, {0.0F, 0.0F});
        renderer.render(game, 1.0F);
        SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
        REQUIRE((frame && frame->w == 1280 && frame->h == 720));
        const SDL_FRect inner{pillar.bounds.x + 2.0F, pillar.bounds.y + 2.0F,
                              pillar.bounds.w - 4.0F, pillar.bounds.h - 4.0F};
        SDL_FRect overlap{};
        REQUIRE(SDL_GetRectIntersectionFloat(&playerRect, &inner, &overlap));
        REQUIRE((overlap.w >= 8.0F && overlap.h >= 8.0F));
        int count = 0;
        for (int y = static_cast<int>(overlap.y); y < static_cast<int>(overlap.y + overlap.h);
             ++y) {
            for (int x = static_cast<int>(overlap.x); x < static_cast<int>(overlap.x + overlap.w);
                 ++x) {
                const SDL_Color color = pixel(frame, x, y);
                if (color.r != 40 || color.g != 200 || color.b != 40) ++count;
            }
        }
        SDL_DestroySurface(frame);
        return count;
    };

    // Pés acima da baseline: o pilar cobre o player inteiro.
    CHECK(playerPixelsOverPillar({600.0F, 380.0F}) == 0);
    // Empate com a baseline: o player desenha por cima (regra do stable_sort).
    CHECK(playerPixelsOverPillar({600.0F, 400.0F}) > 0);
    // Abaixo da baseline e ainda acima do pé de bounds: sem baseline o pilar o cobriria.
    CHECK(playerPixelsOverPillar({600.0F, 450.0F}) > 0);
    // Sem baseline, os mesmos pés em 450 ficam atrás (depth() = 550): a baseline é que decide.
    room.scenery[0].baseline.reset();
    CHECK(playerPixelsOverPillar({600.0F, 450.0F}) == 0);

    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// M2-21 (D2): a hotspot draws nothing, neither the placeholder nor its outline. The frame with
// hotspots (one of them solid and deep enough to be sorted over the player) is the same, pixel for
// pixel, as the frame without them; the same objects as plain objects do change it.
TEST_CASE("testHotspotDrawsNothing") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("Hotspot test", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    Renderer renderer;
    REQUIRE(renderer.initialize(window));
    renderer.setSpriteRoot(std::filesystem::path(POINTCLICK_SOURCE_DIR) / "assets/sprites");

    Room plain;
    plain.id = "hotspots";
    plain.playerAnimations = sharedPlayerArt();
    plain.playerStart = {660.0F, 380.0F};
    Room withHotspots = plain;
    withHotspots.scenery = {
        {{300.0F, 100.0F, 200.0F, 150.0F},
         {250, 0, 250, 255},
         SceneObjectType::decoration,
         {},
         "window",
         {},
         "idle"},
        // Over the player and deeper than the feet (depth 450 > 380): drawn, it would cover them.
        {{600.0F, 250.0F, 120.0F, 200.0F},
         {0, 250, 250, 255},
         SceneObjectType::solid,
         {0.0F, 150.0F, 120.0F, 50.0F},
         "invisible_wall",
         {},
         "idle",
         200.0F},
    };
    for (SceneObject& object : withHotspots.scenery) object.hotspot = true;
    REQUIRE(withHotspots.validationError().empty());

    const auto frameOf = [&](const Room& room) {
        const Game game(room);
        renderer.render(game, 1.0F);
        SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
        REQUIRE((frame && frame->w == 1280 && frame->h == 720));
        return frame;
    };
    const auto differingPixels = [](SDL_Surface* a, SDL_Surface* b) {
        int count = 0;
        for (int y = 0; y < a->h; ++y) {
            for (int x = 0; x < a->w; ++x) {
                const SDL_Color left = pixel(a, x, y);
                const SDL_Color right = pixel(b, x, y);
                if (left.r != right.r || left.g != right.g || left.b != right.b) ++count;
            }
        }
        return count;
    };
    SDL_Surface* reference = frameOf(plain);
    SDL_Surface* hotspots = frameOf(withHotspots);
    CHECK(differingPixels(reference, hotspots) == 0);
    // The same rectangles as objects are drawn: the comparison above can see them.
    Room asObjects = withHotspots;
    for (SceneObject& object : asObjects.scenery) object.hotspot = false;
    SDL_Surface* objects = frameOf(asObjects);
    CHECK(differingPixels(reference, objects) > 0);
    expectColor(pixel(objects, 400, 175), 250, 0, 250);
    SDL_DestroySurface(objects);
    SDL_DestroySurface(hotspots);
    SDL_DestroySurface(reference);

    // A direct call draws nothing either, the guard in EntityRenderer::drawObject.
    {
        SDL_Renderer* target = SDL_GetRenderer(window);
        SpriteLibrary sprites;
        sprites.initialize(target);
        SDL_SetRenderDrawColor(target, 12, 34, 56, 255);
        REQUIRE(SDL_RenderClear(target));
        for (const SceneObject& object : withHotspots.scenery) {
            EntityRenderer::drawObject(target, sprites, object, nullptr, {0.0F, 0.0F}, 1.0F);
        }
        SDL_Surface* frame = SDL_RenderReadPixels(target, nullptr);
        REQUIRE(frame);
        for (const SceneObject& object : withHotspots.scenery) {
            INFO(object.id);
            // Inside, and on the outline the placeholder draws.
            expectColor(pixel(frame, static_cast<int>(object.bounds.x + object.bounds.w * 0.5F),
                              static_cast<int>(object.bounds.y + object.bounds.h * 0.5F)),
                        12, 34, 56);
            expectColor(pixel(frame, static_cast<int>(object.bounds.x),
                              static_cast<int>(object.bounds.y)),
                        12, 34, 56);
        }
        SDL_DestroySurface(frame);
    }

    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// M2-09 (D8): frames of a room with painted layers, drawn headless from a sheet written by
// writeSheetPng (each layer cuts one 4x4 frame, so it is one flat colour). The room without
// layers is testBackdropPixelsWithoutLayers (M2-02), unchanged; missing layer art is in
// testRoomWithMissingArtStillRuns.
TEST_CASE("testBackLayerReplacesBackdrop") {
    const TempDirectory testDirectory("pointclick-layers");
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    writeSheetPng(testDirectory.path());
    SDL_Window* window = SDL_CreateWindow("Back layer test", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    Renderer renderer;
    REQUIRE(renderer.initialize(window));
    // The player's PNGs are not in this folder: it draws as the checkerboard around its feet
    // (640, 360), clear of every sample below.
    renderer.setSpriteRoot(testDirectory.path());
    const auto layerOfFrame = [](const std::string& id, const int frame, const LayerPlane plane) {
        RoomLayer layer;
        layer.id = id;
        layer.plane = plane;
        layer.image = {.file = "sheet.png",
                       .frameWidth = 4,
                       .frameHeight = 4,
                       .columns = 2,
                       .firstFrame = frame,
                       .marginX = 1,
                       .marginY = 1,
                       .spacingX = 1,
                       .spacingY = 1};
        return layer;
    };
    const auto renderRoom = [&](const Room& room) {
        REQUIRE(room.validationError().empty());
        const Game game(room);
        REQUIRE((game.scene().camera().position().x == 0.0F
                 && game.scene().camera().position().y == 0.0F));
        renderer.render(game, 1.0F);
        SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
        REQUIRE((frame && frame->w == 1280 && frame->h == 720));
        return frame;
    };
    const auto expectAt = [](SDL_Surface* frame, const SDL_Point at, const SDL_Color expected) {
        const SDL_Color actual = pixel(frame, at.x, at.y);
        INFO("pixel " << at.x << "," << at.y << " = " << int(actual.r) << "," << int(actual.g)
                      << "," << int(actual.b));
        expectColor(actual, expected.r, expected.g, expected.b);
    };
    Room room;
    room.id = "layered";
    room.playerAnimations = sharedPlayerArt();

    // (b) One room-sized `back` layer: where the placeholder had wall, floor, the ray at
    // x = 640 and the 0.62 guide, the frame has the PNG's colour (frame 0, red).
    room.layers = {layerOfFrame("ground", 0, LayerPlane::back)};
    SDL_Surface* full = renderRoom(room);
    for (const SDL_Point at : {SDL_Point{640, 100}, SDL_Point{700, 520}, SDL_Point{640, 500},
                               SDL_Point{670, 449}, SDL_Point{100, 280}}) {
        expectAt(full, at, colors[0]);
    }
    SDL_DestroySurface(full);

    // (d) A layer over the left half only (frame 2, blue): the right half keeps the Renderer's
    // clear colour, with no wall, floor or guide from the procedural backdrop.
    constexpr SDL_Color clear{8, 10, 16, 255};
    RoomLayer half = layerOfFrame("half", 2, LayerPlane::back);
    half.size = {640.0F, 720.0F};
    room.layers = {half};
    SDL_Surface* halfFrame = renderRoom(room);
    for (const SDL_Point at : {SDL_Point{320, 100}, SDL_Point{320, 520}, SDL_Point{600, 449}}) {
        expectAt(halfFrame, at, colors[2]);
    }
    for (const SDL_Point at : {SDL_Point{960, 100}, SDL_Point{740, 280}, SDL_Point{960, 520},
                               SDL_Point{1000, 449}, SDL_Point{1270, 710}}) {
        expectAt(halfFrame, at, clear);
    }
    SDL_DestroySurface(halfFrame);

    // D8 looks only at `back`: a room whose only layer is `front` keeps the procedural wall
    // and floor (the layer sits in a corner, away from the samples).
    RoomLayer corner = layerOfFrame("corner", 0, LayerPlane::front);
    corner.size = {100.0F, 100.0F};
    room.layers = {corner};
    SDL_Surface* frontOnly = renderRoom(room);
    expectAt(frontOnly, {640, 100}, {171, 62, 67, 255});
    expectAt(frontOnly, {700, 520}, {42, 102, 175, 255});
    SDL_DestroySurface(frontOnly);

    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// A 64x32 strip of one opaque colour with a white mark at columns 20..23, the reference the
// parallax and front-layer frames look for. Layers draw it 1:1 and pixelated, so the mark
// lands on whole pixels wherever the camera puts it.
constexpr SDL_Color markStripColor{60, 60, 200, 255};
constexpr int markColumn = 20;

void writeMarkStripPng(const std::filesystem::path& directory) {
    SDL_Surface* strip = SDL_CreateSurface(64, 32, SDL_PIXELFORMAT_RGBA32);
    REQUIRE(strip);
    REQUIRE(SDL_FillSurfaceRect(
            strip, nullptr,
            SDL_MapSurfaceRGBA(strip, markStripColor.r, markStripColor.g, markStripColor.b, 255)));
    const SDL_Rect mark{markColumn, 0, 4, 32};
    REQUIRE(SDL_FillSurfaceRect(strip, &mark, SDL_MapSurfaceRGBA(strip, 255, 255, 255, 255)));
    const auto file = directory / "mark.png";
    REQUIRE(SDL_SavePNG(strip, file.string().c_str()));
    SDL_DestroySurface(strip);
}

// The first screen column of row y with the white mark, or -1.
int firstWhiteColumn(SDL_Surface* frame, const int y) {
    for (int x = 0; x < frame->w; ++x) {
        const SDL_Color color = pixel(frame, x, y);
        if (color.r == 255 && color.g == 255 && color.b == 255) return x;
    }
    return -1;
}

// M2-11 (D7): parallax in a headless frame. Three `back` strips of mark.png sit at the same room
// x in separate rows, with factors 1, 0.5 and 0. With the camera 400 px into the room the mark of
// each moves 400, 200 and 0 px; mid-step, every alpha places them with the same
// Camera::interpolatedPosition the world uses.
TEST_CASE("testLayerParallaxPixels") {
    const TempDirectory testDirectory("pointclick-parallax");
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    writeMarkStripPng(testDirectory.path());
    SDL_Window* window = SDL_CreateWindow("Parallax test", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    Renderer renderer;
    REQUIRE(renderer.initialize(window));
    // No player PNG here: the player is the checkerboard around its feet, above every strip.
    renderer.setSpriteRoot(testDirectory.path());

    struct Strip {
        const char* id;
        float factor;
        int row; // screen row through the middle of the strip (its y is fixed: camera y is 0)
    };
    constexpr Strip strips[]{{"near", 1.0F, 436}, {"mid", 0.5F, 516}, {"far", 0.0F, 596}};
    constexpr float stripX = 600.0F;
    Room room;
    room.id = "parallax";
    room.width = 2560.0F;
    room.playerAnimations = sharedPlayerArt();
    for (const Strip& strip : strips) {
        RoomLayer layer;
        layer.id = strip.id;
        layer.image = {.file = "mark.png", .pixelated = true};
        layer.position = {stripX, static_cast<float>(strip.row - 16)};
        layer.size = {64.0F, 32.0F};
        layer.scrollFactor = {strip.factor, strip.factor};
        room.layers.push_back(layer);
    }
    REQUIRE(room.validationError().empty());

    // Renders the frame and checks each strip's mark against the camera offset at that alpha.
    const auto expectMarks = [&](const Game& game, const float alpha) {
        const SDL_FPoint camera = game.scene().camera().interpolatedPosition(alpha);
        const SDL_FRect player = EntityRenderer::playerRect(
                game.scene().room(), game.scene().player(),
                game.scene().player().interpolatedFeet(alpha), camera);
        REQUIRE(player.y + player.h < static_cast<float>(strips[0].row - 16));
        renderer.render(game, alpha);
        SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
        REQUIRE((frame && frame->w == 1280 && frame->h == 720));
        for (const Strip& strip : strips) {
            const float expected = stripX + static_cast<float>(markColumn)
                                   - camera.x * strip.factor;
            const int found = firstWhiteColumn(frame, strip.row);
            INFO(strip.id << " alpha " << alpha << " camera " << camera.x << ": mark at " << found
                          << ", expected " << expected);
            REQUIRE(std::abs(static_cast<float>(found) - expected) <= 1.0F);
            // The strip's own colour right after the mark: the PNG, not the clear colour.
            const SDL_Color body = pixel(frame, found + 8, strip.row);
            expectColor(body, markStripColor.r, markStripColor.g, markStripColor.b);
        }
        SDL_DestroySurface(frame);
    };
    const auto markAt = [&](const Game& game, const int row) {
        renderer.render(game, 1.0F);
        SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
        REQUIRE(frame);
        const int found = firstWhiteColumn(frame, row);
        SDL_DestroySurface(frame);
        return found;
    };

    // Camera at 0 (player at 640): the three marks share the column 620.
    room.playerStart = {640.0F, 360.0F};
    const Game atStart(room);
    REQUIRE(atStart.scene().camera().position().x == 0.0F);
    expectMarks(atStart, 1.0F);
    for (const Strip& strip : strips) REQUIRE(markAt(atStart, strip.row) == 620);

    // Camera at 400 (player at 1040): factor 1 moved 400, 0.5 moved 200, 0 stayed.
    room.playerStart = {1040.0F, 360.0F};
    Game moved(room);
    REQUIRE(moved.scene().camera().position().x == 400.0F);
    expectMarks(moved, 1.0F);
    REQUIRE(markAt(moved, strips[0].row) == 220);
    REQUIRE(markAt(moved, strips[1].row) == 420);
    REQUIRE(markAt(moved, strips[2].row) == 620);

    // Mid-step: the player walks right and the camera trails it, so the previous and current
    // positions differ. alpha 0 is the previous offset (400), alpha 1 the current one, and 0.5
    // sits between; the layers follow the interpolated camera exactly like the world.
    moved.onClick({1200.0F, 360.0F});
    moved.tick(0.25F);
    REQUIRE(moved.scene().player().moving());
    const float previous = moved.scene().camera().interpolatedPosition(0.0F).x;
    const float current = moved.scene().camera().interpolatedPosition(1.0F).x;
    REQUIRE(previous == 400.0F);
    REQUIRE(current - previous >= 8.0F);
    for (const float alpha : {0.0F, 0.5F, 1.0F}) expectMarks(moved, alpha);

    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// M2-12: draw order background -> objects and player by depth -> `front` layers. A room-sized
// `back` layer (red, frame 0 of the sheet) sits under the player and a `front` band (yellow,
// frame 3) runs across the top of the player's body. The player is the checkerboard (no PNG in
// the folder), purple in its top-left tile: under the band the frame is yellow, below the band
// the player shows over the red background. Checked at two points of a walk.
TEST_CASE("testFrontLayerOverPlayer") {
    const TempDirectory testDirectory("pointclick-front");
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    writeSheetPng(testDirectory.path());
    SDL_Window* window = SDL_CreateWindow("Front layer test", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    Renderer renderer;
    REQUIRE(renderer.initialize(window));
    renderer.setSpriteRoot(testDirectory.path());
    const auto layerOfFrame = [](const std::string& id, const int frame, const LayerPlane plane) {
        RoomLayer layer;
        layer.id = id;
        layer.plane = plane;
        layer.image = {.file = "sheet.png",
                       .frameWidth = 4,
                       .frameHeight = 4,
                       .columns = 2,
                       .firstFrame = frame,
                       .marginX = 1,
                       .marginY = 1,
                       .spacingX = 1,
                       .spacingY = 1};
        return layer;
    };
    constexpr SDL_Color purple{145, 0, 190, 255};
    const SDL_Color red = colors[0];
    const SDL_Color yellow = colors[3];
    const auto expectAt = [](SDL_Surface* frame, const SDL_FPoint at, const SDL_Color expected) {
        const SDL_Color actual = pixel(frame, static_cast<int>(at.x), static_cast<int>(at.y));
        INFO("pixel " << at.x << "," << at.y << " = " << int(actual.r) << "," << int(actual.g)
                      << "," << int(actual.b));
        expectColor(actual, expected.r, expected.g, expected.b);
    };

    Room room;
    room.id = "front";
    room.playerAnimations = sharedPlayerArt();
    room.playerStart = {300.0F, 500.0F};
    // The band ends 30 px below the top of the standing player: about two and a half tiles of
    // its checkerboard are under it.
    const SDL_FRect standing = [&] {
        const Game probe(room);
        return EntityRenderer::playerRect(probe.scene().room(), probe.scene().player(),
                                          probe.scene().player().feet());
    }();
    const float bandBottom = standing.y + 30.0F;
    RoomLayer band = layerOfFrame("band", 3, LayerPlane::front);
    band.size = {1280.0F, bandBottom};
    room.layers = {layerOfFrame("ground", 0, LayerPlane::back), band};
    REQUIRE(room.validationError().empty());

    Game game(room);
    game.onClick({1000.0F, 500.0F});
    float lastFeetX = game.scene().player().feet().x;
    for (const float step : {0.5F, 1.5F}) {
        game.tick(step);
        REQUIRE(game.scene().player().moving());
        const SDL_FPoint feet = game.scene().player().interpolatedFeet(1.0F);
        REQUIRE(feet.x - lastFeetX > 50.0F);
        lastFeetX = feet.x;
        REQUIRE(game.scene().camera().position().x == 0.0F);
        const SDL_FRect player = EntityRenderer::playerRect(game.scene().room(),
                                                            game.scene().player(), feet);
        REQUIRE(player.y + 6.0F < bandBottom);
        // The first even row of tiles wholly below the band: purple in its first column.
        int row = 0;
        while (player.y + 12.0F * static_cast<float>(row) < bandBottom + 1.0F) row += 2;
        const float belowBand = player.y + 12.0F * static_cast<float>(row) + 6.0F;
        REQUIRE(belowBand < player.y + player.h);

        renderer.render(game, 1.0F);
        SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
        REQUIRE((frame && frame->w == 1280 && frame->h == 720));
        INFO("player at " << feet.x << "," << feet.y << ", rect " << player.x << "," << player.y
                          << " " << player.w << "x" << player.h);
        // Over the player's top-left (purple) tile, the front band wins.
        expectAt(frame, {player.x + 6.0F, player.y + 6.0F}, yellow);
        // Below the band, the player is drawn over the back layer...
        expectAt(frame, {player.x + 6.0F, belowBand}, purple);
        // ...which shows beside it, and the band covers the room away from the player too.
        expectAt(frame, {player.x - 20.0F, belowBand}, red);
        expectAt(frame, {player.x - 20.0F, player.y + 6.0F}, yellow);
        SDL_DestroySurface(frame);
    }

    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// M2-13: LayerRenderer skips a layer whose rect on the screen (layerRect, camera included) does
// not cross the viewport. Every layer here points at a missing PNG: drawing one asks the
// SpriteLibrary for the file (cachedImageCount grows) and paints the checkerboard, so a skipped
// layer leaves both the count and the frame untouched.
TEST_CASE("testLayerCulling") {
    const TempDirectory testDirectory("pointclick-culling");
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Surface* output = SDL_CreateSurface(World::width, World::height, SDL_PIXELFORMAT_RGBA32);
    REQUIRE(output);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(output);
    REQUIRE(renderer);
    SpriteLibrary sprites;
    sprites.initialize(renderer);
    sprites.setRoot(testDirectory.path());
    constexpr SDL_Color clear{0, 0, 0, 255};
    const auto purpleCount = [&] {
        int count = 0;
        for (int y = 0; y < output->h; y += 3) {
            for (int x = 0; x < output->w; x += 3) {
                const SDL_Color color = pixel(output, x, y);
                if (color.r == 145 && color.g == 0 && color.b == 190) ++count;
            }
        }
        return count;
    };
    const auto drawRoom = [&](const Room& room, const SDL_FPoint camera) {
        REQUIRE(room.validationError().empty());
        SDL_SetRenderDrawColor(renderer, clear.r, clear.g, clear.b, 255);
        SDL_RenderClear(renderer);
        for (const LayerPlane plane : {LayerPlane::back, LayerPlane::front}) {
            LayerRenderer::draw(renderer, sprites, room, plane, camera);
        }
        SDL_RenderPresent(renderer);
    };
    const auto missingLayer = [](const std::string& id, const SDL_FRect at,
                                 const LayerPlane plane = LayerPlane::back) {
        RoomLayer layer;
        layer.id = id;
        layer.plane = plane;
        layer.image.file = id + ".png";
        layer.position = {at.x, at.y};
        layer.size = {at.w, at.h};
        return layer;
    };
    Room room;
    room.width = 2560.0F;
    room.playerAnimations = sharedPlayerArt();

    // Wholly off the screen on each side, one of them only touching the right edge, and a
    // `front` one: none is drawn, so no file is asked for and no checkerboard appears.
    room.layers = {
        missingLayer("left", {-300.0F, 100.0F, 300.0F, 200.0F}),
        missingLayer("right", {1280.0F, 100.0F, 300.0F, 200.0F}),
        missingLayer("above", {200.0F, -250.0F, 300.0F, 250.0F}),
        missingLayer("below", {200.0F, 720.0F, 300.0F, 200.0F}),
        missingLayer("beyond", {1500.0F, 0.0F, 300.0F, 720.0F}, LayerPlane::front),
    };
    drawRoom(room, {0.0F, 0.0F});
    REQUIRE(sprites.cachedImageCount() == 0);
    REQUIRE(purpleCount() == 0);

    // A layer crossing the right edge still draws: its checkerboard starts at its corner.
    room.layers.push_back(missingLayer("edge", {1200.0F, 300.0F, 200.0F, 100.0F}));
    drawRoom(room, {0.0F, 0.0F});
    REQUIRE(sprites.cachedImageCount() == 1);
    expectColor(pixel(output, 1206, 306), 145, 0, 190);
    expectColor(pixel(output, 1218, 306), 10, 7, 17);
    expectColor(pixel(output, 1190, 306), clear.r, clear.g, clear.b);

    // The test is on the rect after the camera: with the camera at 400, "right" (room x 1280)
    // lands at 880 and "beyond" (room x 1500, front) at 1100, so both draw now; "edge" moved to
    // 800 and still draws; left, above and below stay out.
    drawRoom(room, {400.0F, 0.0F});
    REQUIRE(sprites.cachedImageCount() == 3);
    expectColor(pixel(output, 886, 106), 145, 0, 190);
    expectColor(pixel(output, 1106, 6), 145, 0, 190);
    expectColor(pixel(output, 806, 306), 145, 0, 190);
    expectColor(pixel(output, 100, 150), clear.r, clear.g, clear.b);

    sprites.clear();
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(output);
    SDL_Quit();
}

// F3: the door playground, played from the shipped files and drawn headless. The twin door uses
// the same sheet as the first with flip_x, so the blue hinge post that sits on the left of the
// first door is on the right of the twin, both closed and open.
TEST_CASE("testDoorPlaygroundFlipPixels") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("Door playground", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    Renderer renderer;
    REQUIRE(renderer.initialize(window));
    renderer.setSpriteRoot(std::filesystem::path(POINTCLICK_SOURCE_DIR) / "assets/sprites");

    constexpr SDL_Color hinge{40, 60, 200, 255};
    constexpr SDL_Color doorway{25, 25, 40, 255};
    WalkthroughDriver play("door", "entry");
    const SceneObject& door = *play.game().scene().room().findObject("door");
    const SceneObject& twin = *play.game().scene().room().findObject("door_twin");
    // Eight pixels in from each side, halfway up: clear of the player, who stands at the base.
    const auto sample = [&](const SceneObject& object, const bool rightSide) {
        const auto x = static_cast<int>(object.bounds.x
                                        + (rightSide ? object.bounds.w - 8.0F : 8.0F));
        const auto y = static_cast<int>(object.bounds.y + object.bounds.h * 0.5F);
        renderer.render(play.game(), 1.0F);
        SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
        REQUIRE(frame);
        const SDL_Color color = pixel(frame, x, y);
        SDL_DestroySurface(frame);
        return color;
    };
    const auto expectSide = [&](const SceneObject& object, const bool rightSide,
                                const SDL_Color expected) {
        const SDL_Color color = sample(object, rightSide);
        const std::string where = object.id + (rightSide ? " right side got " : " left side got ")
                                  + std::to_string(color.r) + "," + std::to_string(color.g) + ","
                                  + std::to_string(color.b);
        INFO(where);
        expectColor(color, expected.r, expected.g, expected.b);
    };

    // Closed: wood in the middle, the hinge post on the first door's left and the twin's right.
    expectSide(door, false, hinge);
    expectSide(twin, true, hinge);

    // Open (the last frame of the sheet): the leaf is swung away, the doorway shows behind it.
    play.clickObject("door").settle().advance(15.0F);
    play.clickObject("door_twin").settle().advance(15.0F); // the line is gone from the screen
    REQUIRE(!play.game().scene().floatingText().isVisible());
    play.expectObjectAnimation("door", "open", true)
            .expectObjectAnimation("door_twin", "open", true);
    expectSide(door, false, hinge);
    expectSide(door, true, doorway);
    expectSide(twin, true, hinge);
    expectSide(twin, false, doorway);

    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// Renderer::addUi: the UiLayer decides who covers whom, whatever the registration order; the tools'
// overlays stay under the cursor. An object with `visible = 0` draws nothing until it is shown.
TEST_CASE("testUiPainterLayers") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("UI layers", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    Renderer renderer;
    REQUIRE(renderer.initialize(window));

    // Columns of 20 px: each painter covers its own and every one to its left, so column i shows
    // the topmost of the painters i and up.
    const auto fill = [](SDL_Renderer* target, const int columns, const Uint8 red) {
        SDL_SetRenderDrawColor(target, red, 0, 0, 255);
        const SDL_FRect rect{0.0F, 0.0F, 20.0F * static_cast<float>(columns), 20.0F};
        SDL_RenderFillRect(target, &rect);
    };
    struct Painter final : UiPainter {
        Painter(int count, Uint8 value, void (*paint)(SDL_Renderer*, int, Uint8))
                : columns(count), red(value), fill(paint) {}
        void draw(const UiFrame& frame) const override { fill(frame.renderer, columns, red); }
        int columns;
        Uint8 red;
        void (*fill)(SDL_Renderer*, int, Uint8);
    };
    struct Overlay final : RenderOverlay {
        explicit Overlay(void (*paint)(SDL_Renderer*, int, Uint8)) : fill(paint) {}
        void draw(SDL_Renderer* target, const Game&, float) const override { fill(target, 2, 40); }
        void (*fill)(SDL_Renderer*, int, Uint8);
    };
    const Painter hud(5, 10, fill);
    const Painter firstMenu(4, 20, fill);
    const Painter secondMenu(3, 30, fill);
    const Overlay tools(fill);
    const Painter cursor(1, 50, fill);
    renderer.addUi(UiLayer::cursor, &cursor);
    renderer.addUi(UiLayer::menu, &firstMenu);
    renderer.addOverlay(&tools);
    renderer.addUi(UiLayer::hud, &hud);
    renderer.addUi(UiLayer::menu, &secondMenu);
    renderer.addUi(UiLayer::menu, nullptr);
    InputSystem input;
    const GamepadCursorRenderer gamepadCursor(input);
    renderer.addUi(UiLayer::cursor, &gamepadCursor);

    Room room = RoomPresets::firstRoom();
    room.scenery = {{{600.0F, 380.0F, 100.0F, 100.0F},
                     {1, 200, 3, 255},
                     SceneObjectType::decoration,
                     {},
                     "gem",
                     {},
                     "idle"}};
    room.scenery[0].visible = false;
    Game game(room);
    const auto pixels = [&](const std::initializer_list<SDL_Point> points) {
        renderer.render(game, 1.0F);
        SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
        REQUIRE(frame);
        std::vector<SDL_Color> samples;
        for (const SDL_Point point : points) {
            SDL_Color color{};
            REQUIRE(SDL_ReadSurfacePixel(frame, point.x, point.y, &color.r, &color.g, &color.b,
                                         &color.a));
            samples.push_back(color);
        }
        SDL_DestroySurface(frame);
        return samples;
    };
    const auto columns = pixels({{10, 10}, {30, 10}, {50, 10}, {70, 10}, {90, 10}});
    REQUIRE(columns[0].r == 50); // cursor, over the tools
    REQUIRE(columns[1].r == 40); // tools, over the menus
    REQUIRE(columns[2].r == 30); // the menu registered last
    REQUIRE(columns[3].r == 20);
    REQUIRE(columns[4].r == 10); // hud

    // The gamepad's cursor draws only while the gamepad is the active device.
    const auto isCursor = [](const SDL_Color color) {
        return color.r == 255 && color.g == 240 && color.b == 168;
    };
    input.setCursorViewport({300.0F, 100.0F});
    REQUIRE(!isCursor(pixels({{294, 100}})[0]));
    SDL_Event press{};
    press.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    press.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
    (void)input.translateEvent(press);
    REQUIRE(isCursor(pixels({{294, 100}})[0]));

    const auto isGem = [](const SDL_Color color) { return color.r == 1 && color.g == 200; };
    REQUIRE(!isGem(pixels({{650, 430}})[0]));
    game.changeSession(
            [](SessionState& session) { session.setObjectVisible("first", "gem", true); });
    REQUIRE(isGem(pixels({{650, 430}})[0]));

    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// M2-29: the `stage` art is indexed PNG (palette + tRNS, 4 bits a pixel) drawn 4x larger than
// the file, so the script's uncompressed blocks stay small in Git. SDL_LoadPNG has to keep the
// clear index clear (a colour-keyed surface) and draw an opaque palette (an INDEX8 texture).
// Samples are in drawn units, the numbers of scripts/make_playground_art.py.
TEST_CASE("testIndexedStageArt") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Surface* output = SDL_CreateSurface(2560, 720, SDL_PIXELFORMAT_RGBA32);
    REQUIRE(output);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(output);
    REQUIRE(renderer);
    SpriteLibrary sprites;
    sprites.initialize(renderer);
    sprites.setRoot(std::filesystem::path(POINTCLICK_SOURCE_DIR) / "assets/sprites");
    struct Sample {
        int x;
        int y;
        SDL_Color color;
    };
    // Not in the art, nor the black of the clear palette entry: a lost tRNS shows up as black.
    constexpr SDL_Color clear{1, 2, 3, 255};
    const auto expectArt = [&](const char* file, const float width, const float height,
                               const std::initializer_list<Sample> samples) {
        SDL_SetRenderDrawColor(renderer, clear.r, clear.g, clear.b, clear.a);
        SDL_RenderClear(renderer);
        REQUIRE(sprites.draw(SpriteClip{.file = file}, {0, 0, width, height}, 0));
        SDL_RenderPresent(renderer);
        for (const Sample& sample : samples) {
            const SDL_Color color = pixel(output, sample.x, sample.y);
            INFO(std::string(file) << " at " << sample.x << "," << sample.y << " = " << int(color.r)
                                   << "," << int(color.g) << "," << int(color.b));
            expectColor(color, sample.color.r, sample.color.g, sample.color.b);
        }
    };
    // Opaque palette: a band at the top, mark 1 (16 long) hanging from it, the last band.
    expectArt("cenario/stage_sky.png", 1600, 720,
              {{64, 20, {214, 92, 70, 255}},
               {132, 4, {120, 36, 44, 255}},
               {64, 400, {250, 216, 160, 255}}});
    // One clear index: above a hilltop, the hill, mark 1 rising from the horizon (y 280).
    expectArt(
            "cenario/stage_hills.png", 1920, 720,
            {{240, 100, clear}, {240, 200, {104, 122, 70, 255}}, {132, 270, {186, 200, 120, 255}}});
    // Clear above the horizon, the far floor band, the glass of the painted window.
    expectArt("cenario/stage_ground.png", 2560, 720,
              {{1000, 100, clear},
               {1000, 300, {140, 104, 66, 255}},
               {420, 80, {156, 206, 196, 255}}});
    expectArt("cenario/stage_foliage.png", 2560, 720,
              {{100, 600, clear}, {320, 620, {58, 128, 60, 255}}});
    // Clear beside the shaft and under the baseline (296 of 300).
    expectArt("cenario/stage_pillar.png", 96, 300,
              {{4, 100, clear}, {20, 100, {222, 214, 196, 255}}, {48, 298, clear}});

    sprites.clear();
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(output);
    SDL_Quit();
}

// M2-32: the shipped `stage` room, drawn headless from its real files. The numbers below are the
// ones of scripts/make_playground_art.py and docs/ROADMAP_M2.md (M2-29/M2-30), written out here
// on purpose: read from the room, a wrong factor there would move the expectation along with it.
TEST_CASE("testStagePixels") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("Stage pixels", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    Renderer renderer;
    REQUIRE(renderer.initialize(window));

    RoomLibrary library;
    std::string error;
    REQUIRE(library.open(std::filesystem::path(POINTCLICK_SOURCE_DIR) / "assets/rooms", error));
    renderer.setSpriteRoot(library.spritesDirectory());
    const RoomLoadResult loaded = library.loadRoom("stage.room");
    INFO(loaded.error);
    REQUIRE(loaded.room);
    const Room& stage = *loaded.room;

    // One frame of `room` with the player standing at `feet`, a place it can really stand on (a
    // blocked start would be moved to the nearest free one), and the camera where it should be.
    const auto renderAt = [&](Room room, const SDL_FPoint feet, const float cameraX) {
        room.playerStart = feet;
        const Game game(std::move(room));
        const SDL_FPoint standing = game.scene().player().feet();
        INFO("feet asked " << feet.x << "," << feet.y << ", got " << standing.x << ","
                           << standing.y);
        REQUIRE((standing.x == feet.x && standing.y == feet.y));
        REQUIRE(game.scene().camera().position().x == cameraX);
        renderer.render(game, 1.0F);
        SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
        REQUIRE((frame && frame->w == 1280 && frame->h == 720));
        return frame;
    };
    const auto same = [](const SDL_Color a, const SDL_Color b) {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    };
    const auto text = [](const SDL_Color color) {
        return std::to_string(color.r) + "," + std::to_string(color.g) + ","
               + std::to_string(color.b);
    };
    // The opaque blues of player_*.png, which the stage art never uses (RESERVED in the script).
    const auto isPlayer = [&](const SDL_Color color) {
        constexpr SDL_Color blues[]{
            {12, 54, 87, 255}, {61, 127, 178, 255}, {134, 171, 200, 255}, {190, 213, 231, 255}};
        return std::ranges::any_of(blues, [&](const SDL_Color blue) { return same(color, blue); });
    };

    // 1. Parallax. Mark k starts at x = 128k of its layer, 8 wide and 8(k + 1) long, so it lands
    // on the screen at 128k - camera * factor. The shifts at the end of the room (256, 640, 1280)
    // are all multiples of 128, so a wrong factor can still leave some mark on the expected
    // column (0.3 for the sky does): the length is what tells which mark it is.
    struct Ruler {
        const char* id;
        float factor;
        int baseY;  // the edge the marks start from
        int growth; // 1: hanging down from it, -1: rising from it
        SDL_Color color;
    };
    constexpr Ruler sky{"sky", 0.2F, 0, 1, {120, 36, 44, 255}};
    constexpr Ruler hills{"hills", 0.5F, 280, -1, {186, 200, 120, 255}};
    constexpr Ruler ground{"ground", 1.0F, 720, -1, {64, 40, 24, 255}};
    const auto expectMark = [&](SDL_Surface* frame, const float cameraX, const Ruler& ruler,
                                const int k) {
        const int left = static_cast<int>(
                std::lround(static_cast<float>(128 * k) - cameraX * ruler.factor));
        const int length = 8 * (k + 1);
        const auto isMark = [&](const int x, const int along) {
            const int y = ruler.growth > 0 ? ruler.baseY + along : ruler.baseY - 1 - along;
            return same(pixel(frame, x, y), ruler.color);
        };
        INFO(std::string(ruler.id) << " mark " << k << " with the camera at " << cameraX
                                   << ": expected at x " << left << ", " << length << " long");
        // Column: the middle of the mark, and 4 px out of it on both sides.
        CHECK(isMark(left + 4, length / 2));
        CHECK(!isMark(left - 4, length / 2));
        CHECK(!isMark(left + 12, length / 2));
        // Length: 4 px before and after its end. The neighbours differ by 8.
        CHECK(isMark(left + 4, length - 4));
        CHECK(!isMark(left + 4, length + 4));
    };
    // The bushes (front, 1.3) have no ruler: the left edge of their dark foot says where they are.
    const auto expectBush = [&](SDL_Surface* frame, const float cameraX, const int layerX) {
        constexpr SDL_Color leafDark{38, 92, 46, 255};
        const int left = static_cast<int>(std::lround(static_cast<float>(layerX) - cameraX * 1.3F));
        INFO("bush " << layerX << " with the camera at " << cameraX << ": expected at x " << left);
        CHECK(same(pixel(frame, left + 4, 704), leafDark));
        CHECK(!same(pixel(frame, left - 4, 704), leafDark));
    };
    // Marks clear of the wall (x 360 to 600), the pillar, the bushes and the player, who stands on
    // the two spawns. Sky 7 and hills 6 are on both frames: 896 -> 640 and 768 -> 128.
    SDL_Surface* start = renderAt(stage, {160.0F, 450.0F}, 0.0F);
    for (const int k : {2, 7}) expectMark(start, 0.0F, sky, k);
    for (const int k : {1, 6}) expectMark(start, 0.0F, hills, k);
    for (const int k : {1, 6}) expectMark(start, 0.0F, ground, k);
    expectBush(start, 0.0F, 224);
    SDL_DestroySurface(start);
    SDL_Surface* end = renderAt(stage, {2400.0F, 450.0F}, 1280.0F);
    for (const int k : {7, 11}) expectMark(end, 1280.0F, sky, k);
    for (const int k : {6, 11}) expectMark(end, 1280.0F, hills, k);
    for (const int k : {13, 18}) expectMark(end, 1280.0F, ground, k);
    expectBush(end, 1280.0F, 1760);
    SDL_DestroySurface(end);

    // 2. Foliage over the player: feet inside a bush, first with the camera at 0 and then at 360,
    // where the bush of layer x 992 is on the screen from 524 (992 - 1.3 * 360). The sample is on
    // the player's sleeve; the same frame without the layer shows the player there.
    constexpr SDL_Color leaf{58, 128, 60, 255};
    Room bare = stage;
    REQUIRE(std::erase_if(bare.layers, [](const RoomLayer& layer) { return layer.id == "foliage"; })
            == 1);
    struct InBush {
        SDL_FPoint feet;
        float cameraX;
        int bush;
    };
    for (const InBush& at :
         {InBush{{320.0F, 640.0F}, 0.0F, 224}, InBush{{1000.0F, 640.0F}, 360.0F, 992}}) {
        const int x = static_cast<int>(at.feet.x - at.cameraX) + 10;
        constexpr int y = 600;
        SDL_Surface* covered = renderAt(stage, at.feet, at.cameraX);
        const SDL_Color over = pixel(covered, x, y);
        expectBush(covered, at.cameraX, at.bush);
        SDL_DestroySurface(covered);
        SDL_Surface* uncovered = renderAt(bare, at.feet, at.cameraX);
        const SDL_Color under = pixel(uncovered, x, y);
        SDL_DestroySurface(uncovered);
        INFO("pixel " << x << "," << y << ": " << text(over) << " with the foliage, " << text(under)
                      << " without it");
        CHECK(same(over, leaf));
        CHECK(isPlayer(under));
    }

    // 3. The pillar by depth (240 + 296 = 536), the camera at 308 in every frame. Samples are in
    // room units, on the plain stone of the shaft (between two flutes) and on a sleeve or the head.
    constexpr SDL_Color stone{222, 214, 196, 255};
    constexpr float pillarCamera = 948.0F - 640.0F;
    Room open = stage;
    REQUIRE(std::erase_if(open.scenery,
                          [](const SceneObject& object) { return object.id == "pillar"; })
            == 1);
    const auto atPillar = [&](const Room& room, const float feetY, const int x, const int y) {
        SDL_Surface* frame = renderAt(room, {948.0F, feetY}, pillarCamera);
        const SDL_Color color = pixel(frame, x - static_cast<int>(pillarCamera), y);
        SDL_DestroySurface(frame);
        return color;
    };
    const auto expectStone = [&](const std::string& what, const SDL_Color color) {
        INFO(what << ": " << text(color));
        CHECK(same(color, stone));
    };
    const auto expectPlayer = [&](const std::string& what, const SDL_Color color) {
        INFO(what << ": " << text(color));
        CHECK(isPlayer(color));
    };
    // Where the player can stand: the solid base closes the 32-unit cells from y 480 to 576, so
    // the feet are at 470 (behind) or 580 (in front). The two bodies share no opaque row there,
    // so each pose has its own sample and its own control: the player with no pillar in the room,
    // the pillar with the player somewhere else.
    expectStone("behind, feet at 470", atPillar(stage, 470.0F, 954, 438));
    expectPlayer("feet at 470, no pillar", atPillar(open, 470.0F, 954, 438));
    expectPlayer("in front, feet at 580", atPillar(stage, 580.0F, 954, 509));
    expectStone("the same pixel, feet at 470", atPillar(stage, 470.0F, 954, 509));
    // One pixel, opaque in both, with the feet 2 units above and below 536. Nobody can stand
    // there, so the pillar of this copy has no collision; its art, bounds and baseline are the
    // shipped ones. Without the baseline the depth would be 540 and the pillar would cover 538.
    Room passable = stage;
    const auto pillar = std::ranges::find(passable.scenery, std::string("pillar"),
                                          &SceneObject::id);
    REQUIRE(pillar != passable.scenery.end());
    pillar->type = SceneObjectType::decoration;
    expectStone("feet at 534", atPillar(passable, 534.0F, 954, 497));
    expectPlayer("feet at 538", atPillar(passable, 538.0F, 954, 497));

    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// F8: art the game can run without is a warning, found before any frame.
TEST_CASE("testArtWarnings") {
    const TempDirectory testDirectory("pointclick-sprites");
    const std::filesystem::path& directory = testDirectory.path();
    writeSheetPng(directory);
    // The header reader agrees with a PNG that SDL wrote, and tells missing from unreadable.
    const ArtCheck::PngHeader sheet = ArtCheck::readPngHeader(directory / "sheet.png");
    REQUIRE(sheet.status == ArtCheck::PngStatus::ok);
    REQUIRE((sheet.size.width == 11 && sheet.size.height == 11));
    REQUIRE(ArtCheck::readPngHeader(directory / "nope.png").status == ArtCheck::PngStatus::missing);
    {
        std::ofstream(directory / "text.png", std::ios::binary)
                << "isto nao e um PNG, nem de longe";
    }
    { std::ofstream(directory / "short.png", std::ios::binary) << "\x89PNG"; }
    REQUIRE(ArtCheck::readPngHeader(directory / "text.png").status
            == ArtCheck::PngStatus::unreadable);
    REQUIRE(ArtCheck::readPngHeader(directory / "short.png").status
            == ArtCheck::PngStatus::unreadable);

    // The pure fit check, shared with SpriteLibrary::draw (same cases as testPngRendering).
    const SpriteClip fits{.file = "sheet.png",
                          .frameWidth = 4,
                          .frameHeight = 4,
                          .frames = 4,
                          .columns = 2,
                          .marginX = 1,
                          .marginY = 1,
                          .spacingX = 1,
                          .spacingY = 1};
    SpriteClip tooMany = fits;
    tooMany.frames = 8;
    SpriteClip derived = fits;
    derived.columns = 0;
    REQUIRE((clipFitsImage(fits, 11, 11) && !clipFitsImage(tooMany, 11, 11)));
    REQUIRE((spriteSheetColumns(derived, 11) == 2 && clipFitsImage(derived, 11, 11)));
    REQUIRE((clipFitsImage(fits, 10, 10) && !clipFitsImage(fits, 9, 11)
             && !clipFitsImage(fits, 11, 9)));
    REQUIRE(!clipFitsImage(derived, 3, 11));                       // no column fits
    REQUIRE(clipFitsImage(SpriteClip{.file = "sheet.png"}, 1, 1)); // whole image

    Room room = RoomPresets::firstRoom();
    room.playerAnimations = {
        {"idle", fits}, {"left", fits}, {"right", fits}, {"up", fits}, {"down", fits}};
    room.scenery[0].animations = {{"idle", fits}};
    REQUIRE(room.validationError().empty());
    REQUIRE(ArtCheck::warnings(room, directory).empty());

    const std::string object = room.scenery[0].id;
    room.scenery[0].animations = {{"idle", SpriteClip{.file = "future.png"}},
                                  {"open", SpriteClip{.file = "future.png"}}, // same file: once
                                  {"shut", tooMany},
                                  {"torn", SpriteClip{.file = "text.png"}},
                                  {"void", SpriteClip{}}};
    REQUIRE(room.validationError().empty()); // none of this refuses the room
    const std::vector<ArtWarning> found = ArtCheck::warnings(room, directory);
    REQUIRE((found
             == std::vector<ArtWarning>{
                 {"sprites/future.png", "PNG ausente"},
                 {"sprites/sheet.png", "Corte de " + object + ".shut nao cabe na imagem 11x11"},
                 {"sprites/text.png", "PNG ilegivel"},
                 {"sprites", "Clip " + object + ".void sem arquivo PNG"}}));

    // M2-10: each layer's image is a clip owned by the layer ("<id>.image"), checked after the
    // player and before the objects. A PNG shared with an object still warns once.
    const auto layer = [](const std::string& id, const SpriteClip& image,
                          const LayerPlane plane = LayerPlane::back) {
        RoomLayer made;
        made.id = id;
        made.plane = plane;
        made.image = image;
        return made;
    };
    room.scenery[0].animations = {{"idle", SpriteClip{.file = "future.png"}}};
    room.layers = {layer("painted", SpriteClip{.file = "future.png"}), layer("cut", tooMany),
                   layer("bare", SpriteClip{})};
    REQUIRE(room.validationError().empty());
    REQUIRE((ArtCheck::warnings(room, directory)
             == std::vector<ArtWarning>{
                 {"sprites/future.png", "PNG ausente"},
                 {"sprites/sheet.png", "Corte de cut.image nao cabe na imagem 11x11"},
                 {"sprites", "Clip bare.image sem arquivo PNG"}})); // room-sized: they cover

    // Coverage: only when the room has `back` layers and none covers every camera position.
    room.scenery[0].animations = {{"idle", fits}};
    room.width = 2560.0F;
    RoomLayer sky = layer("sky", fits);
    sky.size = {1500.0F, 720.0F};
    sky.scrollFactor = {0.2F, 0.0F};
    room.layers = {sky};
    REQUIRE(room.validationError().empty());
    const std::string skyShort = "Camada sky nao cobre a tela em todas as posicoes da camera "
                                 "(minimo 1536x720 em 0,0)";
    REQUIRE((ArtCheck::warnings(room, directory)
             == std::vector<ArtWarning>{{"sprites/sheet.png", skyShort}}));
    room.layers.push_back(layer("ground", fits)); // a room-sized `back` covers the screen
    REQUIRE(ArtCheck::warnings(room, directory).empty());
    sky.plane = LayerPlane::front; // a partial foreground is the normal case
    room.layers = {sky};
    REQUIRE(ArtCheck::warnings(room, directory).empty());
    // Faster than the world with no size: it runs past its own end. No file: "sprites".
    RoomLayer near = layer("near", SpriteClip{});
    near.scrollFactor = {1.3F, 1.0F};
    room.layers = {near};
    REQUIRE((ArtCheck::warnings(room, directory)
             == std::vector<ArtWarning>{
                 {"sprites", "Clip near.image sem arquivo PNG"},
                 {"sprites", "Camada near nao cobre a tela em todas as posicoes da camera "
                             "(minimo 2944x720 em 0,0)"}}));

    // Fonts: the list comes from FontLibrary, the files from <assets>/fonts.
    const auto fonts = FontLibrary::files();
    const auto assets = std::filesystem::path(POINTCLICK_SOURCE_DIR) / "assets";
    REQUIRE(ArtCheck::warnings(Room{}, {}, assets / "fonts", fonts).empty());
    const std::vector<ArtWarning> noFonts = ArtCheck::warnings(Room{}, {}, directory, fonts);
    REQUIRE(noFonts.size() == 2); // two files serve the four roles
    REQUIRE((noFonts[0].message == "Fonte ausente" && noFonts[0].file.starts_with("fonts/")));
}

// F8: a room whose art is missing loads as any other and its frame shows the checkerboard.
TEST_CASE("testRoomWithMissingArtStillRuns") {
    RoomLibrary library;
    std::string error;
    REQUIRE(library.open(std::filesystem::path(POINTCLICK_SOURCE_DIR)
                                 / "tests/fixtures/missing_art/rooms",
                         error));
    RoomBundleResult loaded = library.loadBundle(RoomLibrary::startRoomFile);
    REQUIRE((loaded.bundle && loaded.error.empty()));
    // player.png, painted.png (the layer), ghost.png: the layer covers the screen.
    REQUIRE(ArtCheck::warnings(loaded.bundle->room, library.spritesDirectory()).size() == 3);
    REQUIRE(loaded.bundle->room.layers.size() == 1);

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("Missing art test", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    Renderer renderer;
    REQUIRE(renderer.initialize(window));
    renderer.setSpriteRoot(library.spritesDirectory());
    Game game(std::move(loaded.bundle->room));
    game.tick(0.05F);
    renderer.render(game, 1.0F);
    SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
    REQUIRE((frame && frame->w == 1280 && frame->h == 720));
    // M2-09 (c): the fixture's room-sized `back` layer has no PNG. The room loads and runs; the
    // layer draws the checkerboard from the screen's corner in place of the procedural wall.
    expectColor(pixel(frame, 6, 6), 145, 0, 190);
    expectColor(pixel(frame, 18, 6), 10, 7, 17);
    expectColor(pixel(frame, 640, 100), 10, 7, 17); // tile (53, 8): no wall
    // ghost: bounds 600,400 96x96, tiles of 12 px starting purple at its top-left corner. The
    // layer's tile at (606, 406) is dark (50 + 33 is odd), so the purple is the ghost on top.
    expectColor(pixel(frame, 606, 406), 145, 0, 190);
    expectColor(pixel(frame, 618, 406), 10, 7, 17);
    SDL_DestroySurface(frame);
    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// Counts pixels of the speech fill color (250, 236, 170) and of its dark outline in a frame.
struct SpeechPixels {
    int fill = 0;
    int outline = 0;
    SDL_Rect bounds{1280, 720, -1, -1}; // min x, min y, max x, max y of the fill
};

SpeechPixels speechPixels(SDL_Surface* frame) {
    SpeechPixels result;
    for (int y = 0; y < frame->h; ++y) {
        for (int x = 0; x < frame->w; ++x) {
            const SDL_Color c = pixel(frame, x, y);
            if (c.r >= 245 && c.g >= 230 && c.g <= 242 && c.b >= 160 && c.b <= 180) {
                ++result.fill;
                result.bounds.x = std::min(result.bounds.x, x);
                result.bounds.y = std::min(result.bounds.y, y);
                result.bounds.w = std::max(result.bounds.w, x);
                result.bounds.h = std::max(result.bounds.h, y);
            } else if (c.r == 10 && c.g == 12 && c.b == 18) {
                ++result.outline;
            }
        }
    }
    return result;
}

// A long accented line, drawn with the real TTF fonts (and again with the debug-font fallback):
// it shows, wraps inside the viewport and sits above the player.
TEST_CASE("testSpeechUsesTtfText") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("Speech test", 1280, 720, SDL_WINDOW_HIDDEN);
    REQUIRE(window);
    const std::string line = "Encontrei uma chave de latão escondida na caixa azul! Será que "
                             "ela abre a porta do salão? Não custa tentar, já que ninguém viu.";
    const auto render = [&](Renderer& renderer, const bool fonts) {
        Game game(RoomPresets::firstRoom());
        game.setDialogues(RoomDialogues{{DialogueNode{
                "fala", {InteractionEffect::make("say", {line})}, {}}}});
        REQUIRE(game.startDialogue("fala"));
        game.tick(0.016F);
        REQUIRE(game.scene().floatingText().isVisible());
        const TextMetrics& metrics = renderer.textMetrics();
        const float width = metrics.width(FontRole::dialogue, line);
        REQUIRE(width > 1280.0F); // one line would not fit: it must wrap
        if (fonts) {
            // Proportional font: "i" is narrower than "M", unlike the debug font.
            REQUIRE(metrics.width(FontRole::dialogue, "iiii")
                    < metrics.width(FontRole::dialogue, "MMMM"));
            REQUIRE(metrics.lineHeight(FontRole::dialogue) > 30.0F);
        }
        renderer.render(game, 1.0F);
        SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(window), nullptr);
        REQUIRE(frame);
        const SpeechPixels found = speechPixels(frame);
        SDL_DestroySurface(frame);
        REQUIRE((found.fill > 200 && found.outline > 100));
        REQUIRE((found.bounds.x >= 8 && found.bounds.w <= 1272 && found.bounds.y >= 8));
        // Several lines tall, and entirely above the player's feet.
        REQUIRE(static_cast<float>(found.bounds.h - found.bounds.y)
                > metrics.lineHeight(FontRole::dialogue) * 1.5F);
        REQUIRE(static_cast<float>(found.bounds.h) < game.scene().player().feet().y);
    };
    {
        Renderer renderer;
        REQUIRE(renderer.initialize(window));
        renderer.setSpriteRoot(std::filesystem::path(POINTCLICK_SOURCE_DIR) / "assets/sprites");
        REQUIRE(renderer.setFontRoot(std::filesystem::path(POINTCLICK_SOURCE_DIR)
                                     / "assets/fonts"));
        render(renderer, true);
        // Device reset drops the glyph atlases; the next frame draws again.
        renderer.invalidateTextures();
        render(renderer, true);
        renderer.shutdown();
    }
    {
        Renderer renderer;
        REQUIRE(renderer.initialize(window));
        // Missing fonts: logged, the game text falls back to the debug font and still shows.
        REQUIRE(!renderer.setFontRoot(std::filesystem::path(POINTCLICK_SOURCE_DIR) / "no-fonts"));
        render(renderer, false);
        renderer.shutdown();
    }
    SDL_DestroyWindow(window);
    SDL_Quit();
}
