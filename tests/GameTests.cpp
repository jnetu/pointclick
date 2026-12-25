#include "support/RoomPresets.hpp"
#include "content/InteractionFiles.hpp"
#include "content/RoomFiles.hpp"
#include "content/RoomLibrary.hpp"
#include "content/SaveFiles.hpp"
#include "content/TextFormat.hpp"
#include "game/Autosave.hpp"
#include "game/Camera.hpp"
#include "game/Game.hpp"
#include "game/Navigation.hpp"

#include "support/TempDirectory.hpp"

#include <doctest/doctest.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <clocale>
#include <filesystem>
#include <functional>
#include <fstream>
#include <iterator>
#include <limits>
#include <locale>
#include <vector>
#include <variant>
#include <string>
#include <optional>
#include <cmath>

namespace {
// The last room change a finished script asked for, if not drained yet.
std::optional<std::string> requestedRoom(const Game& game) {
    std::optional<std::string> last;
    for (const GameEvent& event : game.pendingEvents()) {
        if (const auto* change = std::get_if<RoomChangeRequested>(&event)) last = change->roomId;
    }
    return last;
}

std::optional<std::string> consumeRequestedRoom(Game& game) {
    std::optional<std::string> requested = requestedRoom(game);
    std::vector<GameEvent> drained;
    game.drainEvents(drained);
    return requested;
}
bool near(const float a, const float b) { return std::abs(a - b) < 0.01F; }

TEST_CASE("testMovementAndRetargeting") {
    Game game(RoomPresets::firstRoom());
    REQUIRE(near(game.scene().player().feet().x, 640.0F));
    REQUIRE(near(game.scene().player().feet().y, 360.0F));

    game.onClick({900.0F, 360.0F});
    game.tick(0.5F);
    REQUIRE(near(game.scene().player().feet().x,
                 640.0F + game.scene().room().speedAt(360.0F) * 0.5F));
    game.onClick({750.0F, 500.0F});
    for (int i = 0; i < 20; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(near(game.scene().player().feet().x, 750.0F));
    REQUIRE(near(game.scene().player().feet().y, 500.0F));
    REQUIRE(!game.scene().player().moving());

    game.onClick({-10.0F, 200.0F});
    REQUIRE(!game.scene().player().moving());
    game.onClick({2.0F, 2.0F});
    REQUIRE(near(game.scene().player().destination().x, 750.0F));
    REQUIRE(near(game.scene().player().destination().y, 500.0F));
    game.onClick({2.0F, game.scene().room().wallBottomY + 1.0F});
    const float expectedY = game.scene().room().walkableTopY;
    REQUIRE(near(game.scene().player().destination().y, expectedY));
    REQUIRE(near(game.scene().player().destination().x,
                 game.scene().room().playerBaseSize.x * game.scene().room().scaleAt(expectedY)
                         * 0.5F));
}

TEST_CASE("testRoomPerspective") {
    Room room = RoomPresets::firstRoom();
    REQUIRE(near(room.scaleAt(room.farDepthY), room.farScale));
    REQUIRE(near(room.scaleAt(room.nearDepthY), room.nearScale));
    REQUIRE(room.scaleAt(360.0F) < room.scaleAt(600.0F));
    REQUIRE(near(room.speedAt(room.farDepthY), room.playerFarSpeed));
    REQUIRE(near(room.speedAt(room.nearDepthY), room.playerNearSpeed));
    REQUIRE(room.speedAt(360.0F) < room.speedAt(600.0F));
    REQUIRE(room.playerBounds({640.0F, 360.0F}).w < room.playerBounds({640.0F, 600.0F}).w);

    room.wallBottomY = 350.0F;
    room.walkableTopY = 370.0F;
    room.farDepthY = 370.0F;
    room.farScale = 0.4F;
    room.nearScale = 2.0F;
    room.playerFarSpeed = 100.0F;
    room.playerNearSpeed = 100.0F;
    room.playerStart = {640.0F, 400.0F};
    Game custom(room);
    custom.onClick({800.0F, 320.0F});
    REQUIRE(!custom.scene().player().moving());
    custom.onClick({800.0F, 400.0F});
    custom.tick(0.5F);
    REQUIRE(custom.scene().player().moving());
    REQUIRE(near(std::hypot(custom.scene().player().feet().x - room.playerStart.x,
                            custom.scene().player().feet().y - room.playerStart.y),
                 50.0F));

    Room nextRoom = RoomPresets::firstRoom();
    nextRoom.playerStart = {300.0F, 620.0F};
    custom.loadRoom(nextRoom);
    REQUIRE(near(custom.scene().player().feet().x, 300.0F));
    REQUIRE(near(custom.scene().player().feet().y, 620.0F));
    REQUIRE(!custom.scene().player().moving());
}

TEST_CASE("testPerspectiveMovementSpeed") {
    Room room = RoomPresets::firstRoom();
    room.scenery.clear();
    room.playerStart = {500.0F, 320.0F};
    Game far(room);
    far.onClick({1000.0F, 320.0F});
    far.tick(0.5F);
    const float farDistance = far.scene().player().feet().x - 500.0F;

    room.playerStart = {500.0F, 650.0F};
    Game nearGame(room);
    nearGame.onClick({1000.0F, 650.0F});
    nearGame.tick(0.5F);
    const float nearDistance = nearGame.scene().player().feet().x - 500.0F;
    REQUIRE(nearDistance > farDistance);
    REQUIRE(near(farDistance, room.speedAt(320.0F) * 0.5F));
    REQUIRE(near(nearDistance, room.speedAt(650.0F) * 0.5F));
}

TEST_CASE("testObstacleRoute") {
    Navigation corner;
    corner.setBlocked(1, 1, true);
    const auto aroundCorner = corner.findPath({31, 33}, {33, 31});
    REQUIRE(aroundCorner.size() > 1);
    REQUIRE(corner.findPath({10, 10}, {10, 720}).empty());
    Navigation navigation;
    for (int row = 8; row <= 13; ++row) {
        navigation.setBlocked(19, row, true);
    }
    const SDL_FPoint start{500.0F, 360.0F};
    const SDL_FPoint goal{750.0F, 360.0F};
    const auto route = navigation.findPath(start, goal);
    REQUIRE(route.size() > 1);
    REQUIRE((near(route.back().x, goal.x) && near(route.back().y, goal.y)));

    SDL_FPoint from = start;
    for (const SDL_FPoint to : route) {
        const float length = std::hypot(to.x - from.x, to.y - from.y);
        const int steps = static_cast<int>(std::ceil(length));
        for (int i = 0; i <= steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            const int column = static_cast<int>((from.x + (to.x - from.x) * t) / Navigation::cellSize);
            const int row = static_cast<int>((from.y + (to.y - from.y) * t) / Navigation::cellSize);
            REQUIRE((column != 19 || row < 8 || row > 13));
        }
        from = to;
    }
    navigation.setBlocked(23, 11, true);
    REQUIRE(navigation.findPath(start, goal).empty());

    Navigation floorOnly;
    floorOnly.setWalkableTop(300.0F);
    for (int row = 9; row <= 14; ++row) {
        floorOnly.setBlocked(19, row, true);
    }
    const auto floorRoute = floorOnly.findPath(start, goal);
    REQUIRE(!floorRoute.empty());
    for (const SDL_FPoint waypoint : floorRoute) {
        REQUIRE(waypoint.y >= 300.0F);
    }
}

TEST_CASE("testSolidObjectFootprint") {
    Room room = RoomPresets::firstRoom();
    REQUIRE(room.scenery[0].type == SceneObjectType::decoration);
    REQUIRE(room.scenery[1].type == SceneObjectType::solid);
    const SceneObject& red = room.scenery[1];
    const SDL_FRect footprint = red.worldCollisionFootprint();
    REQUIRE((footprint.w < red.bounds.w && footprint.h < red.bounds.h));

    Game game(room);
    game.onClick({860.0F, 500.0F}); // The upper visual area is passable.
    REQUIRE(near(game.scene().player().destination().x, 860.0F));
    REQUIRE(near(game.scene().player().destination().y, 500.0F));
    game.onClick({860.0F, 575.0F}); // The solid base snaps to reachable ground.
    const SDL_FPoint snapped = game.scene().player().destination();
    REQUIRE(!SDL_PointInRectFloat(&snapped, &footprint));

    room.playerStart = {730.0F, 575.0F};
    Game detour(room);
    detour.onClick({1050.0F, 575.0F});
    REQUIRE(detour.scene().player().remainingWaypoints() > 1);
    for (int i = 0; i < 100; ++i) {
        detour.tick(0.05F);
        const SDL_FPoint feet = detour.scene().player().feet();
        REQUIRE(!SDL_PointInRectFloat(&feet, &footprint));
    }
    REQUIRE(!detour.scene().player().moving());
    REQUIRE(near(detour.scene().player().feet().x, 1050.0F));
    REQUIRE(near(detour.scene().player().feet().y, 575.0F));
}

TEST_CASE("testStandardRoomCameraFixed") {
    Game game(RoomPresets::firstRoom());
    REQUIRE(game.scene().navigation().columns() == 40);
    REQUIRE(game.scene().navigation().rows() == 23);
    REQUIRE(near(game.scene().camera().position().x, 0.0F));
    REQUIRE(near(game.scene().camera().position().y, 0.0F));

    const SDL_FPoint targets[]{{80.0F, 340.0F}, {1220.0F, 680.0F}, {640.0F, 500.0F}};
    for (const SDL_FPoint target : targets) {
        game.onClick(target);
        for (int i = 0; i < 60; ++i) {
            game.tick(0.05F);
            for (const float alpha : {0.0F, 0.5F, 1.0F}) {
                const SDL_FPoint cam = game.scene().camera().interpolatedPosition(alpha);
                REQUIRE((near(cam.x, 0.0F) && near(cam.y, 0.0F)));
            }
        }
    }
}

TEST_CASE("testPanoramicRoomCameraAndNavigation") {
    Room room = RoomPresets::firstRoom();
    room.id = "panorama";
    room.width = 2560.0F;
    room.height = 720.0F;
    room.vanishingPointX = 1280.0F;
    room.playerStart = {200.0F, 560.0F};
    room.scenery = {
        {{1750.0F, 450.0F, 120.0F, 130.0F}, {220, 74, 68, 255}, SceneObjectType::solid,
         {10.0F, 95.0F, 100.0F, 35.0F}, "east_pillar", {}, "idle"},
    };
    const SDL_FRect eastFootprint = room.scenery[0].worldCollisionFootprint();

    Game game(room);
    REQUIRE(game.scene().navigation().columns() == 80);
    REQUIRE(game.scene().navigation().rows() == 23);
    // Spawn near the left border clamps the initial camera to x = 0.
    REQUIRE(near(game.scene().camera().position().x, 0.0F));
    REQUIRE(near(game.scene().camera().position().y, 0.0F));

    game.onClick({2350.0F, 560.0F});
    REQUIRE(game.scene().player().moving());
    REQUIRE(game.scene().player().remainingWaypoints() > 1);

    bool sawSmoothLag = false;
    bool crossedOriginalWidth = false;
    float previousCameraX = game.scene().camera().position().x;
    for (int i = 0; i < 220; ++i) {
        const float beforeTickCamX = game.scene().camera().position().x;
        game.tick(0.05F);
        const SDL_FPoint feet = game.scene().player().feet();
        const SDL_FPoint cam = game.scene().camera().position();
        const SDL_FPoint mid = game.scene().camera().interpolatedPosition(0.5F);
        REQUIRE(!SDL_PointInRectFloat(&feet, &eastFootprint));
        REQUIRE((cam.x >= 0.0F && cam.x <= room.width - World::width));
        REQUIRE(near(cam.y, 0.0F));
        REQUIRE(cam.x + 0.001F >= previousCameraX);
        REQUIRE((mid.x >= beforeTickCamX - 0.001F && mid.x <= cam.x + 0.001F));
        if (feet.x > 900.0F && feet.x < 1600.0F && game.scene().player().moving()) {
            const float idealTargetX = game.scene().camera().targetFor(feet).x;
            if (cam.x > 0.0F && cam.x + 1.0F < idealTargetX) {
                sawSmoothLag = true;
            }
        }
        if (feet.x > 1280.0F) {
            crossedOriginalWidth = true;
        }
        previousCameraX = cam.x;
    }
    REQUIRE(crossedOriginalWidth);
    REQUIRE(sawSmoothLag);
    REQUIRE(!game.scene().player().moving());
    REQUIRE(near(game.scene().player().feet().x, 2350.0F));
    // Near the right border (2350 - 640 = 1710 > 1280), the camera clamps at 1280.
    REQUIRE(near(game.scene().camera().position().x, 1280.0F));

    // Clicking inside the solid footprint at x > 1280 snaps to nearest walkable ground.
    game.onClick({1800.0F, 565.0F});
    const SDL_FPoint snapped = game.scene().player().destination();
    REQUIRE(!SDL_PointInRectFloat(&snapped, &eastFootprint));

    // Teleporting snaps the camera immediately with zero lag.
    std::string error;
    REQUIRE(game.teleportPlayer({1400.0F, 520.0F}, error));
    REQUIRE(near(game.scene().camera().position().x, 760.0F));
    REQUIRE(near(game.scene().camera().interpolatedPosition(0.0F).x, 760.0F));

    // Live editor tweaks (resetPlayer == false) keep continuity and clamp when shrinking.
    Room faster = game.scene().room();
    faster.playerFarSpeed = 160.0F;
    REQUIRE(game.applyRoom(faster, false, error));
    REQUIRE(near(game.scene().camera().position().x, 760.0F));

    Room narrower = game.scene().room();
    narrower.scenery.clear();
    narrower.width = 1800.0F;
    REQUIRE(game.applyRoom(narrower, false, error));
    REQUIRE(near(game.scene().camera().position().x, 520.0F));

    // Loading a room strong-snaps both X and Y camera axes to the spawn target.
    Room tallAndWide = RoomPresets::firstRoom();
    tallAndWide.scenery.clear();
    tallAndWide.width = 2560.0F;
    tallAndWide.height = 1440.0F;
    tallAndWide.nearDepthY = 1440.0F;
    tallAndWide.playerStart = {1900.0F, 1000.0F};
    game.loadRoom(tallAndWide);
    REQUIRE(near(game.scene().camera().position().x, 1260.0F));
    REQUIRE(near(game.scene().camera().position().y, 640.0F));
}

TEST_CASE("testWalkToInteractAndDepthPicking") {
    Room room = RoomPresets::firstRoom();
    room.playerStart = {220.0F, 520.0F};
    // Overlap two interactive objects at x = 700..800, y = 430..500:
    // back_statue has depth 510; front_banner has depth 550 (drawn in front).
    room.scenery = {
        {{680.0F, 390.0F, 120.0F, 120.0F}, {120, 120, 160, 255}, SceneObjectType::decoration,
         {}, "back_statue", {}, "idle"},
        {{700.0F, 430.0F, 110.0F, 120.0F}, {200, 160, 80, 255}, SceneObjectType::decoration,
         {}, "front_banner", {}, "idle"},
        // Painting mounted high on the wall (above wallBottomY = 280) must also be clickable.
        {{420.0F, 120.0F, 90.0F, 110.0F}, {180, 140, 110, 255}, SceneObjectType::decoration,
         {}, "wall_painting", {}, "idle"},
    };

    Game game(room);
    game.setInteractions(RoomInteractions{{
        {
            .trigger = InteractionTrigger::interact("back_statue"),
            .conditions = {},
            .effects = {
                InteractionEffect::make("set_flag", {"inspected_statue"}),
                InteractionEffect::make("say", {"Uma estatua antiga."}),
            },
        },
        {
            .trigger = InteractionTrigger::interact("front_banner"),
            .conditions = {InteractionCondition::make("flag_not_set", {"took_banner"})},
            .effects = {
                InteractionEffect::make("set_flag", {"took_banner"}),
                InteractionEffect::make("hide_object", {"front_banner"}),
                InteractionEffect::make("say", {"Retirei o estandarte da frente."}),
            },
        },
        {
            .trigger = InteractionTrigger::interact("wall_painting"),
            .conditions = {},
            .effects = {
                InteractionEffect::make("set_flag", {"saw_painting"}),
                InteractionEffect::make("say", {"Um retrato na parede."}),
            },
        },
    }});

    // 1. Click in the overlapping region (740, 470): must pick front_banner (higher depth),
    // start walking, and not trigger the effect before arrival.
    game.onClick({740.0F, 470.0F});
    REQUIRE(game.scene().player().moving());
    REQUIRE(game.scene().pendingInteraction().has_value());
    REQUIRE(game.scene().pendingInteraction()->objectId == "front_banner");
    REQUIRE(!game.session().hasFlag("took_banner"));
    REQUIRE(!game.scene().floatingText().isVisible());

    game.tick(0.25F);
    REQUIRE(game.scene().player().moving());
    REQUIRE(!game.session().hasFlag("took_banner"));

    // 2. Clicking empty floor mid-walk cancels the pending interaction and reroutes.
    game.onClick({320.0F, 600.0F});
    REQUIRE(!game.scene().pendingInteraction().has_value());
    for (int i = 0; i < 80; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(!game.scene().player().moving());
    REQUIRE((near(game.scene().player().feet().x, 320.0F)
             && near(game.scene().player().feet().y, 600.0F)));
    REQUIRE(!game.session().hasFlag("took_banner"));
    REQUIRE(game.scene().isObjectVisible("front_banner"));

    // 3. Click the overlapping spot again and walk all the way to arrival: front_banner fires and hides.
    game.onClick({740.0F, 470.0F});
    REQUIRE(game.scene().pendingInteraction().has_value());
    REQUIRE(game.scene().pendingInteraction()->objectId == "front_banner");
    for (int i = 0; i < 100; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(!game.scene().player().moving());
    REQUIRE(!game.scene().pendingInteraction().has_value());
    REQUIRE(game.session().hasFlag("took_banner"));
    REQUIRE(!game.scene().isObjectVisible("front_banner"));
    REQUIRE(game.scene().floatingText().text() == "Retirei o estandarte da frente.");
    REQUIRE(!game.session().hasFlag("inspected_statue"));

    // 4. Clicking the exact same spot (740, 470) now ignores hidden front_banner and picks back_statue.
    game.onClick({740.0F, 470.0F});
    for (int i = 0; i < 60; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(!game.scene().player().moving());
    REQUIRE(game.session().hasFlag("inspected_statue"));
    REQUIRE(game.scene().floatingText().text() == "Uma estatua antiga.");

    // 5. Clicking back_statue while ALREADY standing at its interaction point fires immediately.
    game.changeSession([](SessionState& session) { session.clearFlag("inspected_statue"); });
    game.onClick({740.0F, 470.0F});
    REQUIRE(!game.scene().player().moving());
    REQUIRE(!game.scene().pendingInteraction().has_value());
    REQUIRE(game.session().hasFlag("inspected_statue"));

    // 6. Clicking wall_painting above wallBottomY walks to walkableTopY beneath it and interacts.
    game.onClick({465.0F, 175.0F});
    REQUIRE(game.scene().player().moving());
    for (int i = 0; i < 80; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(!game.scene().player().moving());
    REQUIRE(near(game.scene().player().feet().y, room.walkableTopY));
    REQUIRE(game.session().hasFlag("saw_painting"));
    REQUIRE(game.scene().floatingText().text() == "Um retrato na parede.");

    // 7. A few pixels off that point but within reach: the interaction fires where the player
    // stands, with no shuffle to the centre of the navigation cell first.
    const SDL_FPoint arrived = game.scene().player().feet();
    std::string nudgeError;
    REQUIRE(game.teleportPlayer({arrived.x + 9.0F, arrived.y + 5.0F}, nudgeError));
    const SDL_FPoint nudged = game.scene().player().feet();
    REQUIRE(!near(nudged.x, arrived.x));
    game.changeSession([](SessionState& session) { session.clearFlag("saw_painting"); });
    game.onClick({465.0F, 175.0F});
    REQUIRE(!game.scene().player().moving());
    REQUIRE(!game.scene().pendingInteraction().has_value());
    REQUIRE(game.session().hasFlag("saw_painting"));
    REQUIRE(near(game.scene().player().feet().x, nudged.x));
    REQUIRE(near(game.scene().player().feet().y, nudged.y));

    // 8. Farther than one navigation cell, the player still walks up to the object first.
    REQUIRE(game.teleportPlayer({arrived.x + 60.0F, arrived.y + 40.0F}, nudgeError));
    game.changeSession([](SessionState& session) { session.clearFlag("saw_painting"); });
    game.onClick({465.0F, 175.0F});
    REQUIRE(game.scene().player().moving());
    REQUIRE(game.scene().pendingInteraction().has_value());
    REQUIRE(!game.session().hasFlag("saw_painting"));
}

TEST_CASE("testItemPickupAndHiddenCollision") {
    Room room = RoomPresets::firstRoom();
    room.playerStart = {250.0F, 520.0F};
    // Solid crate with collectible behavior: picking it up adds to inventory, hides it,
    // and frees its blocked navigation cells.
    room.scenery = {
        {{580.0F, 470.0F, 90.0F, 90.0F}, {210, 175, 65, 255}, SceneObjectType::solid,
         {10.0F, 60.0F, 70.0F, 30.0F}, "supply_crate", {}, "idle"},
    };
    const SDL_FPoint crateCenter{625.0F, 545.0F};

    Game game(room);
    REQUIRE(!game.scene().navigation().canStandAt(crateCenter));

    game.setInteractions(RoomInteractions{{
        {
            .trigger = InteractionTrigger::interact("supply_crate"),
            .conditions = {InteractionCondition::make("object_visible", {"supply_crate"})},
            .effects = {
                InteractionEffect::make("give_item", {"crowbar"}),
                InteractionEffect::make("hide_object", {"supply_crate"}),
                InteractionEffect::make("say", {"Peguei o pe de cabra e recolhi a caixa."}),
            },
        },
    }});

    game.onClick({625.0F, 515.0F});
    REQUIRE(game.scene().player().moving());
    REQUIRE(!game.session().hasItem("crowbar"));
    for (int i = 0; i < 80; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(!game.scene().player().moving());
    REQUIRE(game.session().hasItem("crowbar"));
    REQUIRE(game.session().items().size() == 1);
    REQUIRE(game.session().items()[0] == "crowbar");
    REQUIRE(!game.scene().isObjectVisible("supply_crate"));
    REQUIRE(!game.scene().isObjectSolid(game.scene().room().scenery[0]));
    // Hidden solid object no longer blocks navigation, and clicking its old bounds walks onto the floor.
    REQUIRE(game.scene().navigation().canStandAt(crateCenter));

    game.onClick(crateCenter);
    REQUIRE(!game.scene().pendingInteraction().has_value());
    for (int i = 0; i < 40; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(near(game.scene().player().feet().x, crateCenter.x));
    REQUIRE(near(game.scene().player().feet().y, crateCenter.y));
    REQUIRE(!game.scene().floatingText().isVisible());
}

// Progress changed from outside a script goes through Game::changeSession, which rebuilds
// navigation when an object of the room starts or stops blocking the floor.
TEST_CASE("testSessionCommandKeepsNavigation") {
    Room room = RoomPresets::firstRoom();
    room.playerStart = {250.0F, 520.0F};
    room.scenery = {
        {{580.0F, 470.0F, 90.0F, 90.0F}, {210, 175, 65, 255}, SceneObjectType::solid,
         {10.0F, 60.0F, 70.0F, 30.0F}, "supply_crate", {}, "idle"},
    };
    const SDL_FPoint crateCenter{625.0F, 545.0F};
    const SDL_FRect footprint = room.scenery[0].worldCollisionFootprint();

    Game game(room);
    const std::string roomId = game.scene().room().id;
    const SceneObject& crate = game.scene().room().scenery[0];
    std::string error;
    REQUIRE(!game.scene().navigation().canStandAt(crateCenter));
    REQUIRE(!game.teleportPlayer(crateCenter, error));

    // A change that leaves collision alone keeps navigation and the walk in progress.
    game.onClick({400.0F, 600.0F});
    REQUIRE(game.scene().player().moving());
    game.changeSession([](SessionState& session) {
        session.setFlag("lever_pulled");
        session.addItem("crowbar");
    });
    REQUIRE((game.session().hasFlag("lever_pulled") && game.session().hasItem("crowbar")));
    REQUIRE(game.scene().player().moving());
    REQUIRE(!game.scene().navigation().canStandAt(crateCenter));

    // Collision turned off: the cells are free at once, not only isObjectSolid.
    game.changeSession([&](SessionState& session) {
        session.setObjectSolid(roomId, "supply_crate", false);
    });
    REQUIRE(!game.scene().isObjectSolid(crate));
    REQUIRE(game.scene().navigation().canStandAt(crateCenter));
    REQUIRE(game.teleportPlayer(crateCenter, error));

    // Solid again under the player's feet: the cells block and the player is moved out.
    game.changeSession([&](SessionState& session) {
        session.setObjectSolid(roomId, "supply_crate", true);
    });
    REQUIRE(!game.scene().navigation().canStandAt(crateCenter));
    const SDL_FPoint pushed = game.scene().player().feet();
    REQUIRE(!SDL_PointInRectFloat(&pushed, &footprint));
    REQUIRE(game.scene().navigation().canStandAt(pushed));

    // Hiding frees the floor too; wiping the progress brings the authored collision back.
    game.changeSession([&](SessionState& session) {
        session.setObjectVisible(roomId, "supply_crate", false);
    });
    REQUIRE(game.scene().navigation().canStandAt(crateCenter));
    game.changeSession([](SessionState& session) { session.reset(); });
    REQUIRE(game.scene().isObjectSolid(crate));
    REQUIRE(!game.scene().navigation().canStandAt(crateCenter));

    // An object of another room with the same id is not this room's collision.
    game.changeSession([](SessionState& session) {
        session.setObjectSolid("another_room", "supply_crate", false);
    });
    REQUIRE(!game.scene().navigation().canStandAt(crateCenter));
}

// F2 (tools' goto and newgame): the requests leave as RoomChangeRequested, like change_room;
// a new game also ends the sequence in progress and clears the progress through changeSession.
TEST_CASE("testNewGameAndRoomRequests") {
    Game game(RoomPresets::firstRoom());
    game.setInteractions(RoomPresets::firstRoomInteractions());
    std::vector<GameEvent> events;
    game.drainEvents(events);
    game.requestRoomChange("gallery", "door");
    REQUIRE(game.pendingEvents().size() == 1);
    const auto* change = std::get_if<RoomChangeRequested>(&game.pendingEvents()[0]);
    REQUIRE((change && change->roomId == "gallery" && change->spawnId == "door"));
    REQUIRE(game.scene().room().id == "first"); // the shell loads the room, not the request
    game.drainEvents(events);

    const std::string roomId = game.scene().room().id;
    const SDL_FPoint redBase{860.0F, 575.0F};
    game.changeSession([&](SessionState& session) {
        session.setFlag("found_brass_key");
        (void)session.addItem("brass_key");
        session.setObjectSolid(roomId, "red_box", false);
    });
    REQUIRE(game.scene().navigation().canStandAt(redBase));
    game.onClick({430.0F, 410.0F}); // blue_box: its rule speaks after the walk
    for (int i = 0; i < 400 && !game.scene().floatingText().isVisible(); ++i) game.tick(0.05F);
    REQUIRE(game.scene().floatingText().isVisible());
    game.drainEvents(events);

    game.startNewGame("first");
    REQUIRE((!game.inCutscene() && !game.scene().player().moving()));
    REQUIRE(!game.scene().floatingText().isVisible());
    REQUIRE(game.session().snapshot() == SessionSnapshot{});
    REQUIRE(!game.scene().navigation().canStandAt(redBase)); // red_box blocks again at once
    REQUIRE(std::any_of(
            game.pendingEvents().begin(), game.pendingEvents().end(), [](const GameEvent& event) {
                const auto* request = std::get_if<RoomChangeRequested>(&event);
                return request && request->roomId == "first" && request->spawnId.empty();
            }));
}

TEST_CASE("testConditionalNpcPuzzleAndRoomPersistence") {
    Room room = RoomPresets::firstRoom();
    room.id = "courtyard";
    room.playerStart = {200.0F, 520.0F};
    SpriteClip closedClip{.file = "door_closed.png"};
    SpriteClip openClip{.file = "door_open.png"};
    AnimationSet doorAnims{{"idle", closedClip}, {"open", openClip}};

    // Gate spans the entire walkable height at x = 700, partitioning the room until unlocked.
    room.scenery = {
        {{360.0F, 470.0F, 60.0F, 50.0F}, {240, 210, 80, 255}, SceneObjectType::decoration,
         {}, "silver_key", {}, "idle"},
        {{500.0F, 360.0F, 70.0F, 140.0F}, {90, 140, 200, 255}, SceneObjectType::solid,
         {10.0F, 110.0F, 50.0F, 30.0F}, "guard", {}, "idle"},
        {{700.0F, 280.0F, 80.0F, 440.0F}, {140, 95, 65, 255}, SceneObjectType::solid,
         {10.0F, 0.0F, 60.0F, 440.0F}, "iron_gate", doorAnims, "idle"},
        {{1020.0F, 480.0F, 70.0F, 70.0F}, {90, 220, 180, 255}, SceneObjectType::decoration,
         {}, "relic", {}, "idle"},
    };

    Game game(room);
    game.setInteractions(RoomInteractions{{
        {
            .trigger = InteractionTrigger::interact("silver_key"),
            .conditions = {InteractionCondition::make("object_visible", {"silver_key"})},
            .effects = {
                InteractionEffect::make("give_item", {"silver_key"}),
                InteractionEffect::make("hide_object", {"silver_key"}),
                InteractionEffect::make("say", {"Peguei a chave prateada."}),
            },
        },
        {
            .trigger = InteractionTrigger::interact("guard"),
            .conditions = {InteractionCondition::make("flag_set", {"gate_open"})},
            .effects = {InteractionEffect::make("say", {"O portao esta aberto. Boa sorte la dentro."})},
        },
        {
            .trigger = InteractionTrigger::interact("guard"),
            .conditions = {
                InteractionCondition::make("has_item", {"silver_key"}),
                InteractionCondition::make("flag_set", {"talked_to_guard"}),
            },
            .effects = {
                InteractionEffect::make("take_item", {"silver_key"}),
                InteractionEffect::make("set_flag", {"gate_open"}),
                InteractionEffect::make("set_solid", {"iron_gate", "0"}),
                InteractionEffect::make("play_animation", {"iron_gate", "open"}),
                InteractionEffect::make("say", {"Essa e a chave! Vou abrir o portao."}),
            },
        },
        {
            .trigger = InteractionTrigger::useItem("silver_key", "iron_gate"),
            .conditions = {InteractionCondition::make("flag_not_set", {"gate_open"})},
            .effects = {
                InteractionEffect::make("take_item", {"silver_key"}),
                InteractionEffect::make("set_flag", {"gate_open"}),
                InteractionEffect::make("set_solid", {"iron_gate", "0"}),
                InteractionEffect::make("play_animation", {"iron_gate", "open"}),
                InteractionEffect::make("say", {"Abri o portao com a chave."}),
            },
        },
        {
            .trigger = InteractionTrigger::interact("guard"),
            .conditions = {InteractionCondition::make("lacks_item", {"silver_key"})},
            .effects = {
                InteractionEffect::make("set_flag", {"talked_to_guard"}),
                InteractionEffect::make("say", {"Sem a chave prateada ninguem passa."}),
            },
        },
        {
            .trigger = InteractionTrigger::interact("relic"),
            .conditions = {},
            .effects = {
                InteractionEffect::make("give_item", {"relic"}),
                InteractionEffect::make("hide_object", {"relic"}),
                InteractionEffect::make("change_room", {"sanctuary"}),
                InteractionEffect::make("say", {"Encontrei a reliquia!"}),
            },
        },
    }});

    // 1. Before unlocking iron_gate, clicking relic behind the gate walks only up to the gate
    // and must not collect relic through the solid wall.
    game.onClick({1055.0F, 515.0F});
    for (int i = 0; i < 100; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(game.scene().player().feet().x < 700.0F);
    REQUIRE(!game.session().hasItem("relic"));
    REQUIRE(game.scene().isObjectVisible("relic"));
    REQUIRE(!requestedRoom(game).has_value());

    // 2. Talk to guard before having silver_key: sets talked_to_guard flag, gate stays solid.
    game.onClick({535.0F, 430.0F});
    for (int i = 0; i < 80; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(game.session().hasFlag("talked_to_guard"));
    REQUIRE(!game.session().hasFlag("gate_open"));
    REQUIRE(game.scene().floatingText().text() == "Sem a chave prateada ninguem passa.");
    REQUIRE(!game.scene().navigation().canStandAt({730.0F, 520.0F}));
    REQUIRE(game.scene().objectAnimation("iron_gate")->name() == "idle");

    // 3. Pick up silver_key on the floor.
    game.onClick({390.0F, 495.0F});
    for (int i = 0; i < 80; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(game.session().hasItem("silver_key"));
    REQUIRE(!game.scene().isObjectVisible("silver_key"));

    // 4. Talk to guard with silver_key and talked_to_guard: key consumed, gate_open set,
    // iron_gate plays "open" and becomes passable.
    game.onClick({535.0F, 430.0F});
    for (int i = 0; i < 80; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(!game.session().hasItem("silver_key"));
    REQUIRE(game.session().hasFlag("gate_open"));
    REQUIRE(game.scene().floatingText().text() == "Essa e a chave! Vou abrir o portao.");
    REQUIRE(game.scene().objectAnimation("iron_gate")->name() == "open");
    REQUIRE(game.scene().navigation().canStandAt({730.0F, 520.0F}));

    // Talking to guard a third time (already standing next to him) reflects the new state.
    game.onClick({535.0F, 430.0F});
    REQUIRE(game.scene().floatingText().text() == "O portao esta aberto. Boa sorte la dentro.");

    // 5. Walk through the unlocked gate to collect relic and trigger change_room "sanctuary".
    game.onClick({1055.0F, 515.0F});
    for (int i = 0; i < 120; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(game.scene().player().feet().x > 950.0F);
    REQUIRE(game.session().hasItem("relic"));
    REQUIRE(!game.scene().isObjectVisible("relic"));
    REQUIRE(requestedRoom(game).has_value());
    REQUIRE(*requestedRoom(game) == "sanctuary");
    REQUIRE(*consumeRequestedRoom(game) == "sanctuary");
    REQUIRE(!requestedRoom(game).has_value());

    // 6. Transitioning to another room and returning preserves SessionState (inventory, flags,
    // hidden items, and unlocked iron_gate).
    Room sanctuary = RoomPresets::firstRoom();
    sanctuary.id = "sanctuary";
    game.loadRoom(sanctuary);
    REQUIRE(game.session().hasItem("relic"));
    REQUIRE(game.session().hasFlag("gate_open"));

    game.loadRoom(room);
    REQUIRE(!game.scene().isObjectVisible("silver_key"));
    REQUIRE(!game.scene().isObjectVisible("relic"));
    REQUIRE(game.scene().navigation().canStandAt({730.0F, 520.0F}));
}
}

// walk_to -> say -> play_animation -> wait_animation -> wait -> say -> change_room runs over
// several ticks; while it holds the scene, clicks only skip the current line.
TEST_CASE("testScriptedSequenceAndCutscene") {
    Room room = RoomPresets::firstRoom();
    room.scenery[1].animations["idle"] = SpriteClip{.file = "red_idle.png"};
    room.scenery[1].animations["open"] = SpriteClip{.file = "red_open.png", .frameWidth = 16,
                                                    .frameHeight = 16, .frames = 4,
                                                    .columns = 4, .fps = 8.0F, .loop = false};
    Game game(room);
    game.setInteractions(RoomInteractions{{{
        .trigger = InteractionTrigger::interact("blue_box"),
        .conditions = {},
        .effects = {
            InteractionEffect::make("walk_to", {"red_box"}),
            InteractionEffect::make("say", {"A"}),
            InteractionEffect::make("play_animation", {"red_box", "open"}),
            InteractionEffect::make("wait_animation", {"red_box"}),
            InteractionEffect::make("wait", {"0.5"}),
            InteractionEffect::make("say", {"B"}),
            InteractionEffect::make("set_flag", {"cutscene_done"}),
            InteractionEffect::make("change_room", {"gallery"}),
        },
    }}});

    game.onClick({430.0F, 410.0F});
    for (int i = 0; i < 200 && !game.inCutscene(); ++i) game.tick(0.05F);
    REQUIRE(game.inCutscene());
    REQUIRE(game.scene().player().moving()); // walk_to red_box holds the queue

    // World clicks do not redirect the scripted walk.
    const SDL_FPoint destination = game.scene().player().destination();
    game.onClick({200.0F, 600.0F});
    REQUIRE(game.scene().player().destination().x == destination.x);
    REQUIRE(game.scene().player().destination().y == destination.y);
    REQUIRE(!game.useItemOnObject("anything", "red_box"));

    for (int i = 0; i < 300 && game.scene().player().moving(); ++i) game.tick(0.05F);
    REQUIRE((game.scene().floatingText().isVisible() && game.scene().floatingText().text() == "A"));
    REQUIRE(game.inCutscene());
    REQUIRE(game.scene().objectAnimation("red_box")->name() == "idle");

    // A click skips the line; the next tick starts the animation and waits for it.
    game.onClick({200.0F, 600.0F});
    REQUIRE(!game.scene().floatingText().isVisible());
    REQUIRE(!game.scene().player().moving());
    game.tick(0.05F);
    REQUIRE(game.scene().objectAnimation("red_box")->name() == "open");
    REQUIRE(game.inCutscene());

    for (int i = 0; i < 12; ++i) game.tick(0.05F); // clip (0.5 s) ends, wait 0.5 starts
    REQUIRE(game.inCutscene());
    REQUIRE(game.scene().floatingText().text() == "A");
    for (int i = 0; i < 12; ++i) game.tick(0.05F); // wait ends, say B holds the queue
    REQUIRE(game.scene().floatingText().text() == "B");
    REQUIRE(game.inCutscene());
    REQUIRE(!game.session().hasFlag("cutscene_done"));
    REQUIRE(!requestedRoom(game).has_value());

    // B expires on its own (reading time); the rest runs and the room change is published.
    for (int i = 0; i < 400 && game.inCutscene(); ++i) game.tick(0.05F);
    REQUIRE(!game.inCutscene());
    REQUIRE(game.session().hasFlag("cutscene_done"));
    REQUIRE((requestedRoom(game) && *requestedRoom(game) == "gallery"));

    // Changing room cancels any running sequence.
    game.onClick({430.0F, 410.0F});
    for (int i = 0; i < 200 && !game.inCutscene(); ++i) game.tick(0.05F);
    REQUIRE(game.inCutscene());
    Room gallery = RoomPresets::firstRoom();
    gallery.id = "gallery";
    game.loadRoom(gallery);
    REQUIRE(!game.inCutscene());
    REQUIRE(!requestedRoom(game).has_value());

    // A still image (fps 0, no loop) has nothing left to play: wait_animation never holds the
    // cutscene on it.
    Room still = RoomPresets::firstRoom();
    still.scenery[1].animations["idle"] = SpriteClip{.file = "red_idle.png"};
    still.scenery[1].animations["opened"] = SpriteClip{.file = "red_opened.png", .fps = 0.0F,
                                                       .loop = false};
    Game stillGame(still);
    stillGame.setInteractions(RoomInteractions{{{
        .trigger = InteractionTrigger::interact("blue_box"),
        .conditions = {},
        .effects = {
            InteractionEffect::make("play_animation", {"red_box", "opened"}),
            InteractionEffect::make("wait_animation", {"red_box"}),
            InteractionEffect::make("set_flag", {"still_done"}),
        },
    }}});
    stillGame.onClick({430.0F, 410.0F});
    for (int i = 0; i < 200 && !stillGame.session().hasFlag("still_done"); ++i) {
        stillGame.tick(0.05F);
    }
    REQUIRE(stillGame.session().hasFlag("still_done"));
    REQUIRE(!stillGame.inCutscene());
    REQUIRE(stillGame.scene().objectAnimation("red_box")->name() == "opened");

    // A line still on screen (a trailing say is not waited for) stays in the room it was said in.
    Game talker(RoomPresets::firstRoom());
    talker.setInteractions(RoomInteractions{{{
        .trigger = InteractionTrigger::interact("blue_box"),
        .conditions = {},
        .effects = {
            InteractionEffect::make("change_room", {"gallery"}),
            InteractionEffect::make("say", {"Tchau"}),
        },
    }}});
    talker.onClick({430.0F, 410.0F});
    for (int i = 0; i < 200 && !requestedRoom(talker); ++i) talker.tick(0.05F);
    REQUIRE((requestedRoom(talker) && *requestedRoom(talker) == "gallery"));
    REQUIRE(talker.scene().floatingText().isVisible());
    talker.loadRoom(gallery);
    REQUIRE(!talker.scene().floatingText().isVisible());
    // A live edit of the same room (resetPlayer = false) keeps the line being read.
    Game editing(RoomPresets::firstRoom());
    editing.setInteractions(RoomPresets::firstRoomInteractions());
    editing.onClick({430.0F, 410.0F});
    for (int i = 0; i < 200 && !editing.scene().floatingText().isVisible(); ++i) editing.tick(0.05F);
    REQUIRE(editing.scene().floatingText().isVisible());
    std::string editError;
    REQUIRE(editing.applyRoom(RoomPresets::firstRoom(), false, editError));
    REQUIRE(editing.scene().floatingText().isVisible());
}

RoomDialogues guardDialogues() {
    DialogueChoice ask;
    ask.id = "ask";
    ask.text = "Quem e voce?";
    ask.once = true;
    ask.effects = {InteractionEffect::make("say", {"Resposta"})};
    ask.next = "guard";
    DialogueChoice key;
    key.id = "key";
    key.text = "Tenho a chave.";
    key.conditions = {InteractionCondition::make("has_item", {"brass_key"})};
    key.effects = {InteractionEffect::make("take_item", {"brass_key"}),
                   InteractionEffect::make("set_flag", {"guard_open"})};
    DialogueChoice bye;
    bye.id = "bye";
    bye.text = "Tchau.";
    bye.effects = {InteractionEffect::make("change_room", {"gallery"})};
    return RoomDialogues{{DialogueNode{"guard", {InteractionEffect::make("say", {"Alto la!"})},
                                       {ask, key, bye}}}};
}

// A rule opens a dialogue: only options whose conditions hold are listed, a goto reply is read
// before its node reopens, once-options stay hidden and the rule resumes at the end.
// F5: add_flag counts, flag_at_least / flag_equals pick the rule by the counter's value.
TEST_CASE("testFlagCounters") {
    Game game(RoomPresets::firstRoom());
    const auto say = [](std::string text) { return InteractionEffect::make("say", {std::move(text)}); };
    game.setInteractions(RoomInteractions{{
        {.trigger = InteractionTrigger::interact("blue_box"),
         .conditions = {InteractionCondition::make("flag_equals", {"knocks", "2"})},
         .effects = {say("Dois"), InteractionEffect::make("add_flag", {"knocks", "-2"})}},
        {.trigger = InteractionTrigger::interact("blue_box"),
         .conditions = {InteractionCondition::make("flag_at_least", {"knocks", "3"})},
         .effects = {say("Muitos")}},
        {.trigger = InteractionTrigger::interact("blue_box"),
         .conditions = {},
         .effects = {say("Toc"), InteractionEffect::make("add_flag", {"knocks", "1"})}},
    }});
    const auto knock = [&game]() {
        game.onClick({430.0F, 410.0F});
        for (int i = 0; i < 400 && !game.scene().floatingText().isVisible(); ++i) game.tick(0.05F);
        const std::string line = game.scene().floatingText().text();
        for (int i = 0; i < 400 && game.inCutscene(); ++i) game.tick(0.05F);
        REQUIRE(!game.inCutscene());
        return line;
    };
    REQUIRE((knock() == "Toc" && game.session().flagValue("knocks") == 1));
    REQUIRE((knock() == "Toc" && game.session().flagValue("knocks") == 2));
    REQUIRE((knock() == "Dois" && game.session().flagValue("knocks") == 0));
    REQUIRE(!game.session().hasFlag("knocks")); // 0 clears the flag
    game.changeSession([](SessionState& session) { session.setFlag("knocks", 5); });
    REQUIRE((knock() == "Muitos" && game.session().flagValue("knocks") == 5));
}

// C13: a counter saturates at +-kMaxFlagValue instead of overflowing int, and a snapshot or save
// outside the limit is refused (INT_MAX in save.slot followed by `add_flag x 1` was signed
// overflow).
TEST_CASE("testFlagCounterLimits") {
    Game game(RoomPresets::firstRoom());
    game.setInteractions(RoomInteractions{{
        {.trigger = InteractionTrigger::interact("blue_box"),
         .conditions = {},
         .effects = {InteractionEffect::make("add_flag", {"up", "1000000"}),
                     InteractionEffect::make("add_flag", {"down", "-1000000"}),
                     InteractionEffect::make("add_flag", {"mid", "-3"}),
                     InteractionEffect::make("set_flag", {"done"})}},
    }});
    const auto use = [&game]() {
        game.changeSession([](SessionState& session) { session.clearFlag("done"); });
        game.onClick({430.0F, 410.0F});
        for (int i = 0; i < 400 && !game.session().hasFlag("done"); ++i) game.tick(0.05F);
        REQUIRE(game.session().hasFlag("done"));
    };
    game.changeSession([](SessionState& session) {
        session.setFlag("up", kMaxFlagValue - 1);
        session.setFlag("down", -kMaxFlagValue + 1);
        session.setFlag("mid", 2);
    });
    use();
    REQUIRE(game.session().flagValue("up") == kMaxFlagValue);
    REQUIRE(game.session().flagValue("down") == -kMaxFlagValue);
    REQUIRE(game.session().flagValue("mid") == -1); // inside the limit nothing changes
    use(); // already at the limit: stays there
    REQUIRE(game.session().flagValue("up") == kMaxFlagValue);
    REQUIRE(game.session().flagValue("down") == -kMaxFlagValue);
    REQUIRE(game.session().flagValue("mid") == -4);
    REQUIRE(game.session().snapshot().validationError().empty());

    // The same limit outside a script, including the extremes of int.
    SessionState session;
    session.setFlag("a", std::numeric_limits<int>::max());
    session.setFlag("b", std::numeric_limits<int>::min());
    REQUIRE((session.flagValue("a") == kMaxFlagValue && session.flagValue("b") == -kMaxFlagValue));
    REQUIRE(session.incrementFlag("a", std::numeric_limits<int>::max()) == kMaxFlagValue);
    REQUIRE(session.incrementFlag("b", std::numeric_limits<int>::min()) == -kMaxFlagValue);
    REQUIRE(session.incrementFlag("a", std::numeric_limits<int>::min()) == -kMaxFlagValue);
    REQUIRE(session.incrementFlag("c", std::numeric_limits<int>::max()) == kMaxFlagValue);
    REQUIRE((session.incrementFlag("c", -kMaxFlagValue) == 0 && !session.hasFlag("c")));

    // A snapshot outside the limit is refused whole; the limit itself is a valid value.
    SessionSnapshot snapshot;
    snapshot.flags = {{"x", kMaxFlagValue + 1}};
    std::string error;
    REQUIRE(!session.restore(snapshot, error));
    REQUIRE(error == "Flag fora do limite de +-1000000000: x = 1000000001");
    REQUIRE(session.flagValue("a") == -kMaxFlagValue); // nothing changed
    snapshot.flags = {{"x", -kMaxFlagValue}, {"y", kMaxFlagValue}};
    REQUIRE((session.restore(snapshot, error) && session.flagValue("x") == -kMaxFlagValue));

    // save.slot: the limit round-trips, one past it (or the old INT_MAX) is refused by name.
    const std::string header = "version = 2\nroom = first\nfeet = 10, 20\n";
    const SaveLoadResult edge =
            SaveFiles::parse(header + "flag.x = 1000000000\nflag.y = -1000000000\n");
    REQUIRE((edge.save && edge.save->session.flags.size() == 2));
    REQUIRE(SaveFiles::parse(SaveFiles::serialize(*edge.save)).save == edge.save);
    const SaveLoadResult intMax = SaveFiles::parse(header + "flag.x = 2147483647\n");
    REQUIRE(!intMax.save);
    REQUIRE(intMax.error == "Flag fora do limite de +-1000000000: x = 2147483647");
    const SaveLoadResult below = SaveFiles::parse(header + "flag.ok = 7\nflag.x = -1000000001\n");
    REQUIRE(!below.save);
    REQUIRE(below.error == "Flag fora do limite de +-1000000000: x = -1000000001");
    // Past int itself the number does not even parse.
    REQUIRE(SaveFiles::parse(header + "flag.x = 99999999999\n").error
            == "Linha 4: Chave ou valor invalido: flag.x");
}

// F6: `face` turns the standing player; idle_<facing> is the clip drawn afterwards.
TEST_CASE("testFaceDirection") {
    Room room = RoomPresets::firstRoom();
    room.playerAnimations["idle_up"] = room.playerAnimations.at("idle");
    room.playerAnimations["idle_left"] = room.playerAnimations.at("idle");
    Game game(room);
    game.setInteractions(RoomInteractions{{
        {.trigger = InteractionTrigger::interact("blue_box"),
         .conditions = {InteractionCondition::make("flag_set", {"turned"})},
         .effects = {InteractionEffect::make("face", {"left"})}},
        {.trigger = InteractionTrigger::interact("blue_box"),
         .conditions = {},
         .effects = {InteractionEffect::make("face", {"up"}),
                     InteractionEffect::make("set_flag", {"turned"})}},
    }});
    const auto use = [&game]() {
        game.onClick({430.0F, 410.0F});
        for (int i = 0; i < 400 && !game.session().hasFlag("turned"); ++i) game.tick(0.05F);
        for (int i = 0; i < 10; ++i) game.tick(0.05F);
        REQUIRE((!game.inCutscene() && !game.scene().player().moving()));
    };
    use();
    REQUIRE(game.scene().player().facing() == Facing::up);
    REQUIRE(playerClipName(game.scene().player(), game.scene().room().playerAnimations)
            == "idle_up");
    use();
    REQUIRE(game.scene().player().facing() == Facing::left);
    REQUIRE(playerClipName(game.scene().player(), game.scene().room().playerAnimations)
            == "idle_left");
}

// M3-02 (T3, T4): [look] answers from where the player stands. One who was walking stops there and
// the pending interaction is dropped, but only when a rule answers; the target is the click's.
TEST_CASE("testLookTrigger") {
    Room room = RoomPresets::firstRoom();
    room.scenery.push_back({{1000.0F, 340.0F, 80.0F, 60.0F},
                            {90, 90, 90, 255},
                            SceneObjectType::decoration,
                            {},
                            "poster",
                            {},
                            "idle"});
    const SDL_FPoint onBlue{430.0F, 410.0F};
    const SDL_FPoint onRed{865.0F, 480.0F};
    const SDL_FPoint onPoster{1040.0F, 370.0F};
    const SDL_FPoint floor{200.0F, 640.0F};
    const auto rule = [](InteractionTrigger trigger, std::string text,
                         std::vector<InteractionCondition> conditions = {}) {
        return InteractionRule{.trigger = std::move(trigger),
                               .conditions = std::move(conditions),
                               .effects = {InteractionEffect::make("say", {std::move(text)})}};
    };
    RoomInteractions rules{{
        rule(InteractionTrigger::interact("blue_box"), "Mexi na azul."),
        rule(InteractionTrigger::look("red_box"), "Uma caixa vermelha."),
        rule(InteractionTrigger::look("poster"), "Agora acesa.",
             {InteractionCondition::make("flag_set", {"lit"})}),
        rule(InteractionTrigger::look("poster"), "Um cartaz."),
    }};
    const auto spoken = [](const Game& game) {
        const FloatingText& line = game.scene().floatingText();
        return line.isVisible() ? line.text() : std::string();
    };
    const auto samePlace = [](const SDL_FPoint a, const SDL_FPoint b) {
        return a.x == b.x && a.y == b.y;
    };
    const auto run = [](Game& game, const int ticks) {
        for (int i = 0; i < ticks; ++i) game.tick(0.05F);
    };

    // From afar: the line is up in the same call and the feet never move.
    {
        Game game(room);
        game.setInteractions(rules);
        const SDL_FPoint start = game.scene().player().feet();
        game.onSecondary(onRed);
        REQUIRE(spoken(game) == "Uma caixa vermelha.");
        run(game, 20);
        REQUIRE((!game.scene().player().moving() && !game.inCutscene()));
        REQUIRE(samePlace(game.scene().player().feet(), start));
        // Conditions work as in any rule.
        REQUIRE((game.lookAtObject("poster") && spoken(game) == "Um cartaz."));
        game.changeSession([](SessionState& session) { session.setFlag("lit"); });
        REQUIRE((game.lookAtObject("poster") && spoken(game) == "Agora acesa."));
    }

    // Walking to an interaction: a look without a rule changes nothing, one with a rule stops the
    // player there and the interaction never happens.
    {
        Game game(room);
        game.setInteractions(rules);
        game.onClick(onBlue);
        run(game, 3);
        REQUIRE((game.scene().player().moving() && game.scene().pendingInteraction()));
        game.onSecondary(onBlue); // clickable, but only by [interact]
        game.onSecondary(floor);
        REQUIRE((!game.lookAtObject("blue_box") && !game.lookAtObject("nobody")));
        REQUIRE((game.scene().player().moving() && game.scene().pendingInteraction()));
        REQUIRE(spoken(game).empty());

        const SDL_FPoint here = game.scene().player().feet();
        game.onSecondary(onRed);
        REQUIRE(spoken(game) == "Uma caixa vermelha.");
        REQUIRE((!game.scene().player().moving() && !game.scene().pendingInteraction()));
        run(game, 200);
        REQUIRE(samePlace(game.scene().player().feet(), here));
        REQUIRE(spoken(game).empty()); // expired, and "Mexi na azul." was never said
    }

    // The two verbs never answer for each other. A click on an object with only [look] still picks
    // it (T4): the player walks up and nothing is said.
    {
        Game game(room);
        game.setInteractions(rules);
        game.onClick(onRed);
        REQUIRE((game.scene().pendingInteraction()
                 && game.scene().pendingInteraction()->objectId == "red_box"));
        run(game, 200);
        REQUIRE((!game.scene().player().moving() && spoken(game).empty()));
    }

    // [look *] is the fallback of every object, below the exact rules, and never of a click.
    {
        RoomInteractions wildcard = rules;
        wildcard.rules.insert(wildcard.rules.begin(),
                              rule(InteractionTrigger::look("*"), "Nada demais."));
        Game game(room);
        game.setInteractions(wildcard);
        game.onSecondary(onBlue);
        REQUIRE(spoken(game) == "Nada demais.");
        game.onSecondary(onRed);
        REQUIRE(spoken(game) == "Uma caixa vermelha.");
        // Hidden: neither picked nor reached by its ID.
        game.changeSession(
                [](SessionState& session) { session.setObjectVisible("first", "poster", false); });
        game.onSecondary(onPoster);
        REQUIRE((spoken(game) == "Uma caixa vermelha." && !game.lookAtObject("poster")));
    }

    // During a sequence the secondary action does nothing, not even skip the line.
    {
        rules.rules.push_back({.trigger = InteractionTrigger::look("blue_box"),
                               .conditions = {},
                               .effects = {InteractionEffect::make("say", {"Primeira."}),
                                           InteractionEffect::make("say", {"Segunda."})}});
        Game game(room);
        game.setInteractions(rules);
        game.onSecondary(onBlue);
        REQUIRE((game.inCutscene() && spoken(game) == "Primeira."));
        game.onSecondary(onRed);
        REQUIRE((!game.lookAtObject("red_box") && spoken(game) == "Primeira."));
        game.onClick(onRed); // the primary one still skips
        game.tick(0.05F);
        REQUIRE(spoken(game) == "Segunda.");
    }
}

// F4 / C12: wildcard rules answer item uses and clicks that have no specific rule. Levels
// (most specific first): exact, `* obj`, `item *`, `* *`; file order only breaks ties.
TEST_CASE("testWildcardRules") {
    const auto say = [](std::string text) { return InteractionEffect::make("say", {std::move(text)}); };
    const auto rule = [&say](InteractionTrigger trigger, std::string text,
                             std::vector<InteractionCondition> conditions = {}) {
        return InteractionRule{.trigger = std::move(trigger), .conditions = std::move(conditions),
                               .effects = {say(std::move(text))}};
    };
    const auto spoken = [](Game& game, const std::function<bool()>& action) {
        // The last `say` of a rule is not awaited: let the previous line expire first.
        for (int i = 0; i < 600 && game.scene().floatingText().isVisible(); ++i) game.tick(0.05F);
        if (!action()) return std::string("<recusado>");
        std::string line;
        for (int i = 0; i < 600; ++i) {
            if (game.scene().floatingText().isVisible()) line = game.scene().floatingText().text();
            if (!line.empty() && !game.inCutscene()) break;
            game.tick(0.05F);
        }
        for (int i = 0; i < 400 && (game.inCutscene() || game.scene().player().moving()); ++i) {
            game.tick(0.05F);
        }
        return line.empty() ? std::string("<nada>") : line;
    };

    // Without wildcards nothing changes: an item with no rule gets no answer (C12 as before).
    {
        Game game(RoomPresets::firstRoom());
        game.setInteractions(RoomInteractions{{rule(InteractionTrigger::useItem("key", "red_box"),
                                                    "Abriu")}});
        game.changeSession([](SessionState& session) { session.addItem("pebble"); });
        REQUIRE(spoken(game, [&] { return game.useItemOnObject("pebble", "red_box"); })
                == "<nada>");
    }

    Game game(RoomPresets::firstRoom());
    // Wildcards listed first on purpose: specificity, not file order, decides.
    game.setInteractions(RoomInteractions{{
        rule(InteractionTrigger::useItem("*", "*"), "Isso nao funciona."),
        rule(InteractionTrigger::useItem("pebble", "*"), "Pedra nao serve."),
        rule(InteractionTrigger::useItem("*", "red_box"), "A caixa recusa."),
        rule(InteractionTrigger::interact("*"), "Nada de interessante."),
        rule(InteractionTrigger::useItem("key", "red_box"), "Abriu"),
        rule(InteractionTrigger::interact("blue_box"), "Azul",
             {InteractionCondition::make("flag_set", {"lit"})}),
    }});
    game.changeSession([](SessionState& session) {
        session.addItem("pebble");
        session.addItem("key");
        session.addItem("rope");
    });
    const auto use = [&](const char* item, const char* object) {
        return spoken(game, [&] { return game.useItemOnObject(item, object); });
    };
    REQUIRE(use("key", "red_box") == "Abriu");                // exact
    REQUIRE(use("pebble", "red_box") == "A caixa recusa.");   // `* obj` beats `item *`
    REQUIRE(use("pebble", "blue_box") == "Pedra nao serve."); // `item *`
    REQUIRE(use("rope", "blue_box") == "Isso nao funciona."); // `* *`
    REQUIRE(use("key", "blue_box") == "Isso nao funciona.");
    REQUIRE(use("ghost_item", "blue_box") == "<recusado>"); // not held: no walk, no rule

    // `[interact *]` answers the click; a specific rule whose condition fails falls through.
    const auto click = [&] { return spoken(game, [&] { game.onClick({430.0F, 410.0F}); return true; }); };
    REQUIRE(click() == "Nada de interessante.");
    game.changeSession([](SessionState& session) { session.setFlag("lit"); });
    REQUIRE(click() == "Azul");
}

TEST_CASE("testDialogueWithChoices") {
    Game game(RoomPresets::firstRoom());
    game.setInteractions(RoomInteractions{{{
        .trigger = InteractionTrigger::interact("blue_box"),
        .conditions = {},
        .effects = {InteractionEffect::make("start_dialogue", {"guard"}),
                    InteractionEffect::make("set_flag", {"talked"})},
    }}});
    game.setDialogues(guardDialogues());
    REQUIRE(dialogueReferencesError(game.scene().interactions(), game.scene().dialogues()).empty());

    game.onClick({430.0F, 410.0F});
    for (int i = 0; i < 200 && !game.dialogueActive(); ++i) game.tick(0.05F);
    REQUIRE((game.dialogueActive() && game.inCutscene()));
    // The node's line is the last step, so the menu opens with it still on screen.
    REQUIRE(game.awaitingDialogueChoice());
    REQUIRE((game.scene().floatingText().isVisible()
             && game.scene().floatingText().text() == "Alto la!"));
    REQUIRE(game.dialogueOptions().size() == 2); // no key yet: "key" is filtered out
    REQUIRE((game.dialogueOptions()[0]->id == "ask" && game.dialogueOptions()[1]->id == "bye"));

    // Modal: world clicks neither move the player nor end the conversation.
    game.onClick({200.0F, 600.0F});
    REQUIRE((!game.scene().player().moving() && game.awaitingDialogueChoice()));
    REQUIRE(!game.chooseDialogueOption(5));
    REQUIRE(!game.startDialogue("guard")); // already in cutscene

    // A reply that leads to a node is read before the node reopens.
    REQUIRE(game.chooseDialogueOption(0));
    REQUIRE((!game.awaitingDialogueChoice() && game.inCutscene()));
    REQUIRE(game.scene().floatingText().text() == "Resposta");
    REQUIRE(!game.chooseDialogueOption(0));
    REQUIRE(game.session().dialogueChoiceTaken("first", "guard", "ask"));
    game.tick(0.05F);
    REQUIRE(!game.awaitingDialogueChoice());
    game.onClick({200.0F, 600.0F}); // skip the reply
    game.tick(0.05F);
    REQUIRE(game.awaitingDialogueChoice());
    REQUIRE(game.scene().floatingText().text() == "Alto la!");
    REQUIRE((game.dialogueOptions().size() == 1 && game.dialogueOptions()[0]->id == "bye"));

    // change_room inside a reply waits for the dialogue and the rule that opened it.
    REQUIRE(game.chooseDialogueOption(0));
    REQUIRE(!game.dialogueActive());
    REQUIRE(!requestedRoom(game).has_value());
    REQUIRE(!game.session().hasFlag("talked"));
    game.tick(0.05F);
    REQUIRE(!game.inCutscene());
    REQUIRE(game.session().hasFlag("talked"));
    REQUIRE((requestedRoom(game) && *requestedRoom(game) == "gallery"));
    (void)consumeRequestedRoom(game);

    // With the key the conditional option shows; "ask" stays hidden (once, kept in session).
    game.changeSession([](SessionState& session) { session.addItem("brass_key"); });
    REQUIRE(game.startDialogue("guard"));
    REQUIRE(game.awaitingDialogueChoice());
    REQUIRE(game.dialogueOptions().size() == 2);
    REQUIRE((game.dialogueOptions()[0]->id == "key" && game.dialogueOptions()[1]->id == "bye"));
    REQUIRE(game.chooseDialogueOption(0));
    REQUIRE((!game.dialogueActive() && !game.inCutscene()));
    REQUIRE((game.session().hasFlag("guard_open") && !game.session().hasItem("brass_key")));
    REQUIRE(!game.startDialogue("ghost"));

    // Changing room ends the conversation and drops the old room's dialogues; progress stays.
    REQUIRE(game.startDialogue("guard"));
    REQUIRE(game.dialogueActive());
    Room gallery = RoomPresets::firstRoom();
    gallery.id = "gallery";
    game.loadRoom(gallery);
    REQUIRE((!game.dialogueActive() && !game.inCutscene() && game.scene().dialogues().empty()));
    REQUIRE(game.session().dialogueChoiceTaken("first", "guard", "ask"));

    // A node with no option left ends after its lines; validation guards the definitions.
    RoomDialogues invalid = guardDialogues();
    invalid.nodes[0].choices[0].next = "nowhere";
    std::string error;
    REQUIRE((!game.setDialogues(invalid, error)
             && error == "Destino de goto desconhecido: nowhere"));
    invalid = guardDialogues();
    invalid.nodes[0].lines.push_back(InteractionEffect::make("start_dialogue", {"guard"}));
    REQUIRE((!game.setDialogues(invalid, error)
             && error == "start_dialogue nao vale dentro de dialogos; use goto <no>"));
    RoomInteractions unknown{{{.trigger = InteractionTrigger::interact("blue_box"),
                               .effects = {InteractionEffect::make("start_dialogue", {"x"})}}}};
    REQUIRE(dialogueReferencesError(unknown, guardDialogues()) == "Dialogo desconhecido: x");

    DialogueChoice locked;
    locked.id = "locked";
    locked.text = "Segredo";
    locked.conditions = {InteractionCondition::make("flag_set", {"never"})};
    game.setDialogues(RoomDialogues{{DialogueNode{
            "lonely", {InteractionEffect::make("say", {"Silencio."})}, {locked}}}});
    REQUIRE(game.startDialogue("lonely"));
    REQUIRE((!game.dialogueActive() && game.scene().floatingText().text() == "Silencio."));
}

// change_room <room> <spawn>: the load places feet and facing there; an unknown spawn refuses it.
TEST_CASE("testRoomSpawns") {
    Room hall = RoomPresets::firstRoom();
    hall.id = "hall";
    hall.spawns = {{"door_left", {120.0F, 520.0F}, Facing::right},
                   {"door_right", {1150.0F, 450.0F}, Facing::left}};
    hall.playerAnimations["idle_left"] = hall.playerAnimations.at("idle");
    REQUIRE(hall.validationError().empty());
    REQUIRE(hall.entryPoint("")->feet.x == hall.playerStart.x);
    REQUIRE(hall.entryPoint("door_right")->facing == Facing::left);
    REQUIRE(!hall.entryPoint("window"));

    Game game(RoomPresets::firstRoom());
    game.setInteractions(RoomInteractions{{{
        .trigger = InteractionTrigger::interact("blue_box"),
        .conditions = {},
        .effects = {InteractionEffect::make("change_room", {"hall", "door_right"})},
    }}});
    std::vector<GameEvent> drained;
    game.drainEvents(drained);
    game.onClick({430.0F, 410.0F});
    for (int i = 0; i < 200 && game.pendingEvents().empty(); ++i) game.tick(0.05F);
    const auto* request = std::get_if<RoomChangeRequested>(&game.pendingEvents().front());
    REQUIRE((request && request->roomId == "hall" && request->spawnId == "door_right"));
    game.drainEvents(drained);

    std::string error;
    const SDL_FPoint before = game.scene().player().feet();
    REQUIRE(!game.applyRoom(hall, true, error, "window"));
    REQUIRE(error == "Spawn desconhecido na sala hall: window");
    REQUIRE((game.scene().room().id == "first" && game.pendingEvents().empty()));
    REQUIRE(near(game.scene().player().feet().x, before.x));

    REQUIRE(game.applyRoom(hall, true, error, "door_right"));
    REQUIRE(near(game.scene().player().feet().x, 1150.0F));
    REQUIRE(near(game.scene().player().feet().y, 450.0F));
    REQUIRE(game.scene().player().facing() == Facing::left);
    const auto& entered = std::get<RoomEntered>(game.pendingEvents().back());
    REQUIRE((entered.roomId == "hall" && entered.spawnId == "door_right"));
    // Standing still: idle_<facing> when the room has it, idle otherwise.
    REQUIRE(playerClipName(game.scene().player(), hall.playerAnimations) == "idle_left");

    // A live edit keeps feet and facing; another load without spawn uses playerStart.
    Room edited = hall;
    edited.playerFarSpeed += 5.0F;
    REQUIRE(game.applyRoom(edited, false, error));
    REQUIRE(game.scene().player().facing() == Facing::left);
    REQUIRE(game.applyRoom(hall, true, error, "door_left"));
    REQUIRE(game.scene().player().facing() == Facing::right);
    REQUIRE(playerClipName(game.scene().player(), hall.playerAnimations) == "idle");
    REQUIRE(game.applyRoom(hall, true, error));
    REQUIRE(near(game.scene().player().feet().x, hall.playerStart.x));
    REQUIRE(game.scene().player().facing() == Facing::down);

    // A spawn on an obstacle falls back to the nearest walkable point, like playerStart.
    Room blocked = hall;
    blocked.spawns = {{"inside_box", {865.0F, 573.0F}, Facing::up}};
    REQUIRE(game.applyRoom(blocked, true, error, "inside_box"));
    REQUIRE(game.scene().navigation().canStandAt(game.scene().player().feet()));

    // Invalid spawns never enter the simulation.
    Room invalid = hall;
    invalid.spawns.push_back({"door_left", {10.0F, 500.0F}, Facing::up});
    REQUIRE(invalid.validationError() == "ID de spawn invalido ou repetido");
    invalid.spawns = {{"far", {hall.width + 5.0F, 500.0F}, Facing::up}};
    REQUIRE(invalid.validationError() == "Spawn fora da sala: far");
}

// GameEvent order: loads, lines, cutscene edges, room requests. Live edits stay silent and a room
// change drops stale requests.
TEST_CASE("testGameEventQueue") {
    Room room = RoomPresets::firstRoom();
    Game game(room);
    std::vector<GameEvent> drained;
    game.drainEvents(drained);
    REQUIRE(drained.size() == 1);
    REQUIRE(std::get<RoomEntered>(drained[0]).roomId == "first");
    REQUIRE(game.pendingEvents().empty());

    std::string error;
    Room edited = room;
    edited.playerFarSpeed += 10.0F;
    REQUIRE(game.applyRoom(edited, false, error));
    REQUIRE(game.pendingEvents().empty()); // live edit: no RoomEntered

    game.setInteractions(RoomInteractions{{{
        .trigger = InteractionTrigger::interact("blue_box"),
        .conditions = {},
        .effects = {
            InteractionEffect::make("say", {"A"}),
            InteractionEffect::make("say", {"B"}),
            InteractionEffect::make("change_room", {"gallery"}),
        },
    }}});
    game.onClick({430.0F, 410.0F});
    for (int i = 0; i < 200 && !game.inCutscene(); ++i) game.tick(0.05F);
    game.onClick({200.0F, 600.0F}); // skip A
    game.tick(0.05F);               // B holds the queue: change_room still follows it
    REQUIRE((game.inCutscene() && game.scene().floatingText().text() == "B"));
    REQUIRE(!requestedRoom(game));
    game.onClick({200.0F, 600.0F}); // skip B
    game.tick(0.05F);               // change_room runs, the sequence ends, the request goes out
    REQUIRE(!game.inCutscene());

    const auto events = game.pendingEvents();
    REQUIRE(events.size() == 5);
    REQUIRE(std::get<LineSpoken>(events[0]).text == "A");
    REQUIRE(std::holds_alternative<CutsceneStarted>(events[1]));
    REQUIRE(std::get<LineSpoken>(events[2]).text == "B");
    REQUIRE(std::get<RoomChangeRequested>(events[3]).roomId == "gallery");
    REQUIRE(std::holds_alternative<CutsceneEnded>(events[4]));

    // Entering another room before the shell drained the queue drops the old request.
    Room other = RoomPresets::firstRoom();
    other.id = "other";
    game.loadRoom(other);
    REQUIRE(!requestedRoom(game));
    REQUIRE(std::get<RoomEntered>(game.pendingEvents().back()).roomId == "other");

    // drainEvents hands the events over and leaves the queue empty.
    drained.reserve(32);
    game.drainEvents(drained);
    REQUIRE(drained.size() == 5);
    REQUIRE(game.pendingEvents().empty());
}

// A click on a point the player can never reach: a single flood fill picks the nearest
// reachable cell and one A* walks there, even in the largest room the format allows.
TEST_CASE("testNearestReachableInLargeRoom") {
    Navigation navigation(Room::maxDimension, 2048.0F);
    // A closed ring: walls on columns 1 and 7 and rows 1 and 7; the player stands inside.
    for (int i = 1; i <= 7; ++i) {
        navigation.setBlocked(1, i, true);
        navigation.setBlocked(7, i, true);
        navigation.setBlocked(i, 1, true);
        navigation.setBlocked(i, 7, true);
    }
    const SDL_FPoint inside{112.0F, 112.0F}; // cell (3, 3)
    const SDL_FPoint farAway{8000.0F, 170.0F};
    const auto route = navigation.findPathToNearestReachable(inside, farAway);
    REQUIRE(!route.empty());
    // Nearest interior cell to the target: column 6, row 5 (centre 208, 176).
    REQUIRE((near(route.back().x, 208.0F) && near(route.back().y, 176.0F)));
    for (const SDL_FPoint step : route) REQUIRE(navigation.canStandAt(step));

    // A reachable target still gets the exact point.
    const auto direct = navigation.findPathToNearestReachable(inside, {200.0F, 90.0F});
    REQUIRE((!direct.empty() && near(direct.back().x, 200.0F) && near(direct.back().y, 90.0F)));
}

TEST_CASE("testCameraTargetFor") {
    Camera camera(2000.0F, 1000.0F);

    // Foco no centro da viewport produz offset zero.
    SDL_FPoint target = camera.targetFor({640.0F, 360.0F});
    REQUIRE(near(target.x, 0.0F));
    REQUIRE(near(target.y, 0.0F));

    // Foco livre: o alvo centraliza o pé do jogador na viewport.
    target = camera.targetFor({1000.0F, 600.0F});
    REQUIRE(near(target.x, 360.0F));
    REQUIRE(near(target.y, 240.0F));

    // Limites: offset nunca sai de [0, room - World].
    target = camera.targetFor({1900.0F, 900.0F});
    REQUIRE(near(target.x, 720.0F));
    REQUIRE(near(target.y, 280.0F));
    target = camera.targetFor({-500.0F, -500.0F});
    REQUIRE(near(target.x, 0.0F));
    REQUIRE(near(target.y, 0.0F));

    // targetFor é const: não altera a posição atual da câmera.
    camera.snapTo({1000.0F, 600.0F});
    const SDL_FPoint before = camera.position();
    (void)camera.targetFor({100.0F, 100.0F});
    REQUIRE(near(camera.position().x, before.x));
    REQUIRE(near(camera.position().y, before.y));

    // Foco não finito devolve a posição atual, sem propagar NaN.
    const SDL_FPoint nanTarget = camera.targetFor({std::nanf(""), 10.0F});
    REQUIRE(near(nanTarget.x, camera.position().x));
    REQUIRE(near(nanTarget.y, camera.position().y));
    const SDL_FPoint infTarget = camera.targetFor({10.0F, INFINITY});
    REQUIRE(near(infTarget.x, camera.position().x));
    REQUIRE(near(infTarget.y, camera.position().y));

    // Sala menor que a viewport: a câmera fica travada em (0, 0).
    Camera small(100.0F, 100.0F);
    target = small.targetFor({1200.0F, 700.0F});
    REQUIRE(near(target.x, 0.0F));
    REQUIRE(near(target.y, 0.0F));
}

// M2-04: where a layer lands on the screen is pure arithmetic (D6, D7), no window needed.
TEST_CASE("testLayerRect") {
    Room room;
    room.width = 2560.0F;
    room.height = 720.0F;
    const SDL_FPoint start{0.0F, 0.0F};
    const SDL_FPoint end{room.width - static_cast<float>(World::width), 0.0F}; // 1280

    // Default size = the room; factor 1 moves with the world.
    RoomLayer ground;
    SDL_FRect rect = layerRect(ground, room, start);
    REQUIRE((near(rect.x, 0.0F) && near(rect.y, 0.0F)));
    REQUIRE((near(rect.w, 2560.0F) && near(rect.h, 720.0F)));
    rect = layerRect(ground, room, end);
    REQUIRE(near(rect.x, -1280.0F));

    // Half factor: half of the camera shift, from the authored position.
    RoomLayer hills;
    hills.position = {100.0F, 40.0F};
    hills.size = {1920.0F, 640.0F};
    hills.scrollFactor = {0.5F, 0.5F};
    rect = layerRect(hills, room, start);
    REQUIRE((near(rect.x, 100.0F) && near(rect.y, 40.0F)));
    REQUIRE((near(rect.w, 1920.0F) && near(rect.h, 640.0F)));
    rect = layerRect(hills, room, {1280.0F, 80.0F});
    REQUIRE((near(rect.x, 100.0F - 640.0F) && near(rect.y, 0.0F)));

    // Factor 0: fixed on the screen at any camera.
    RoomLayer sky;
    sky.size = {1280.0F, 720.0F};
    sky.scrollFactor = {0.0F, 0.0F};
    rect = layerRect(sky, room, end);
    REQUIRE((near(rect.x, 0.0F) && near(rect.y, 0.0F)));
    REQUIRE((near(rect.w, 1280.0F) && near(rect.h, 720.0F)));

    // The room on the layer is only read for the default size; findLayer looks up by ID.
    room.layers = {ground, sky};
    room.layers[0].id = "ground";
    room.layers[1].id = "sky";
    REQUIRE(room.findLayer("sky") == &room.layers[1]);
    REQUIRE(room.findLayer("hills") == nullptr);
}

TEST_CASE("testHasLayers") {
    Room room;
    REQUIRE((!hasLayers(room, LayerPlane::back) && !hasLayers(room, LayerPlane::front)));
    RoomLayer foliage;
    foliage.id = "foliage";
    foliage.plane = LayerPlane::front;
    room.layers.push_back(foliage);
    // A front layer alone keeps the procedural backdrop (D8 looks only at `back`).
    REQUIRE((!hasLayers(room, LayerPlane::back) && hasLayers(room, LayerPlane::front)));
    RoomLayer ground;
    ground.id = "ground";
    room.layers.push_back(ground);
    REQUIRE(hasLayers(room, LayerPlane::back));
}

TEST_CASE("testLayerCoversViewport") {
    Room room;
    room.width = 2560.0F;
    room.height = 720.0F;

    // The GAME_DESIGN example: factor 0.2 needs 1280 + 1280 * 0.2 = 1536 px.
    RoomLayer sky;
    sky.size = {1600.0F, 720.0F};
    sky.scrollFactor = {0.2F, 0.0F};
    REQUIRE(layerCoversViewport(sky, room));
    sky.size.x = 1500.0F;
    REQUIRE(!layerCoversViewport(sky, room));
    sky.size.x = 1536.0F;
    REQUIRE(layerCoversViewport(sky, room));

    // A default-size layer with factor 1 always covers; one starting inside the screen does not.
    RoomLayer ground;
    REQUIRE(layerCoversViewport(ground, room));
    ground.position.x = 10.0F;
    REQUIRE(!layerCoversViewport(ground, room));

    // Too short on the vertical axis, or a foreground running past its own end.
    RoomLayer strip;
    strip.size = {2560.0F, 300.0F};
    REQUIRE(!layerCoversViewport(strip, room));
    RoomLayer foliage;
    foliage.scrollFactor = {1.3F, 1.0F};
    REQUIRE(!layerCoversViewport(foliage, room)); // 2560 - 1280 * 1.3 = 896 < 1280
    foliage.size = {2944.0F, 720.0F};             // 1280 + 1280 * 1.3
    REQUIRE(layerCoversViewport(foliage, room));

    // A room the size of the viewport has a single camera position.
    Room small;
    RoomLayer still;
    still.scrollFactor = {0.0F, 0.0F};
    REQUIRE(layerCoversViewport(still, small));

    // layerCoverSize agrees: at 0, 0, the minimum covers and one unit less on either side does
    // not (the ArtCheck warning quotes it).
    const auto agrees = [](RoomLayer layer, const Room& in) {
        layer.position = {0.0F, 0.0F};
        const SDL_FPoint minimum = layerCoverSize(layer, in);
        layer.size = minimum;
        const bool covers = layerCoversViewport(layer, in);
        layer.size = {minimum.x - 1.0F, minimum.y};
        const bool narrower = layerCoversViewport(layer, in);
        layer.size = {minimum.x, minimum.y - 1.0F};
        return covers && !narrower && !layerCoversViewport(layer, in);
    };
    REQUIRE((layerCoverSize(sky, room).x == 1536.0F && layerCoverSize(sky, room).y == 720.0F));
    REQUIRE((layerCoverSize(foliage, room).x == 2944.0F
             && layerCoverSize(ground, room).x == 2560.0F));
    REQUIRE((layerCoverSize(still, small).x == 1280.0F
             && layerCoverSize(still, small).y == 720.0F));
    for (const RoomLayer& example : {sky, ground, strip, foliage}) REQUIRE(agrees(example, room));
    REQUIRE(agrees(still, small));
}

// M2-13: the culling test of LayerRenderer. Any overlap with the 1280 x 720 viewport counts;
// touching an edge does not.
TEST_CASE("testIntersectsViewport") {
    REQUIRE(World::intersectsViewport({0.0F, 0.0F, 1280.0F, 720.0F}));
    REQUIRE(World::intersectsViewport({-5000.0F, -100.0F, 10000.0F, 1000.0F})); // larger
    REQUIRE(World::intersectsViewport({1279.5F, 300.0F, 100.0F, 10.0F}));       // right edge
    REQUIRE(World::intersectsViewport({-100.0F, 300.0F, 100.5F, 10.0F}));       // left edge
    REQUIRE(World::intersectsViewport({300.0F, -50.0F, 10.0F, 50.5F}));         // top edge
    REQUIRE(World::intersectsViewport({300.0F, 719.5F, 10.0F, 50.0F}));         // bottom edge
    REQUIRE(!World::intersectsViewport({1280.0F, 300.0F, 100.0F, 10.0F}));
    REQUIRE(!World::intersectsViewport({-100.0F, 300.0F, 100.0F, 10.0F}));
    REQUIRE(!World::intersectsViewport({300.0F, -50.0F, 10.0F, 50.0F}));
    REQUIRE(!World::intersectsViewport({300.0F, 720.0F, 10.0F, 50.0F}));
    // Beside the screen on one axis is enough, even when the other axis overlaps.
    REQUIRE(!World::intersectsViewport({2000.0F, 0.0F, 300.0F, 720.0F}));
    REQUIRE(!World::intersectsViewport({0.0F, -900.0F, 1280.0F, 300.0F}));
}

std::string readAll(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

TEST_CASE("testSaveRoundTrip") {
    const TempDirectory testDirectory("pointclick-save-tests");
    const std::filesystem::path& directory = testDirectory.path();
    SessionState session;
    session.setFlag("porta_aberta");
    session.setFlag("visitas", 3);
    session.setFlag("apagada");
    session.clearFlag("apagada");
    session.addItem("lanterna"); // inventory order, not alphabetical
    session.addItem("chave");
    session.setObjectVisible("first", "red_box", false);
    session.setObjectSolid("first", "red_box", false);
    session.setObjectSolid("gallery", "porta", true);
    session.setObjectSolid("gallery", "cofre", true);
    session.clearObjectSolidOverride("gallery", "cofre"); // cleared = not saved
    session.markDialogueChoice("gallery", "mesa", "gavetas");
    session.markDialogueChoice("first", "guarda", "oi");

    const SavedGame saved{"gallery", {220.5F, 460.25F}, session.snapshot()};
    REQUIRE((saved.session.flags.size() == 2 && saved.session.flags[0].id == "porta_aberta"));
    REQUIRE(saved.session.items == (std::vector<std::string>{"lanterna", "chave"}));
    REQUIRE(saved.session.objects.size() == 2);
    REQUIRE((saved.session.dialogueChoices.size() == 2
             && saved.session.dialogueChoices[0].roomId == "first"));

    const auto path = directory / "save.slot";
    std::string error;
    REQUIRE(SaveFiles::save(path, saved, error));
    REQUIRE(!std::filesystem::exists(directory / "save.slot.tmp"));
    const std::string firstWrite = readAll(path);
    REQUIRE(firstWrite.find("version = 3\n") != std::string::npos);
    REQUIRE(firstWrite.find("facing = down\n") != std::string::npos);
    REQUIRE(firstWrite.find("object.first.red_box.visible = 0\n") != std::string::npos);
    REQUIRE(firstWrite.find("dialogue = gallery/mesa/gavetas\n") != std::string::npos);
    REQUIRE(firstWrite.find("cofre") == std::string::npos);

    const SaveLoadResult loaded = SaveFiles::load(path);
    REQUIRE((loaded.save && loaded.error.empty()));
    REQUIRE(*loaded.save == saved);
    SessionState restored;
    restored.setFlag("antiga"); // replaced, not merged
    REQUIRE(restored.restore(loaded.save->session, error));
    REQUIRE(restored.snapshot() == session.snapshot());
    REQUIRE((!restored.hasFlag("antiga") && restored.flagValue("visitas") == 3));
    REQUIRE(restored.items() == session.items());
    REQUIRE(restored.objectVisibleOverride("first", "red_box") == false);
    REQUIRE(restored.objectSolidOverride("gallery", "porta") == std::optional<bool>(true));
    REQUIRE(!restored.objectSolidOverride("gallery", "cofre"));
    REQUIRE(restored.dialogueChoiceTaken("gallery", "mesa", "gavetas"));

    // Deterministic: the same progress built in another order writes the same bytes.
    SessionState reordered;
    reordered.markDialogueChoice("first", "guarda", "oi");
    reordered.markDialogueChoice("gallery", "mesa", "gavetas");
    reordered.setObjectSolid("gallery", "porta", true);
    reordered.setObjectSolid("first", "red_box", false);
    reordered.setObjectVisible("first", "red_box", false);
    reordered.setFlag("visitas", 3);
    reordered.setFlag("porta_aberta");
    reordered.addItem("lanterna");
    reordered.addItem("chave");
    REQUIRE(SaveFiles::save(path, {"gallery", {220.5F, 460.25F}, reordered.snapshot()}, error));
    REQUIRE(readAll(path) == firstWrite);
    REQUIRE(SaveFiles::serialize(*loaded.save) == firstWrite);

    // No file is no save and no error.
    const SaveLoadResult missing = SaveFiles::load(directory / "nenhum.slot");
    REQUIRE((!missing.save && missing.error.empty()));
}

// C4: the clip `set_animation` leaves an object in is progress. It survives leaving the room
// and the save (version 3), and comes back on its last frame instead of playing again.
TEST_CASE("testObjectAnimationPersists") {
    const TempDirectory testDirectory("pointclick-save-tests");
    const std::filesystem::path& directory = testDirectory.path();
    Room room = RoomPresets::firstRoom();
    room.id = "hall";
    const SpriteClip closed{.file = "door_closed.png"};
    const SpriteClip open{.file = "door_open.png",
                          .frameWidth = 8,
                          .frameHeight = 8,
                          .frames = 3,
                          .fps = 7.0F,
                          .loop = false};
    const SpriteClip sway{.file = "door_sway.png",
                          .frameWidth = 8,
                          .frameHeight = 8,
                          .frames = 2,
                          .fps = 4.0F,
                          .loop = false};
    SceneObject& door = room.scenery[1]; // red_box
    const std::string doorId = door.id;
    door.animations = {{"idle", closed}, {"open", open}, {"sway", sway}};
    SceneObject& lamp = room.scenery[0];
    const std::string lampId = lamp.id;
    lamp.animations = {{"idle", closed}, {"sway", sway}};
    Room elsewhere = RoomPresets::firstRoom();
    elsewhere.id = "elsewhere";

    const RoomInteractions rules{{
        {.trigger = InteractionTrigger::interact(doorId),
         .conditions = {InteractionCondition::make("flag_not_set", {"door_open"})},
         .effects = {InteractionEffect::make("set_flag", {"door_open"}),
                     InteractionEffect::make("set_solid", {doorId, "0"}),
                     InteractionEffect::make("set_animation", {doorId, "open"}),
                     InteractionEffect::make("play_animation", {lampId, "sway"}),
                     InteractionEffect::make("wait_animation", {doorId})}},
        // Afterwards: a passing play_animation over the saved state.
        {.trigger = InteractionTrigger::interact(doorId),
         .effects = {InteractionEffect::make("play_animation", {doorId, "sway"})}},
    }};
    const auto clickDoor = [&](Game& game) {
        const SDL_FRect bounds = game.scene().room().findObject(doorId)->bounds;
        game.onClick({bounds.x + bounds.w * 0.5F, bounds.y + bounds.h * 0.5F});
        for (int i = 0; i < 300; ++i) game.tick(0.05F);
        REQUIRE(!game.inCutscene());
    };
    const auto shownOpen = [&](const Game& game) {
        const AnimationPlayback* playback = game.scene().objectAnimation(doorId);
        // Already over: last frame on the very first render, nothing for a script to wait on.
        return playback && playback->name() == "open" && playback->finished(open)
               && open.frameAt(playback->interpolatedElapsed(0.0F)) == open.frames - 1
               && game.scene().animationFinished(doorId);
    };

    Game game(room);
    game.setInteractions(rules);
    REQUIRE(game.scene().objectAnimation(doorId)->name() == "idle");
    clickDoor(game);
    REQUIRE((game.session().hasFlag("door_open") && shownOpen(game)));
    REQUIRE(game.session().objectAnimation("hall", doorId) == "open");
    REQUIRE(game.session().objectAnimation("hall", lampId).empty()); // play_animation: not saved
    REQUIRE(game.scene().objectAnimation(lampId)->name() == "sway");

    // Leaving and coming back: the door is open at once; the lamp is back at its initial clip.
    game.loadRoom(elsewhere);
    REQUIRE(game.session().objectAnimation("hall", doorId) == "open");
    game.loadRoom(room);
    REQUIRE(shownOpen(game));
    REQUIRE(game.scene().objectAnimation(lampId)->name() == "idle");
    REQUIRE(!game.scene().isObjectSolid(*game.scene().room().findObject(doorId)));

    // play_animation stays of the moment: it shows now and is gone on the next visit.
    game.setInteractions(rules);
    clickDoor(game);
    REQUIRE(game.scene().objectAnimation(doorId)->name() == "sway");
    REQUIRE(game.session().objectAnimation("hall", doorId) == "open");
    game.loadRoom(elsewhere);
    game.loadRoom(room);
    REQUIRE(shownOpen(game));

    // A live edit of the same room (DebugEditor) keeps what is playing, as before.
    std::string error;
    REQUIRE(game.playObjectAnimation(doorId, "sway", true, error));
    REQUIRE(game.applyRoom(room, false, error));
    REQUIRE(game.scene().objectAnimation(doorId)->name() == "sway");

    // Save version 3: deterministic round-trip of the new key.
    const SavedGame saved = game.savedGame();
    const std::string text = SaveFiles::serialize(saved);
    REQUIRE(text.find("version = 3\n") != std::string::npos);
    REQUIRE(text.find("object.hall." + doorId + ".solid = 0\nobject.hall." + doorId
                      + ".animation = open\n")
            != std::string::npos);
    const SaveLoadResult parsed = SaveFiles::parse(text);
    REQUIRE((parsed.save && *parsed.save == saved));
    REQUIRE(SaveFiles::serialize(*parsed.save) == text);
    const auto path = directory / "animation.slot";
    REQUIRE(SaveFiles::save(path, saved, error));
    const SaveLoadResult loaded = SaveFiles::load(path);
    REQUIRE((loaded.save && *loaded.save == saved && readAll(path) == text));
    // An override with nothing but the clip is a state of its own.
    SessionState onlyClip;
    onlyClip.setObjectAnimation("hall", "window", "open");
    const SessionSnapshot clipSnapshot = onlyClip.snapshot();
    REQUIRE((clipSnapshot.objects.size() == 1 && clipSnapshot.validationError().empty()));
    REQUIRE(clipSnapshot.objects[0].animation == std::optional<std::string>("open"));
    REQUIRE(SaveFiles::parse(SaveFiles::serialize({"hall", {1.0F, 2.0F}, clipSnapshot}))
                    .save->session
            == clipSnapshot);

    // Loading the save: the door shows open from the first frame, without animating again.
    SessionState restored;
    REQUIRE(restored.restore(loaded.save->session, error));
    Game resumed(room, std::move(restored));
    REQUIRE((shownOpen(resumed) && resumed.session().hasFlag("door_open")));
    REQUIRE(resumed.savedGame().session == saved.session);

    // Version 2 files still load (no animation); the new key is refused in them by version.
    const std::string v2 = "version = 2\nroom = hall\nfeet = 10, 20\nfacing = up\n"
                           "flag.door_open = 1\nobject.hall."
                           + doorId + ".solid = 0\n";
    const SaveLoadResult older = SaveFiles::parse(v2);
    REQUIRE((older.save && older.save->facing == Facing::up));
    REQUIRE(older.save->session.objects.size() == 1);
    REQUIRE(!older.save->session.objects[0].animation);
    REQUIRE(older.save->session.objects[0].solidOverride == std::optional<bool>(false));
    REQUIRE(SaveFiles::parse(v2 + "object.hall." + doorId + ".animation = open\n").error
            == "Linha 7: Chave ou valor invalido: object.hall." + doorId + ".animation");
    const std::string v3 = "version = 3\nroom = hall\nfeet = 10, 20\n";
    REQUIRE(SaveFiles::parse(v3 + "object.hall.door.animation = a b\n").error
            == "Linha 4: Chave ou valor invalido: object.hall.door.animation");
    REQUIRE(SaveFiles::parse(v3 + "object.hall.door.animation = open\n").save);

    // A clip (or object) the room no longer has is harmless: the initial animation shows.
    SessionState stale;
    stale.setObjectAnimation("hall", doorId, "melted");
    stale.setObjectAnimation("hall", "removed_object", "open");
    stale.setObjectAnimation("hall", lampId, "not valid"); // refused: not an identifier
    REQUIRE(stale.objectAnimation("hall", lampId).empty());
    Game tolerant(room, std::move(stale));
    REQUIRE(tolerant.scene().objectAnimation(doorId)->name() == "idle");
    REQUIRE(tolerant.scene().objectAnimation(lampId)->name() == "idle");
    SessionSnapshot invalid = tolerant.session().snapshot();
    invalid.objects[0].animation = "a b";
    SessionState untouched;
    REQUIRE((!untouched.restore(invalid, error)
             && error.starts_with("Animacao invalida em hall.")));
}

TEST_CASE("testSaveRestoresPuzzleProgress") {
    const TempDirectory testDirectory("pointclick-save-tests");
    const std::filesystem::path& directory = testDirectory.path();
    const Room room = RoomPresets::firstRoom();
    const SDL_FPoint behindLock{865.0F, 573.0F}; // inside red_box's collision footprint
    Game game(room);
    game.setInteractions(RoomPresets::firstRoomInteractions());
    REQUIRE(!game.scene().navigation().canStandAt(behindLock));

    game.onClick({430.0F, 410.0F}); // blue_box: the key
    for (int i = 0; i < 300 && !game.session().hasItem("brass_key"); ++i) game.tick(0.05F);
    REQUIRE(game.session().hasItem("brass_key"));
    REQUIRE(game.useItemOnObject("brass_key", "red_box"));
    for (int i = 0; i < 300 && !game.session().hasFlag("red_box_unlocked"); ++i) game.tick(0.05F);
    for (int i = 0; i < 300 && (game.inCutscene() || game.scene().player().moving()); ++i) {
        game.tick(0.05F);
    }
    REQUIRE((game.session().hasFlag("red_box_unlocked") && !game.session().hasItem("brass_key")));
    REQUIRE(game.scene().navigation().canStandAt(behindLock));

    const auto path = directory / "puzzle.slot";
    std::string error;
    const SavedGame saved = game.savedGame();
    REQUIRE(saved.roomId == "first");
    REQUIRE(SaveFiles::save(path, saved, error));

    // A new process: the progress goes in before the room, then the feet go back.
    const SaveLoadResult loaded = SaveFiles::load(path);
    REQUIRE(loaded.save);
    SessionState progress;
    REQUIRE(progress.restore(loaded.save->session, error));
    Game resumed(room, std::move(progress));
    resumed.setInteractions(RoomPresets::firstRoomInteractions());
    const SDL_FPoint feet = resumed.placePlayerNear(loaded.save->feet);
    REQUIRE((near(feet.x, saved.feet.x) && near(feet.y, saved.feet.y)));
    REQUIRE(resumed.session().hasFlag("found_brass_key"));
    REQUIRE(resumed.session().hasFlag("red_box_unlocked"));
    REQUIRE(!resumed.session().hasItem("brass_key"));
    REQUIRE(!resumed.scene().isObjectSolid(resumed.scene().room().scenery[1]));
    REQUIRE(resumed.scene().navigation().canStandAt(behindLock));
    // The open box lets the route go straight through where it used to be.
    std::string ignored;
    REQUIRE(resumed.teleportPlayer({760.0F, 573.0F}, ignored));
    resumed.onClick({970.0F, 573.0F});
    for (int i = 0; i < 200 && resumed.scene().player().moving(); ++i) resumed.tick(0.05F);
    REQUIRE(near(resumed.scene().player().feet().x, 970.0F));
    REQUIRE(resumed.savedGame().session == saved.session);

    // Feet saved on a spot that is blocked now fall back to the nearest walkable point.
    Game locked(room);
    const SDL_FPoint fallback = locked.placePlayerNear(behindLock);
    REQUIRE(locked.scene().navigation().canStandAt(fallback));
    REQUIRE((!near(fallback.x, behindLock.x) || !near(fallback.y, behindLock.y)));
}

// Version 2 adds the facing; version 1 files keep loading (facing down) and cannot carry it.
TEST_CASE("testSaveFacingAndOlderVersions") {
    const TempDirectory testDirectory("pointclick-save-tests");
    const std::filesystem::path& directory = testDirectory.path();
    SavedGame saved{"gallery", {300.0F, 500.0F}, {}};
    saved.facing = Facing::left;
    const std::string text = SaveFiles::serialize(saved);
    REQUIRE(text.find("version = 3\nroom = gallery\nfeet = 300, 500\nfacing = left\n")
            != std::string::npos);
    const SaveLoadResult parsed = SaveFiles::parse(text);
    REQUIRE((parsed.save && *parsed.save == saved));

    const SaveLoadResult older = SaveFiles::parse("version = 1\nroom = first\nfeet = 10, 20\n"
                                                  "item = chave\n");
    REQUIRE((older.save && older.save->facing == Facing::down));
    REQUIRE(older.save->session.items == std::vector<std::string>{"chave"});
    REQUIRE(!SaveFiles::parse("version = 1\nroom = first\nfeet = 10, 20\nfacing = up\n").save);
    REQUIRE(SaveFiles::parse("version = 2\nroom = first\nfeet = 10, 20\n").save); // optional
    REQUIRE(SaveFiles::parse("version = 2\nroom = first\nfeet = 1, 2\nfacing = norte\n").error
            == "Linha 4: Chave ou valor invalido: facing");

    // The resumed player looks where it looked; saving it again gives the same bytes.
    Game game(RoomPresets::firstRoom());
    game.onClick({300.0F, 360.0F}); // walk left
    for (int i = 0; i < 200 && game.scene().player().moving(); ++i) game.tick(0.05F);
    REQUIRE(game.scene().player().facing() == Facing::left);
    const auto path = directory / "facing.slot";
    std::string error;
    REQUIRE(SaveFiles::save(path, game.savedGame(), error));
    const SaveLoadResult loaded = SaveFiles::load(path);
    REQUIRE((loaded.save && loaded.save->facing == Facing::left));
    Game resumed(RoomPresets::firstRoom());
    REQUIRE(resumed.scene().player().facing() == Facing::down);
    (void)resumed.placePlayerNear(loaded.save->feet, loaded.save->facing);
    REQUIRE(resumed.scene().player().facing() == Facing::left);
    REQUIRE(resumed.savedGame() == *loaded.save);

    // A save edited by hand in a Windows editor (UTF-8 BOM, CRLF) still loads.
    const auto edited = directory / "bom.slot";
    std::ofstream(edited, std::ios::binary)
            << "\xEF\xBB\xBF" << "version = 2\r\nroom = gallery\r\nfeet = 300, 500\r\n";
    const SaveLoadResult fromEditor = SaveFiles::load(edited);
    REQUIRE((fromEditor.save && fromEditor.save->roomId == "gallery"));
}

// Floats are written as the shortest plain decimal that reads back the same, not with
// max_digits10 noise ("53.3333321"), and never follow the process locale.
TEST_CASE("testShortestNumbersInSave") {
    REQUIRE(TextFormat::number(300.0F) == "300");
    REQUIRE(TextFormat::number(0.1F) == "0.1");
    REQUIRE(TextFormat::number(-0.25F) == "-0.25");
    REQUIRE(TextFormat::number(1150.5F) == "1150.5");
    REQUIRE(TextFormat::number(53.333333F) == "53.333332");
    REQUIRE(TextFormat::number(100000.0F) == "100000"); // no exponent
    REQUIRE(TextFormat::number(0.0F) == "0");

    const float samples[]{53.333333F, 0.1F, 1.0F / 3.0F, 16777217.0F, 1234.5678F, 0.000123F,
                          -719.99994F, std::numeric_limits<float>::max(),
                          std::numeric_limits<float>::min(),
                          -std::numeric_limits<float>::denorm_min()};
    for (const float sample : samples) {
        const std::string text = TextFormat::number(sample);
        REQUIRE((text.find('e') == std::string::npos && text.size() < 64));
        float back = 0.0F;
        const auto result = std::from_chars(text.data(), text.data() + text.size(), back);
        REQUIRE((result.ec == std::errc{} && result.ptr == text.data() + text.size()));
        REQUIRE(back == sample);
    }

    SavedGame saved{"gallery", {53.333333F, 0.1F}, {}};
    const std::string text = SaveFiles::serialize(saved);
    REQUIRE(text.find("feet = 53.333332, 0.1\n") != std::string::npos);
    const SaveLoadResult parsed = SaveFiles::parse(text);
    REQUIRE((parsed.save && *parsed.save == saved));

    // A decimal-comma locale changes nothing in the file.
    const std::locale previous;
    const std::string previousC = std::setlocale(LC_ALL, nullptr);
    for (const char* name : {"pt_BR.UTF-8", "de_DE.UTF-8"}) {
        try {
            std::locale::global(std::locale(name));
        } catch (const std::runtime_error&) {
            continue; // not installed here
        }
        REQUIRE(SaveFiles::serialize(saved) == text);
        const SaveLoadResult localized = SaveFiles::parse(text);
        REQUIRE((localized.save && *localized.save == saved));
    }
    std::locale::global(previous);
    std::setlocale(LC_ALL, previousC.c_str());
}

TEST_CASE("testBadSaveFiles") {
    const TempDirectory testDirectory("pointclick-save-tests");
    const std::filesystem::path& directory = testDirectory.path();
    const auto errorOf = [](const std::string_view text) {
        const SaveLoadResult result = SaveFiles::parse(text);
        REQUIRE(!result.save);
        return result.error;
    };
    const std::string header = "version = 1\nroom = first\nfeet = 10, 20\n";
    REQUIRE(SaveFiles::parse(header + "# ok\nflag.a = -2\n").save);
    REQUIRE(errorOf("") == "Save vazio ou sem version");
    REQUIRE(errorOf("# so comentario\n") == "Save vazio ou sem version");
    REQUIRE(errorOf("version = 4\nroom = first\n") == "Linha 1: Versao de save desconhecida: 4");
    REQUIRE(errorOf("version = 0\n") == "Linha 1: Versao de save desconhecida: 0");
    REQUIRE(errorOf("room = first\nversion = 1\n") == "Linha 1: A primeira chave deve ser version");
    REQUIRE(errorOf(header + "camera = 1, 2\n") == "Linha 4: Chave desconhecida: camera");
    REQUIRE(errorOf(header + "item = chave!\n") == "Linha 4: Chave ou valor invalido: item");
    REQUIRE(errorOf(header + "item = chave\nitem = chave\n") == "Linha 5: Item repetido: chave");
    REQUIRE(errorOf(header + "flag.a = 1\nflag.a = 2\n") == "Linha 5: Chave repetida: flag.a");
    REQUIRE(errorOf(header + "flag.a = 0\n") == "Linha 4: Chave ou valor invalido: flag.a");
    REQUIRE(errorOf(header + "flag.a b = 1\n") == "Linha 4: Chave ou valor invalido: flag.a b");
    REQUIRE(errorOf(header + "object.first.box.visible = 2\n")
            == "Linha 4: Chave ou valor invalido: object.first.box.visible");
    REQUIRE(errorOf(header + "object.first.box.color = 1\n")
            == "Linha 4: Chave ou valor invalido: object.first.box.color");
    REQUIRE(errorOf(header + "dialogue = a/b\n") == "Linha 4: Chave ou valor invalido: dialogue");
    REQUIRE(errorOf(header + "item chave\n") == "Linha 4: Esperado chave = valor");
    REQUIRE(errorOf("version = 1\nroom = sala x\n") == "Linha 2: Chave ou valor invalido: room");
    REQUIRE(errorOf("version = 1\nroom = first\nfeet = nan, 1\n")
            == "Linha 3: Chave ou valor invalido: feet");
    REQUIRE(errorOf("version = 1\nfeet = 1, 2\n") == "Falta a chave room");
    REQUIRE(errorOf("version = 1\nroom = first\n") == "Falta a chave feet");

    // An invalid snapshot never touches the progress in place.
    SessionState session;
    session.addItem("chave");
    SessionSnapshot invalid;
    invalid.items = {"ok", "nao ok"};
    std::string error;
    REQUIRE((!session.restore(invalid, error) && error == "Item invalido: nao ok"));
    REQUIRE((session.hasItem("chave") && !session.hasItem("ok")));

    // Boot: missing = new game quietly; refused = new game, the file kept as .bad (or left
    // alone under --no-save); a room that no longer loads keeps the progress in the start room.
    const auto rooms = directory / "save-rooms";
    std::filesystem::create_directories(rooms);
    REQUIRE(RoomFiles::save(rooms / "first.room", RoomPresets::firstRoom(), error));
    RoomLibrary library;
    REQUIRE(library.open(rooms, error));
    const auto slot = directory / "boot.slot";
    const auto bad = directory / "boot.slot.bad";
    for (const RefusedSave mode : {RefusedSave::quarantine, RefusedSave::keep}) {
        ResumeResult none = SaveFiles::resume(slot, library, mode);
        REQUIRE((!none.save && none.error.empty()));
        REQUIRE((!std::filesystem::exists(slot) && !std::filesystem::exists(bad)));
    }

    std::ofstream(slot) << "version = 2\nroom = sumida\nfeet = 10, 20\nfacing = up\n"
                           "flag.porta = 1\nitem = chave\nobject.sumida.cofre.visible = 0\n";
    ResumeResult moved = SaveFiles::resume(slot, library, RefusedSave::quarantine);
    REQUIRE((moved.save && moved.bundle && moved.error.empty()));
    REQUIRE(moved.warning.starts_with("Sala sumida: "));
    REQUIRE((moved.bundle->room.id == "first" && moved.save->roomId == "first"));
    const Room start = RoomPresets::firstRoom();
    REQUIRE((moved.save->feet.x == start.playerStart.x
             && moved.save->feet.y == start.playerStart.y));
    REQUIRE(moved.save->facing == Facing::down);
    REQUIRE(moved.save->session.items == std::vector<std::string>{"chave"});
    REQUIRE((moved.save->session.flags.size() == 1 && moved.save->session.objects.size() == 1));
    REQUIRE((std::filesystem::exists(slot) && !std::filesystem::exists(bad)));

    // D11: with RefusedSave::keep (--no-save) a refused save is reported the same way and stays
    // on disk byte for byte, with no .bad beside it; both ways of being refused.
    const std::string lostRoom = "version = 1\nroom = sumida\nfeet = 10, 20\n";
    std::ofstream(slot) << lostRoom;
    ResumeResult keptRoom = SaveFiles::resume(slot, library, RefusedSave::keep, "inexistente.room");
    REQUIRE((!keptRoom.save && !keptRoom.bundle && keptRoom.error.starts_with("Sala sumida: ")));
    REQUIRE((readAll(slot) == lostRoom && !std::filesystem::exists(bad)));
    const std::string corrupt = "version = 9\n# nao mexa\n";
    std::ofstream(slot) << corrupt;
    ResumeResult kept = SaveFiles::resume(slot, library, RefusedSave::keep);
    REQUIRE((!kept.save && !kept.bundle && kept.warning.empty()));
    REQUIRE(kept.error == "Linha 1: Versao de save desconhecida: 9");
    REQUIRE((readAll(slot) == corrupt && !std::filesystem::exists(bad)));
    REQUIRE(!std::filesystem::exists(directory / "boot.slot.tmp"));

    // Refused only when the start room does not load either.
    std::ofstream(slot) << lostRoom;
    ResumeResult gone =
            SaveFiles::resume(slot, library, RefusedSave::quarantine, "inexistente.room");
    REQUIRE((!gone.save && !gone.bundle && gone.warning.empty()));
    REQUIRE((gone.error.starts_with("Sala sumida: ")
             && gone.error.find("; inexistente.room: ") != std::string::npos));
    REQUIRE(!std::filesystem::exists(slot));
    REQUIRE(readAll(bad).find("room = sumida") != std::string::npos);

    std::ofstream(slot) << "version = 9\n";
    ResumeResult future = SaveFiles::resume(slot, library, RefusedSave::quarantine);
    REQUIRE((!future.save && future.error == "Linha 1: Versao de save desconhecida: 9"));
    REQUIRE(!std::filesystem::exists(slot));
    REQUIRE(readAll(bad) == "version = 9\n"); // the newest refused one
    REQUIRE((future.setAside && gone.setAside && !kept.setAside));

    // A rename that fails (a non-empty folder sits where .bad goes) is reported, not hidden.
    std::filesystem::remove(bad);
    std::filesystem::create_directory(bad);
    std::ofstream(bad / "keep.txt") << "x";
    std::ofstream(slot) << "version = 9\n";
    ResumeResult stuck = SaveFiles::resume(slot, library, RefusedSave::quarantine);
    REQUIRE((!stuck.save && !stuck.setAside));
    REQUIRE(stuck.error.starts_with("Linha 1: Versao de save desconhecida: 9 ("));
    REQUIRE(readAll(slot) == "version = 9\n"); // still there
    std::filesystem::remove_all(bad);
    std::ofstream(bad) << "version = 9\n"; // as the next checks expect it

    // A good save is never touched, in either mode (the older .bad stays too).
    const std::string good = "version = 1\nroom = first\nfeet = 300, 600\nitem = chave\n";
    std::ofstream(slot) << good;
    for (const RefusedSave mode : {RefusedSave::quarantine, RefusedSave::keep}) {
        ResumeResult ok = SaveFiles::resume(slot, library, mode);
        REQUIRE((ok.save && ok.bundle && ok.error.empty()));
        REQUIRE((ok.bundle->room.id == "first" && ok.save->session.items.size() == 1));
        REQUIRE((readAll(slot) == good && readAll(bad) == "version = 9\n"));
    }
}

TEST_CASE("testAtomicSaveFailureKeepsPrevious") {
    const TempDirectory testDirectory("pointclick-save-tests");
    const std::filesystem::path& directory = testDirectory.path();
    const auto path = directory / "atomic.slot";
    std::string error;
    SavedGame saved{"first", {100.0F, 600.0F}, {}};
    saved.session.items = {"chave"};
    REQUIRE(SaveFiles::save(path, saved, error));
    const std::string previous = readAll(path);

    // Missing folder: the write fails and creates nothing.
    REQUIRE(!SaveFiles::save(directory / "nao-existe" / "atomic.slot", saved, error));
    REQUIRE(!error.empty());
    REQUIRE(!std::filesystem::exists(directory / "nao-existe"));

    // The temporary cannot be written (a folder sits on its name): the old save survives.
    std::filesystem::create_directory(directory / "atomic.slot.tmp");
    saved.session.items = {"outra"};
    error.clear();
    REQUIRE((!SaveFiles::save(path, saved, error) && !error.empty()));
    REQUIRE(readAll(path) == previous);
    std::filesystem::remove(directory / "atomic.slot.tmp");

    // Invalid data is refused before any write.
    saved.session.items = {"nao ok"};
    REQUIRE((!SaveFiles::save(path, saved, error) && error == "Item invalido: nao ok"));
    REQUIRE(readAll(path) == previous);
}

TEST_CASE("testAutosavePolicy") {
    Game game(RoomPresets::firstRoom());
    game.setInteractions(RoomInteractions{{{
        .trigger = InteractionTrigger::interact("blue_box"),
        .conditions = {},
        .effects = {
            InteractionEffect::make("say", {"Pesada."}), // blocking: not the last step
            InteractionEffect::make("set_flag", {"looked"}),
        },
    }}});

    AutosavePolicy autosave;
    // WILL and DID background are one trip: one write.
    const SavedGame* first = autosave.enterBackground(game);
    REQUIRE((first && first->roomId == "first"));
    autosave.markWritten();
    REQUIRE(!autosave.enterBackground(game));
    REQUIRE(autosave.inBackground());
    // Back and away again with nothing new: the file already has it.
    autosave.enterForeground();
    REQUIRE(!autosave.enterBackground(game));
    REQUIRE(!autosave.quit(game));

    // A failed write is retried on the next trip, still once per trip.
    autosave.enterForeground();
    game.changeSession([](SessionState& session) { session.setFlag("progresso"); });
    REQUIRE(autosave.enterBackground(game));
    REQUIRE(!autosave.enterBackground(game)); // DID after WILL, the write failed
    autosave.enterForeground();
    REQUIRE(autosave.enterBackground(game));
    autosave.markWritten();
    autosave.enterForeground();

    // Mid-cutscene the snapshot stays the last stable one.
    game.onClick({430.0F, 410.0F});
    for (int i = 0; i < 300 && !game.inCutscene(); ++i) game.tick(0.05F);
    REQUIRE(game.inCutscene());
    game.changeSession([](SessionState& session) { session.setFlag("meio_da_cena"); });
    autosave.capture(game);
    REQUIRE(!autosave.enterBackground(game)); // nothing stable that is not on disk yet
    const auto& stable = autosave.stable()->session.flags;
    REQUIRE(std::none_of(stable.begin(), stable.end(),
                         [](const auto& flag) { return flag.id == "meio_da_cena"; }));
    autosave.enterForeground();

    // Once the sequence ends, quitting writes the finished state.
    game.onClick({200.0F, 600.0F}); // skip the line
    for (int i = 0; i < 20 && game.inCutscene(); ++i) game.tick(0.05F);
    REQUIRE((!game.inCutscene() && game.session().hasFlag("looked")));
    const SavedGame* atQuit = autosave.quit(game);
    REQUIRE((atQuit && atQuit->session == game.session().snapshot()));
    autosave.markWritten();
    REQUIRE(!autosave.quit(game)); // SDL_EVENT_QUIT then TERMINATING

    // Entering a room is a checkpoint: written when it differs from the file, so a crash costs
    // at most the current room; never the half-done state of a cutscene.
    REQUIRE(!autosave.checkpoint(game)); // the file already has this
    game.changeSession([](SessionState& session) { session.setFlag("outra_sala"); });
    const SavedGame* entered = autosave.checkpoint(game);
    REQUIRE((entered && entered->session == game.session().snapshot()));
    REQUIRE(autosave.checkpoint(game)); // the write failed: still pending
    autosave.markWritten();
    REQUIRE(!autosave.checkpoint(game));
    game.onClick({430.0F, 410.0F});
    for (int i = 0; i < 300 && !game.inCutscene(); ++i) game.tick(0.05F);
    REQUIRE(game.inCutscene());
    game.changeSession([](SessionState& session) { session.setFlag("no_meio"); });
    REQUIRE(!autosave.checkpoint(game));
}

// M2-02 (caracterização): trava a profundidade e o picking de hoje antes do `baseline` (M2 F3).
// A ordem de desenho em si é privada ao SceneRenderer (std::stable_sort ascendente por depth(),
// o player entra com feet.y); aqui fica o critério público que ela usa, e os pixels da ordem
// ficam em testDepthDrawOrderPixels (tests/SpriteTests.cpp).
TEST_CASE("testDepthOrderAndPickingOverlap") {
    Room room;
    room.id = "depth";
    // Ordem do vetor diferente da ordem de profundidade: back tem a base mais acima.
    const SceneObject front{{500.0F, 350.0F, 200.0F, 200.0F},
                            {40, 200, 40, 255},
                            SceneObjectType::decoration,
                            {},
                            "front",
                            {},
                            "idle"};
    const SceneObject back{{400.0F, 300.0F, 200.0F, 200.0F},
                           {200, 40, 40, 255},
                           SceneObjectType::decoration,
                           {},
                           "back",
                           {},
                           "idle"};
    // Mesma base de front (empate), declarado depois dele no vetor.
    const SceneObject tie{{550.0F, 400.0F, 100.0F, 150.0F},
                          {40, 40, 200, 255},
                          SceneObjectType::decoration,
                          {},
                          "tie",
                          {},
                          "idle"};
    room.scenery = {front, back, tie};
    // Valor de hoje: depth() = bounds.y + bounds.h, o pé do retângulo.
    REQUIRE(near(back.depth(), 500.0F));
    REQUIRE(near(front.depth(), 550.0F));
    REQUIRE(near(tie.depth(), 550.0F));

    // (1) A mesma ordenação do SceneRenderer, sobre o critério público depth() e feet.y.
    struct DrawItem {
        float depth;
        std::string id;
    };
    const auto drawOrder = [&](const float feetY) {
        std::vector<DrawItem> items;
        for (const SceneObject& object : room.scenery) items.push_back({object.depth(), object.id});
        items.push_back({feetY, "player"});
        std::stable_sort(items.begin(), items.end(),
                         [](const DrawItem& a, const DrawItem& b) { return a.depth < b.depth; });
        std::vector<std::string> ids;
        for (const DrawItem& item : items) ids.push_back(item.id);
        return ids;
    };
    REQUIRE(drawOrder(520.0F) == std::vector<std::string>{"back", "player", "front", "tie"});
    // Pé empatado com a base: o player entra por último, então desenha por cima.
    REQUIRE(drawOrder(550.0F) == std::vector<std::string>{"back", "front", "tie", "player"});
    REQUIRE(drawOrder(400.0F) == std::vector<std::string>{"player", "back", "front", "tie"});

    // (2) O picking escolhe o de maior depth() no ponto sobreposto.
    const auto rule = [](std::string objectId) {
        return InteractionRule{.trigger = InteractionTrigger::interact(std::move(objectId))};
    };
    const RoomInteractions all{{rule("front"), rule("back"), rule("tie")}};
    SessionState session;
    const SDL_FPoint backAndFront{520.0F, 380.0F};
    // x = 620: fora de back, cuja borda direita (600) ainda conta no SDL_PointInRectFloat.
    const SDL_FPoint frontAndTie{620.0F, 450.0F};
    const SDL_FPoint backOnly{450.0F, 320.0F};
    const auto picked = [&](const SessionState& progress, const RoomInteractions& rules,
                            const SDL_FPoint point) {
        const SceneObject* object = pickInteractiveObject(room, progress, rules, point);
        return object ? object->id : std::string{};
    };
    REQUIRE(picked(session, all, backAndFront) == "front");
    REQUIRE(picked(session, all, backOnly) == "back");
    REQUIRE(picked(session, all, {900.0F, 600.0F}).empty());
    // (3) Empate de depth(): vence o último do vetor, o mesmo que desenha por cima.
    REQUIRE(picked(session, all, frontAndTie) == "tie");

    // Só conta objeto com regra: sem regra, front fica de fora e back aparece por baixo.
    const RoomInteractions withoutFront{{rule("back"), rule("tie")}};
    REQUIRE(picked(session, withoutFront, backAndFront) == "back");
    REQUIRE(picked(session, withoutFront, frontAndTie) == "tie");
    // O curinga dá regra a todo objeto visível.
    const RoomInteractions wildcard{{rule(std::string(InteractionTrigger::wildcard))}};
    REQUIRE(picked(session, wildcard, backAndFront) == "front");
    // Só conta objeto visível: escondido pela sessão, o de trás é escolhido.
    session.setObjectVisible(room.id, "front", false);
    REQUIRE(picked(session, all, backAndFront) == "back");
    session.setObjectVisible(room.id, "tie", false);
    REQUIRE(picked(session, all, frontAndTie).empty());
}

// M2-02 (caracterização): o ponto de chegada de hoje, antes do `baseline` (M2 F3).
TEST_CASE("testApproachPointNonSolid") {
    Room room;
    room.id = "approach";
    // Não sólido: centro da base de bounds, mesmo com uma base de colisão declarada.
    const SceneObject lamp{{300.0F, 350.0F, 80.0F, 150.0F},
                           {200, 200, 80, 255},
                           SceneObjectType::decoration,
                           {10.0F, 120.0F, 40.0F, 20.0F},
                           "lamp",
                           {},
                           "idle"};
    // Sólido com collisionFootprint: centro da base da colisão (não muda no M2).
    const SceneObject desk{{700.0F, 380.0F, 200.0F, 160.0F},
                           {120, 80, 40, 255},
                           SceneObjectType::solid,
                           {20.0F, 100.0F, 120.0F, 40.0F},
                           "desk",
                           {},
                           "idle"};
    // Sólido sem collisionFootprint: a colisão é bounds inteiro, chegada no pé de bounds.
    const SceneObject crate{{1000.0F, 400.0F, 100.0F, 100.0F},
                            {90, 90, 90, 255},
                            SceneObjectType::solid,
                            {},
                            "crate",
                            {},
                            "idle"};
    room.scenery = {lamp, desk, crate};
    SessionState session;

    const auto expectPoint = [](const SDL_FPoint actual, const float x, const float y) {
        INFO("chegada em " << actual.x << "," << actual.y);
        REQUIRE((near(actual.x, x) && near(actual.y, y)));
    };
    expectPoint(interactionApproachPoint(room, lamp, session), 340.0F, 500.0F);
    expectPoint(interactionApproachPoint(room, desk, session), 780.0F, 520.0F);
    expectPoint(interactionApproachPoint(room, crate, session), 1050.0F, 500.0F);

    // A regra segue a colisão da sessão, não o tipo autorado.
    session.setObjectSolid(room.id, "desk", false);
    expectPoint(interactionApproachPoint(room, desk, session), 800.0F, 540.0F);
    session.setObjectSolid(room.id, "lamp", true);
    expectPoint(interactionApproachPoint(room, lamp, session), 330.0F, 490.0F);

    // A chegada passa por Room::clampDestination: base acima do chão andável (y = 300) desce
    // para ele.
    const SceneObject shelf{{100.0F, 100.0F, 60.0F, 120.0F},
                            {60, 60, 60, 255},
                            SceneObjectType::decoration,
                            {},
                            "shelf",
                            {},
                            "idle"};
    expectPoint(interactionApproachPoint(room, shelf, session), 130.0F, 300.0F);
}

// M2-18: picking e ponto de chegada seguem a baseline (D5). Sem baseline, os mesmos números da
// caracterização da M2-02 (testDepthOrderAndPickingOverlap, testApproachPointNonSolid).
TEST_CASE("testBaselinePickingAndApproach") {
    const auto makeObject = [](std::string id, const SDL_FRect bounds,
                               const SceneObjectType type = SceneObjectType::decoration,
                               const SDL_FRect footprint = {}) {
        SceneObject object{};
        object.bounds = bounds;
        object.type = type;
        object.collisionFootprint = footprint;
        object.id = std::move(id);
        return object;
    };
    const auto rule = [](std::string objectId) {
        return InteractionRule{.trigger = InteractionTrigger::interact(std::move(objectId))};
    };
    const auto picked = [](const Room& room, const SessionState& session,
                           const RoomInteractions& rules, const SDL_FPoint point) {
        const SceneObject* object = pickInteractiveObject(room, session, rules, point);
        return object ? object->id : std::string{};
    };
    const auto expectPoint = [](const SDL_FPoint actual, const float x, const float y) {
        INFO("chegada em " << actual.x << "," << actual.y);
        REQUIRE((near(actual.x, x) && near(actual.y, y)));
    };

    SUBCASE("picking: a baseline inverte a ordem do retângulo") {
        Room room;
        room.id = "baseline";
        // tall tem o pé de bounds mais baixo (500), mas a baseline curta o põe atrás (300).
        SceneObject tall = makeObject("tall", {400.0F, 200.0F, 200.0F, 300.0F});
        tall.baseline = 100.0F;
        const SceneObject low = makeObject("low", {450.0F, 300.0F, 200.0F, 150.0F});
        // Empata com low (380 + 70 = 450) e vem depois no vetor.
        SceneObject tie = makeObject("tie", {500.0F, 380.0F, 100.0F, 100.0F});
        tie.baseline = 70.0F;
        room.scenery = {tall, low, tie};
        REQUIRE(near(tall.depth(), 300.0F));
        REQUIRE(near(low.depth(), 450.0F));
        REQUIRE(near(tie.depth(), 450.0F));

        const RoomInteractions all{{rule("tall"), rule("low"), rule("tie")}};
        SessionState session;
        const SDL_FPoint tallAndLow{470.0F, 350.0F};
        const SDL_FPoint allThree{550.0F, 400.0F};
        const SDL_FPoint tallOnly{420.0F, 250.0F};
        REQUIRE(picked(room, session, all, tallAndLow) == "low");
        REQUIRE(picked(room, session, all, tallOnly) == "tall");
        // Empate de depth(): vence o último do vetor.
        REQUIRE(picked(room, session, all, allThree) == "tie");
        // Sem regra não conta: sem low, tall aparece por baixo.
        const RoomInteractions withoutLow{{rule("tall"), rule("tie")}};
        REQUIRE(picked(room, session, withoutLow, tallAndLow) == "tall");
        // Oculto não conta.
        session.setObjectVisible(room.id, "tie", false);
        REQUIRE(picked(room, session, all, allThree) == "low");
        session.setObjectVisible(room.id, "low", false);
        REQUIRE(picked(room, session, all, allThree) == "tall");

        // Sem as baselines, a ordem volta a ser a do pé do retângulo.
        room.scenery[0].baseline.reset();
        room.scenery[2].baseline.reset();
        SessionState fresh;
        REQUIRE(picked(room, fresh, all, tallAndLow) == "tall");
        REQUIRE(picked(room, fresh, all, allThree) == "tall");
    }

    SUBCASE("chegada: objeto não sólido pisa na baseline") {
        Room room;
        room.id = "approach";
        room.scenery = {makeObject("lamp", {300.0F, 350.0F, 80.0F, 150.0F},
                                   SceneObjectType::decoration, {10.0F, 120.0F, 40.0F, 20.0F})};
        SceneObject& lamp = room.scenery[0];
        SessionState session;
        expectPoint(interactionApproachPoint(room, lamp, session), 340.0F, 500.0F);
        lamp.baseline = 0.0F;
        expectPoint(interactionApproachPoint(room, lamp, session), 340.0F, 350.0F);
        lamp.baseline = 60.0F;
        expectPoint(interactionApproachPoint(room, lamp, session), 340.0F, 410.0F);
        lamp.baseline = 150.0F; // = bounds.h: igual a não ter baseline
        expectPoint(interactionApproachPoint(room, lamp, session), 340.0F, 500.0F);

        // set_solid alterna os ramos no mesmo objeto: sólido ignora a baseline.
        lamp.baseline = 60.0F;
        session.setObjectSolid(room.id, "lamp", true);
        expectPoint(interactionApproachPoint(room, lamp, session), 330.0F, 490.0F);
        session.setObjectSolid(room.id, "lamp", false);
        expectPoint(interactionApproachPoint(room, lamp, session), 340.0F, 410.0F);

        // A chegada passa por clampDestination: a baseline acima do chão andável (y = 300) desce
        // para ele, embora o pé de bounds (450) já estivesse no chão.
        SceneObject banner = makeObject("banner", {200.0F, 250.0F, 60.0F, 200.0F});
        expectPoint(interactionApproachPoint(room, banner, session), 230.0F, 450.0F);
        banner.baseline = 20.0F;
        expectPoint(interactionApproachPoint(room, banner, session), 230.0F, 300.0F);
    }

    SUBCASE("chegada: objeto sólido continua no centro da base de colisão") {
        Room room;
        room.id = "solid";
        SceneObject desk = makeObject("desk", {700.0F, 380.0F, 200.0F, 160.0F},
                                      SceneObjectType::solid, {20.0F, 100.0F, 120.0F, 40.0F});
        desk.baseline = 30.0F;
        SceneObject crate = makeObject("crate", {1000.0F, 400.0F, 100.0F, 100.0F},
                                       SceneObjectType::solid);
        crate.baseline = 20.0F;
        room.scenery = {desk, crate};
        SessionState session;
        expectPoint(interactionApproachPoint(room, desk, session), 780.0F, 520.0F);
        expectPoint(interactionApproachPoint(room, crate, session), 1050.0F, 500.0F);
        // Liberado pela sessão, passa a pisar na baseline.
        session.setObjectSolid(room.id, "desk", false);
        expectPoint(interactionApproachPoint(room, desk, session), 800.0F, 410.0F);
    }

    SUBCASE("sem baseline: os números da M2-02 não mudam") {
        Room room;
        room.id = "depth";
        room.scenery = {
            makeObject("front", {500.0F, 350.0F, 200.0F, 200.0F}),
            makeObject("back", {400.0F, 300.0F, 200.0F, 200.0F}),
            makeObject("tie", {550.0F, 400.0F, 100.0F, 150.0F}),
            makeObject("lamp", {300.0F, 350.0F, 80.0F, 150.0F}, SceneObjectType::decoration,
                       {10.0F, 120.0F, 40.0F, 20.0F}),
            makeObject("desk", {700.0F, 380.0F, 200.0F, 160.0F}, SceneObjectType::solid,
                       {20.0F, 100.0F, 120.0F, 40.0F}),
            makeObject("crate", {1000.0F, 400.0F, 100.0F, 100.0F}, SceneObjectType::solid),
            makeObject("shelf", {100.0F, 100.0F, 60.0F, 120.0F})};
        const RoomInteractions all{{rule("front"), rule("back"), rule("tie")}};
        const auto expectM202 = [&] {
            const SessionState session;
            REQUIRE(picked(room, session, all, {520.0F, 380.0F}) == "front");
            REQUIRE(picked(room, session, all, {450.0F, 320.0F}) == "back");
            REQUIRE(picked(room, session, all, {620.0F, 450.0F}) == "tie");
            expectPoint(interactionApproachPoint(room, room.scenery[3], session), 340.0F, 500.0F);
            expectPoint(interactionApproachPoint(room, room.scenery[4], session), 780.0F, 520.0F);
            expectPoint(interactionApproachPoint(room, room.scenery[5], session), 1050.0F, 500.0F);
            expectPoint(interactionApproachPoint(room, room.scenery[6], session), 130.0F, 300.0F);
        };
        expectM202();
        // baseline = bounds.h em todos é o mesmo que nenhuma.
        for (SceneObject& object : room.scenery) object.baseline = object.bounds.h;
        expectM202();
    }

    SUBCASE("alcance segue o ponto de chegada novo") {
        // Espelha kMaxInteractionReachPixels (src/game/Interaction.cpp).
        const float reach = static_cast<float>(Navigation::cellSize) * 3.0F;
        Room room;
        room.id = "reach";
        room.scenery = {makeObject("lamp", {300.0F, 350.0F, 80.0F, 150.0F})};
        SceneObject& lamp = room.scenery[0];
        SessionState session;
        const SDL_FPoint nearOld{340.0F, 500.0F + reach - 0.5F};
        REQUIRE(isWithinInteractionReach(room, lamp, session, nearOld));

        lamp.baseline = 60.0F; // chegada em (340, 410)
        REQUIRE(isWithinInteractionReach(room, lamp, session, {340.0F, 410.0F + reach - 0.5F}));
        REQUIRE(!isWithinInteractionReach(room, lamp, session, {340.0F, 410.0F + reach + 0.5F}));
        REQUIRE(!isWithinInteractionReach(room, lamp, session, nearOld));

        // Decorativo sobre superfície sólida: vale quando a chegada cai dentro da mesa acolchoada
        // (560..840 x 392..508); com a baseline acima dela, só a distância ao ponto conta.
        room.scenery.push_back(
                makeObject("table", {600.0F, 400.0F, 200.0F, 100.0F}, SceneObjectType::solid));
        room.scenery.push_back(makeObject("key", {680.0F, 340.0F, 40.0F, 100.0F}));
        SceneObject& key = room.scenery.back();
        const SDL_FPoint belowTable{700.0F, 568.0F}; // 60 da mesa acolchoada, 128 de (700, 440)
        REQUIRE(isWithinInteractionReach(room, key, session, belowTable));
        key.baseline = 20.0F; // chegada em (700, 360), fora da mesa
        REQUIRE(!isWithinInteractionReach(room, key, session, belowTable));
        REQUIRE(isWithinInteractionReach(room, key, session, {700.0F, 360.0F + reach - 0.5F}));
    }
}

// M2-22 (D2): a hotspot is a scene object in gameplay, only without art. Clicking it runs its
// rule, use_item works, hide_object takes it out of picking, a solid hotspot is an invisible wall
// the route goes around, walk_to stops at its approach point; animation effects are refused with
// a message about the hotspot, play/set_animation and wait_animation alike.
// `visible = 0`: the room declares the object hidden, the session's override wins over it, and
// revealing it is progress (kept by room changes and by the save, still version 3).
TEST_CASE("testObjectStartsHidden") {
    Room room = RoomPresets::firstRoom();
    room.playerStart = {300.0F, 520.0F};
    room.scenery = {{{600.0F, 380.0F, 100.0F, 160.0F},
                     {180, 180, 180, 255},
                     SceneObjectType::solid,
                     {0.0F, 120.0F, 100.0F, 40.0F},
                     "crate",
                     {},
                     "idle"}};
    room.scenery[0].visible = false;
    const SDL_FPoint onCrate{650.0F, 400.0F};
    const SDL_FPoint base{650.0F, 520.0F};
    RoomInteractions rules;
    const auto parsed = InteractionFiles::parse("[interact crate]\nobject_hidden crate\n"
                                                "set_flag wrong\n\n[interact crate]\n"
                                                "object_visible crate\nset_flag seen\n",
                                                &room);
    REQUIRE(parsed.interactions);
    std::string error;

    Game game(room);
    REQUIRE(game.setInteractions(*parsed.interactions, error));
    const auto hidden = [&] {
        const SceneObject& crate = *game.scene().room().findObject("crate");
        return !game.scene().isObjectVisible("crate") && !game.scene().isObjectSolid(crate)
               && game.scene().pick(onCrate) == nullptr
               && game.scene().navigation().canStandAt(base);
    };
    REQUIRE(hidden());
    REQUIRE(!game.session().objectVisibleOverride("first", "crate"));
    REQUIRE(game.session().snapshot().objects.empty()); // the definition is not progress
    REQUIRE(!game.scene().isObjectVisible("nobody"));

    // Revealed: drawn, solid and clickable, with the navigation rebuilt.
    const auto show = [](const bool visible) {
        return [visible](SessionState& session) {
            session.setObjectVisible("first", "crate", visible);
        };
    };
    game.changeSession(show(true));
    REQUIRE(game.scene().isObjectVisible("crate"));
    REQUIRE(!game.scene().navigation().canStandAt(base));
    REQUIRE(game.scene().pick(onCrate) != nullptr);
    game.onClick(onCrate);
    for (int i = 0; i < 200; ++i) game.tick(0.05F);
    REQUIRE((game.session().hasFlag("seen") && !game.session().hasFlag("wrong")));

    // Loading the room again and editing it live keep the reveal; so does the save.
    REQUIRE(game.applyRoom(room, true, error));
    REQUIRE(game.scene().isObjectVisible("crate"));
    REQUIRE(game.applyRoom(room, false, error));
    REQUIRE(game.scene().isObjectVisible("crate"));
    const std::string text = SaveFiles::serialize(game.savedGame());
    REQUIRE(text.find("version = 3\n") != std::string::npos);
    REQUIRE(text.find("object.first.crate.visible = 1\n") != std::string::npos);
    const SaveLoadResult saved = SaveFiles::parse(text);
    REQUIRE(saved.save);
    SessionState restored;
    REQUIRE(restored.restore(saved.save->session, error));
    REQUIRE(Game(room, restored).scene().isObjectVisible("crate"));
    // Progress from before the room had the key: no override, so the room decides.
    REQUIRE(!Game(room, SessionState{}).scene().isObjectVisible("crate"));

    game.changeSession(show(false));
    REQUIRE(hidden());
}

TEST_CASE("testHotspotGameplay") {
    Room room = RoomPresets::firstRoom();
    room.id = "gallery";
    room.playerStart = {250.0F, 520.0F};
    room.scenery = {
        {{200.0F, 120.0F, 120.0F, 100.0F},
         {180, 180, 180, 255},
         SceneObjectType::decoration,
         {},
         "window",
         {},
         "idle"},
        // Blocks the floor from 300 to 600; the way around is below it.
        {{600.0F, 300.0F, 60.0F, 300.0F},
         {180, 180, 180, 255},
         SceneObjectType::solid,
         {0.0F, 0.0F, 60.0F, 300.0F},
         "invisible_wall",
         {},
         "idle"},
    };
    for (SceneObject& object : room.scenery) object.hotspot = true;
    REQUIRE(room.validationError().empty());
    const SDL_FRect windowBounds = room.scenery[0].bounds;
    const SDL_FPoint windowCenter{windowBounds.x + windowBounds.w * 0.5F,
                                  windowBounds.y + windowBounds.h * 0.5F};
    const SDL_FRect wall = room.scenery[1].worldCollisionFootprint();
    const SDL_FPoint insideWall{wall.x + wall.w * 0.5F, wall.y + wall.h * 0.5F};

    const RoomInteractions rules{{
        {.trigger = InteractionTrigger::interact("window"),
         .conditions = {InteractionCondition::make("flag_set", {"window_seen"})},
         .effects = {InteractionEffect::make("walk_to", {"invisible_wall"}),
                     InteractionEffect::make("set_flag", {"at_wall"})}},
        {.trigger = InteractionTrigger::interact("window"),
         .effects = {InteractionEffect::make("say", {"Uma janela pintada."}),
                     InteractionEffect::make("set_flag", {"window_seen"})}},
        {.trigger = InteractionTrigger::useItem("brass_key", "window"),
         .effects = {InteractionEffect::make("say", {"A chave quebrou o vidro."}),
                     InteractionEffect::make("hide_object", {"window"})}},
    }};
    Game game(room);
    game.setInteractions(rules);
    const auto settle = [&] {
        for (int i = 0; i < 1200 && (game.inCutscene() || game.scene().player().moving()); ++i) {
            game.tick(0.05F);
        }
        REQUIRE((!game.inCutscene() && !game.scene().player().moving()));
    };

    // Picking: the window has rules; the wall has none and is not picked, like any object.
    REQUIRE(game.scene().pick(windowCenter));
    REQUIRE(game.scene().pick(windowCenter)->id == "window");
    REQUIRE(!game.scene().pick(insideWall));

    // Clicking the window walks there and runs its rule.
    game.onClick(windowCenter);
    for (int i = 0; i < 600 && game.scene().floatingText().text() != "Uma janela pintada."; ++i) {
        game.tick(0.05F);
    }
    REQUIRE(game.scene().floatingText().text() == "Uma janela pintada.");
    settle();
    REQUIRE(game.session().hasFlag("window_seen"));

    // The invisible wall blocks the floor, and a walk across goes around it.
    REQUIRE(!game.scene().navigation().canStandAt(insideWall));
    std::string error;
    REQUIRE(game.teleportPlayer({250.0F, 450.0F}, error));
    game.onClick({1000.0F, 450.0F});
    REQUIRE(game.scene().player().moving());
    bool wentBelow = false;
    for (int i = 0; i < 1200 && game.scene().player().moving(); ++i) {
        game.tick(0.05F);
        const SDL_FPoint feet = game.scene().player().feet();
        REQUIRE(!SDL_PointInRectFloat(&feet, &wall));
        wentBelow = wentBelow || feet.y > wall.y + wall.h;
    }
    REQUIRE(wentBelow);
    REQUIRE(near(game.scene().player().feet().x, 1000.0F));
    REQUIRE(near(game.scene().player().feet().y, 450.0F));

    // walk_to a solid hotspot stops within reach of it, outside the wall.
    game.onClick(windowCenter);
    settle();
    REQUIRE(game.session().hasFlag("at_wall"));
    const SDL_FPoint stop = game.scene().player().feet();
    REQUIRE(!SDL_PointInRectFloat(&stop, &wall));
    REQUIRE(isWithinInteractionReach(game.scene().room(), game.scene().room().scenery[1],
                                     game.session(), stop));

    // set_solid off frees the floor; on again blocks it.
    game.changeSession([](SessionState& session) {
        session.setObjectSolid("gallery", "invisible_wall", false);
    });
    REQUIRE(game.scene().navigation().canStandAt(insideWall));
    game.changeSession([](SessionState& session) {
        session.setObjectSolid("gallery", "invisible_wall", true);
    });
    REQUIRE(!game.scene().navigation().canStandAt(insideWall));

    // use_item on the hotspot runs its rule; hide_object takes it out of picking.
    REQUIRE(!game.useItemOnObject("brass_key", "window"));
    game.changeSession([](SessionState& session) { session.addItem("brass_key"); });
    REQUIRE(game.useItemOnObject("brass_key", "window"));
    settle();
    REQUIRE(!game.scene().isObjectVisible("window"));
    REQUIRE(!game.scene().pick(windowCenter));
    REQUIRE(!game.useItemOnObject("brass_key", "window"));
    game.changeSession(
            [](SessionState& session) { session.setObjectVisible("gallery", "window", true); });
    REQUIRE(game.scene().pick(windowCenter));

    // A hidden solid hotspot does not block the floor, as with any object.
    game.changeSession([](SessionState& session) {
        session.setObjectVisible("gallery", "invisible_wall", false);
    });
    REQUIRE(game.scene().navigation().canStandAt(insideWall));

    // Animation effects on a hotspot are refused with a message about the hotspot, the three
    // of them; on a missing object the message stays the old one.
    for (const auto& [keyword, args] :
         std::vector<std::pair<std::string, std::vector<std::string>>>{
             {"set_animation", {"window", "open"}},
             {"play_animation", {"window", "idle"}},
             {"wait_animation", {"window"}}}) {
        INFO(keyword);
        const RoomInteractions bad{{
            {.trigger = InteractionTrigger::interact("window"),
             .effects = {InteractionEffect::make(keyword, args)}},
        }};
        REQUIRE(!game.setInteractions(bad, error));
        REQUIRE(error == "Hotspot nao tem animacao: window");
    }
    // The editor's direct play says the same.
    REQUIRE(!game.playObjectAnimation("window", "idle", true, error));
    REQUIRE(error == "Hotspot nao tem animacao: window");
}
