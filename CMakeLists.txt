cmake_minimum_required(VERSION 3.26)
project(pointclick VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_C_COMPILER_LAUNCHER AND NOT CMAKE_CXX_COMPILER_LAUNCHER)
    find_program(POINTCLICK_COMPILER_CACHE NAMES sccache ccache)
    if(POINTCLICK_COMPILER_CACHE)
        set(CMAKE_C_COMPILER_LAUNCHER "${POINTCLICK_COMPILER_CACHE}")
        set(CMAKE_CXX_COMPILER_LAUNCHER "${POINTCLICK_COMPILER_CACHE}")
    endif()
endif()

include(cmake/Dependencies.cmake)
# Optional format/format-check targets (changed lines only; outside ALL and CTest).
include(cmake/ClangFormat.cmake)

# One warning set for every target. /W4 already reports shadowing (C4456-C4459) and narrowing
# conversions (C4244, C4267), the MSVC counterparts of -Wshadow and -Wconversion.
if(MSVC)
    set(POINTCLICK_WARNINGS /W4 /permissive-)
    set(POINTCLICK_KEEP_ASSERTS /UNDEBUG)
else()
    set(POINTCLICK_WARNINGS -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        # GCC's -Wextra flags every designated initializer that leaves a defaulted member out.
        list(APPEND POINTCLICK_WARNINGS -Wno-missing-field-initializers)
    endif()
    set(POINTCLICK_KEEP_ASSERTS -UNDEBUG)
endif()

# Turn this on where the build is known to be clean; by default local builds only report.
option(POINTCLICK_WARNINGS_AS_ERRORS "Treat the project's warnings as errors (not the dependencies')" OFF)
if(POINTCLICK_WARNINGS_AS_ERRORS)
    if(MSVC)
        list(APPEND POINTCLICK_WARNINGS /WX)
    else()
        list(APPEND POINTCLICK_WARNINGS -Werror)
    endif()
endif()

option(POINTCLICK_ENABLE_TOOLS "In-game DEBUG editor and its overlay (OFF for store builds)" ON)

# One static library per layer, so the linker rejects a forbidden dependency:
#   game <- content, input <- ui <- graphics <- tools (optional) <- executable
# Domain: rules, definitions and state. No rendering, no file I/O.
add_library(pointclick_game STATIC
        src/game/ActionCatalog.cpp
        src/game/Autosave.cpp
        src/game/Animation.cpp
        src/game/Camera.cpp
        src/game/Dialogue.cpp
        src/game/FloatingText.cpp
        src/game/Game.cpp
        src/game/Interaction.cpp
        src/game/Navigation.cpp
        src/game/ObjectAnimations.cpp
        src/game/Player.cpp
        src/game/Room.cpp
        src/game/RoomLayer.cpp
        src/game/Scene.cpp
        src/game/ScriptRunner.cpp
        src/game/SessionState.cpp
        src/game/SpriteClip.cpp
        src/game/TriggerCatalog.cpp
        src/game/RoomParameters.cpp)
target_compile_features(pointclick_game PUBLIC cxx_std_20)
target_include_directories(pointclick_game PUBLIC src ${POINTCLICK_SDL3_INCLUDE_DIRS})
# The domain calls non-inline SDL_rect.h helpers; the include check below keeps it to value types.
target_link_libraries(pointclick_game PUBLIC SDL3::SDL3)

# Content files <-> validated definitions, asset layout.
add_library(pointclick_content STATIC
        src/content/ActorFiles.cpp
        src/content/ArtCheck.cpp
        src/content/ContentCheck.cpp
        src/content/DialogueFiles.cpp
        src/content/InteractionFiles.cpp
        src/content/ObjectFields.cpp
        src/content/RoomFiles.cpp
        src/content/RoomLibrary.cpp
        src/content/SaveFiles.cpp
        src/content/SpriteFields.cpp
        src/content/TextFormat.cpp)
target_link_libraries(pointclick_content PUBLIC pointclick_game)

# Devices -> abstract actions and viewport points; consumer chain.
add_library(pointclick_input STATIC
        src/input/InputSystem.cpp
        src/input/InputRouter.cpp)
target_link_libraries(pointclick_input PUBLIC pointclick_game)

# Gameplay UI consumers in viewport space.
add_library(pointclick_ui STATIC
        src/ui/DialogueMenu.cpp
        src/ui/SpeechLayout.cpp
        src/ui/TextLayout.cpp)
target_link_libraries(pointclick_ui PUBLIC pointclick_input)

# Read-only presentation.
add_library(pointclick_graphics STATIC
        src/graphics/EntityRenderer.cpp
        src/graphics/LayerRenderer.cpp
        src/graphics/Renderer.cpp
        src/graphics/RoomBackdropRenderer.cpp
        src/graphics/SceneRenderer.cpp
        src/graphics/SpriteLibrary.cpp
        src/graphics/DialogueMenuRenderer.cpp
        src/graphics/FontLibrary.cpp
        src/graphics/GamepadCursorRenderer.cpp
        src/graphics/SpeechRenderer.cpp
        src/graphics/TextRenderer.cpp)
target_link_libraries(pointclick_graphics PUBLIC pointclick_ui PRIVATE SDL3_ttf::SDL3_ttf)

set(POINTCLICK_LAYER_TARGETS pointclick_game pointclick_content pointclick_input
        pointclick_ui pointclick_graphics)
if(POINTCLICK_ENABLE_TOOLS)
    # Optional editor: another input consumer and another render overlay.
    add_library(pointclick_tools STATIC
            src/debug/CommandCatalog.cpp
            src/debug/CommandConsole.cpp
            src/debug/CommandScript.cpp
            src/debug/DebugEditor.cpp
            src/debug/DebugOverlay.cpp
            src/debug/DiagnosticsOverlay.cpp
            src/debug/EditorParameters.cpp)
    target_link_libraries(pointclick_tools PUBLIC pointclick_content pointclick_graphics)
    target_compile_definitions(pointclick_tools PUBLIC POINTCLICK_TOOLS=1)
    list(APPEND POINTCLICK_LAYER_TARGETS pointclick_tools)
endif()

# Command-line parsing without SDL, so tests can link it apart from Application.
add_library(pointclick_cli STATIC src/core/CommandLine.cpp)
target_link_libraries(pointclick_cli PUBLIC pointclick_game)
if(POINTCLICK_ENABLE_TOOLS)
    # --exec / --exec-file are tool options: a store build neither parses nor documents them.
    target_compile_definitions(pointclick_cli PUBLIC POINTCLICK_TOOLS=1)
endif()

add_executable(pointclick src/main.cpp src/core/Application.cpp)
target_link_libraries(pointclick PRIVATE pointclick_cli)
if(POINTCLICK_ENABLE_TOOLS)
    target_link_libraries(pointclick PRIVATE pointclick_tools) # brings content + graphics
else()
    target_link_libraries(pointclick PRIVATE pointclick_content pointclick_graphics)
endif()

foreach(target ${POINTCLICK_LAYER_TARGETS} pointclick_cli pointclick)
    target_compile_options(${target} PRIVATE ${POINTCLICK_WARNINGS})
endforeach()

set_property(GLOBAL PROPERTY CTEST_TARGETS_ADDED 1)
include(CTest)
if(BUILD_TESTING)
    # doctest: one TEST_CASE per test function, so a failure names the case and the line and the
    # other cases still run. Its implementation and main() are compiled once, here; the library
    # links nothing of the project, so each test executable keeps its own per-layer link.
    pointclick_require_doctest()
    add_library(pointclick_test_main STATIC tests/support/DoctestMain.cpp)
    target_include_directories(pointclick_test_main PUBLIC tests)
    target_link_libraries(pointclick_test_main PUBLIC doctest::doctest)
    # Rooms built in C++ exist only here: the shipped binary never links them.
    add_library(pointclick_test_support STATIC tests/support/RoomPresets.cpp)
    target_include_directories(pointclick_test_support PUBLIC tests)
    target_link_libraries(pointclick_test_support PUBLIC pointclick_game)
    target_compile_options(pointclick_test_support PRIVATE ${POINTCLICK_WARNINGS})
    # F3: the headless walkthrough driver plays the shipped rooms (assets/rooms) with a simulated
    # clock. It links the domain and content only, so the store build runs it as well.
    add_library(pointclick_walkthrough_support STATIC tests/support/WalkthroughDriver.cpp)
    target_link_libraries(pointclick_walkthrough_support PUBLIC pointclick_content
            pointclick_test_support doctest::doctest)
    target_compile_options(pointclick_walkthrough_support PRIVATE ${POINTCLICK_WARNINGS})
    target_compile_definitions(pointclick_walkthrough_support PRIVATE
            POINTCLICK_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    # GameTests links the domain and content only: gameplay runs without any renderer.
    add_executable(pointclick_tests tests/GameTests.cpp)
    target_link_libraries(pointclick_tests PRIVATE pointclick_content pointclick_test_support)
    # One TEST_CASE per playground room (assets/rooms), played from the real files.
    add_executable(pointclick_walkthrough_tests tests/WalkthroughTests.cpp)
    target_link_libraries(pointclick_walkthrough_tests PRIVATE pointclick_walkthrough_support)
    add_executable(pointclick_sprite_tests tests/SpriteTests.cpp)
    # content and the test fixtures come with the walkthrough driver (the door playground frame).
    target_link_libraries(pointclick_sprite_tests PRIVATE pointclick_graphics
            pointclick_walkthrough_support)
    target_compile_definitions(pointclick_sprite_tests PRIVATE
            POINTCLICK_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    # Text layout links ui/ only: wrapping is tested with fake metrics, no window or GPU.
    add_executable(pointclick_text_tests tests/TextLayoutTests.cpp)
    target_link_libraries(pointclick_text_tests PRIVATE pointclick_ui)
    add_executable(pointclick_cli_tests tests/CommandLineTests.cpp)
    if(POINTCLICK_ENABLE_TOOLS)
        # The --exec runner (debug/CommandScript) is tested with the options that start it;
        # pointclick_tools brings content.
        target_link_libraries(pointclick_cli_tests PRIVATE pointclick_cli pointclick_tools)
    else()
        target_link_libraries(pointclick_cli_tests PRIVATE pointclick_cli pointclick_content)
    endif()
    target_compile_definitions(pointclick_cli_tests PRIVATE
            POINTCLICK_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    set(POINTCLICK_TEST_TARGETS pointclick_tests pointclick_walkthrough_tests
            pointclick_sprite_tests pointclick_text_tests pointclick_cli_tests)
    if(POINTCLICK_ENABLE_TOOLS)
        add_executable(pointclick_editor_tests tests/EditorTests.cpp)
        target_link_libraries(pointclick_editor_tests PRIVATE pointclick_tools pointclick_test_support)
        target_compile_definitions(pointclick_editor_tests PRIVATE
                POINTCLICK_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        list(APPEND POINTCLICK_TEST_TARGETS pointclick_editor_tests)
    endif()
    # The regression checks must also run in Release builds. doctest's REQUIRE does not look at
    # NDEBUG; POINTCLICK_KEEP_ASSERTS stays for any plain assert() a test helper may still use.
    # One CTest entry per executable; pick cases with the doctest command line, e.g.
    #   build/debug/pointclick_tests --test-case="testSave*"
    foreach(test_target IN LISTS POINTCLICK_TEST_TARGETS)
        target_link_libraries(${test_target} PRIVATE pointclick_test_main)
        target_compile_options(${test_target} PRIVATE ${POINTCLICK_WARNINGS}
                ${POINTCLICK_KEEP_ASSERTS})
        add_test(NAME ${test_target} COMMAND ${test_target})
    endforeach()
    # The real executable: --check exits 0 on the shipped rooms and non-zero on a broken folder.
    add_test(NAME pointclick_check_assets
            COMMAND pointclick --rooms ${CMAKE_CURRENT_SOURCE_DIR}/assets/rooms --check)
    add_test(NAME pointclick_check_broken_rooms
            COMMAND pointclick --rooms ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/broken_rooms --check)
    set_tests_properties(pointclick_check_broken_rooms PROPERTIES WILL_FAIL TRUE)
    # Missing art is a warning: the folder is reported ("aviso:") and --check still exits 0.
    add_test(NAME pointclick_check_missing_art
            COMMAND pointclick --rooms ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/missing_art/rooms --check)
    # A second run for the text: with PASS_REGULAR_EXPRESSION, CTest ignores the exit code.
    add_test(NAME pointclick_check_missing_art_report
            COMMAND pointclick --rooms ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/missing_art/rooms --check)
    set_tests_properties(pointclick_check_missing_art_report PROPERTIES
            PASS_REGULAR_EXPRESSION "aviso: first.room: sprites/ghost.png: PNG ausente")
    # M2-24: a hotspot no rule names is a warning too (exit 0); the report names the room.
    add_test(NAME pointclick_check_hotspot_rules
            COMMAND pointclick --rooms ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/hotspot_rules/rooms --check)
    add_test(NAME pointclick_check_hotspot_rules_report
            COMMAND pointclick --rooms ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/hotspot_rules/rooms --check)
    set_tests_properties(pointclick_check_hotspot_rules_report PROPERTIES
            PASS_REGULAR_EXPRESSION "aviso: gallery.room: Hotspot window sem regra propria em gallery.rules")
    if(POINTCLICK_ENABLE_TOOLS)
        # F2: --exec with no window on the shipped rooms. The brass key unlocks red_box (exit 0,
        # and a second run for the text, since PASS_REGULAR_EXPRESSION ignores the exit code);
        # a failing command exits non-zero.
        set(POINTCLICK_EXEC_KEY_ARGS --rooms ${CMAKE_CURRENT_SOURCE_DIR}/assets/rooms
                --exec "give brass_key" --exec "use brass_key red_box" --exec state)
        add_test(NAME pointclick_exec_assets COMMAND pointclick ${POINTCLICK_EXEC_KEY_ARGS})
        add_test(NAME pointclick_exec_assets_report COMMAND pointclick ${POINTCLICK_EXEC_KEY_ARGS})
        set_tests_properties(pointclick_exec_assets_report PROPERTIES
                PASS_REGULAR_EXPRESSION "flags: red_box_unlocked=1")
        # F3: --room <sala> <spawn> with a spawn the shipped rooms now have (exit 0, and a second
        # run for the text); an unknown spawn exits non-zero.
        set(POINTCLICK_EXEC_SPAWN_ARGS --rooms ${CMAKE_CURRENT_SOURCE_DIR}/assets/rooms
                --room gallery from_first --exec state)
        add_test(NAME pointclick_exec_room_spawn COMMAND pointclick ${POINTCLICK_EXEC_SPAWN_ARGS})
        add_test(NAME pointclick_exec_room_spawn_report COMMAND pointclick ${POINTCLICK_EXEC_SPAWN_ARGS})
        set_tests_properties(pointclick_exec_room_spawn_report PROPERTIES
                PASS_REGULAR_EXPRESSION "sala: gallery")
        add_test(NAME pointclick_exec_room_unknown_spawn
                COMMAND pointclick --rooms ${CMAKE_CURRENT_SOURCE_DIR}/assets/rooms
                        --room gallery nenhum --exec state)
        set_tests_properties(pointclick_exec_room_unknown_spawn PROPERTIES WILL_FAIL TRUE)
        # M2-28: `layers` headless on a room with [layer] (no PNG is opened). Exit 0, and a second
        # run for the text: the three layers in file order, then the next command. A literal dot
        # in these regexes is `\\.`: CMake turns `\.` into `.`, which matches any character.
        set(POINTCLICK_EXEC_LAYERS_ARGS
                --rooms ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/exec_layers/rooms
                --exec layers --exec state)
        add_test(NAME pointclick_exec_layers COMMAND pointclick ${POINTCLICK_EXEC_LAYERS_ARGS})
        add_test(NAME pointclick_exec_layers_report COMMAND pointclick ${POINTCLICK_EXEC_LAYERS_ARGS})
        set_tests_properties(pointclick_exec_layers_report PROPERTIES PASS_REGULAR_EXPRESSION
                "camadas: 3\nground: back[^\n]*\nsky: back, fator 0\\.5,0[^\n]*\nfoliage: front[^\n]*\n> state")
        # M2-30: the same on the shipped `stage` room, entered at its west spawn: the four
        # layers in file order with plane and factor, then the next command.
        set(POINTCLICK_EXEC_STAGE_LAYERS_ARGS --rooms ${CMAKE_CURRENT_SOURCE_DIR}/assets/rooms
                --room stage west --exec layers --exec state)
        add_test(NAME pointclick_exec_stage_layers
                COMMAND pointclick ${POINTCLICK_EXEC_STAGE_LAYERS_ARGS})
        add_test(NAME pointclick_exec_stage_layers_report
                COMMAND pointclick ${POINTCLICK_EXEC_STAGE_LAYERS_ARGS})
        set_tests_properties(pointclick_exec_stage_layers_report PROPERTIES PASS_REGULAR_EXPRESSION
                "camadas: 4\nsky: back, fator 0\\.2,0[^\n]*\nhills: back, fator 0\\.5,0[^\n]*\nground: back, fator 1,1[^\n]*\nfoliage: front, fator 1\\.3,1[^\n]*\n> state")
        add_test(NAME pointclick_exec_failure
                COMMAND pointclick --rooms ${CMAKE_CURRENT_SOURCE_DIR}/assets/rooms
                        --exec "use brass_key red_box")
        set_tests_properties(pointclick_exec_failure PROPERTIES WILL_FAIL TRUE)
    endif()
    # --screenshot: no window on screen, the start room's frame written as PNG (exit 0).
    add_test(NAME pointclick_screenshot
            COMMAND pointclick --rooms ${CMAKE_CURRENT_SOURCE_DIR}/assets/rooms --new-game
                    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/pointclick_screenshot.png --frames 10)
    # F3: the shipped rooms (playgrounds included) have no art warning: the generated PNGs exist.
    add_test(NAME pointclick_check_assets_no_warnings
            COMMAND pointclick --rooms ${CMAKE_CURRENT_SOURCE_DIR}/assets/rooms --check)
    set_tests_properties(pointclick_check_assets_no_warnings PROPERTIES
            FAIL_REGULAR_EXPRESSION "aviso:")
    # The synthetic art comes from a script and must be reproducible: same bytes as on disk.
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME pointclick_playground_art
                COMMAND ${Python3_EXECUTABLE} -I
                        ${CMAKE_CURRENT_SOURCE_DIR}/scripts/make_playground_art.py --check)
    endif()
    add_test(NAME pointclick_layer_includes
            COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckLayerIncludes.cmake)
    # The asset copy next to the executable (pointclick_assets), on throwaway folders.
    add_test(NAME pointclick_assets_mirror
            COMMAND ${CMAKE_COMMAND}
                    -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/cmake/MirrorAssets.cmake
                    -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/assets_mirror_test
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/MirrorAssetsTest.cmake)
endif()

# Mutation fuzz of the content parsers: opt-in, built for a sanitizer run, never part of CTest.
#   cmake --preset asan -DPOINTCLICK_ENABLE_FUZZ=ON && cmake --build --preset asan
#   build/asan/pointclick_parser_fuzz [iterations per seed file] [seed]
option(POINTCLICK_ENABLE_FUZZ "Build pointclick_parser_fuzz (deterministic parser fuzz)" OFF)
if(POINTCLICK_ENABLE_FUZZ)
    add_executable(pointclick_parser_fuzz tests/fuzz/ParserFuzz.cpp)
    target_include_directories(pointclick_parser_fuzz PRIVATE tests)
    target_link_libraries(pointclick_parser_fuzz PRIVATE pointclick_content)
    target_compile_options(pointclick_parser_fuzz PRIVATE ${POINTCLICK_WARNINGS})
    target_compile_definitions(pointclick_parser_fuzz PRIVATE
            POINTCLICK_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
endif()

# The assets next to the executable follow the source at every build of `pointclick`, not only
# when it relinks: an asset added, changed or removed reaches the build folder and the store
# package. The script replaces and deletes only the files it copied (their SHA-1 is in the
# manifest), so a room the editor saved in the copy (no --rooms) is kept and reported.
add_custom_target(pointclick_assets
        COMMAND ${CMAKE_COMMAND}
                "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/assets"
                "-DDESTINATION=$<TARGET_FILE_DIR:pointclick>/assets"
                "-DMANIFEST=${CMAKE_CURRENT_BINARY_DIR}/pointclick_assets$<$<BOOL:$<CONFIG>>:_$<CONFIG>>.sha1"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/MirrorAssets.cmake"
        COMMENT "Updating game assets"
        VERBATIM)
add_dependencies(pointclick pointclick_assets)
