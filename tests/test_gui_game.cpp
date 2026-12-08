// Pure GUI tests: mock input/time and typed snapshots only.
// No client networking headers, protocol parser, sockets or C implementation are used.
#include "game_view.hpp"
#include <array>
#include <cassert>
#include <cstring>
#include <iostream>

namespace {
std::array<bool, 512> pressedKeys{};
std::array<bool, 512> heldKeys{};
double testTime = 1.0;
bool TestKeyDown(int key) { return heldKeys[key]; }
bool TestKeyPressed(int key) { return pressedKeys[key]; }
double TestVisualTime() { return testTime; }
}
#define IsKeyDown TestKeyDown
#define IsKeyPressed TestKeyPressed
#define GetTime TestVisualTime
#include "../client/ui/src/game_view.cpp"
#undef GetTime
#undef IsKeyPressed
#undef IsKeyDown
int main() {
    Font font{};
    std::array<CharacterSprite, ROOM_CHARACTER_COUNT> sprites{};
    GameView game(font, sprites);
    GameViewState mock;
    mock.phase = Game_Start_Countdown; mock.localSlot = 0;
    assert(!mock.players[0].position);
    mock.players[0] = {true, 0, XY{3,4}};
    mock.players[1] = {true, 1, XY{15,6}};
    game.SetState(mock); pressedKeys[KEY_UP] = true;
    assert(!game.Update());
    mock.phase = Game_Start; game.SetState(mock);
    const std::array<int, 8> keys = {{KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_W, KEY_S, KEY_A, KEY_D}};
    const std::array<direction, 4> moves = {{up, down, left, right}};
    for (std::size_t i = 0; i < keys.size(); ++i) {
        pressedKeys.fill(false); pressedKeys[keys[i]] = true;
        assert(game.Update() == moves[i % moves.size()]);
        assert(mock.players[0].position->x == 3 && game.GetState().players[0].position->x == 3);
        pressedKeys.fill(false); assert(!game.Update());
    }
    // Hold W: repeat by elapsed time, unaffected by per-frame server snapshots.
    testTime = 10; heldKeys[KEY_W] = true; pressedKeys[KEY_W] = true;
    assert(game.Update() == up);
    pressedKeys.fill(false);
    testTime = 10.149; assert(!game.Update());
    testTime = 10.151; assert(game.Update() == up);
    game.SetState(mock);
    testTime = 10.16; assert(!game.Update());
    testTime = 10.302; assert(game.Update() == up);
    testTime = 100; assert(game.Update() == up); assert(!game.Update()); // no catch-up burst
    // A freshly pressed D overrides held W; releasing D resumes W.
    heldKeys[KEY_D] = true; pressedKeys[KEY_D] = true;
    assert(game.Update() == right);
    pressedKeys.fill(false); heldKeys[KEY_D] = false;
    assert(game.Update() == up);
    heldKeys.fill(false); assert(!game.Update());
    // Arrow + WASD aliases still yield only one command per repeat interval.
    heldKeys[KEY_UP] = heldKeys[KEY_W] = true;
    pressedKeys[KEY_UP] = pressedKeys[KEY_W] = true;
    assert(game.Update() == up);
    pressedKeys.fill(false); testTime = 100.01; assert(!game.Update());
    heldKeys.fill(false); assert(!game.Update());
    assert(mock.players[0].position->x == 3 && game.GetState().players[0].position->x == 3);
    pressedKeys.fill(false); heldKeys.fill(false);
    testTime = 150;
    mock.players[0].position = XY{4,4}; game.SetState(mock);
    assert(game.GetRenderedPosition(0)->x == 3 && mock.players[0].position->x == 4);
    testTime = 150.09; assert(std::abs(game.GetRenderedPosition(0)->x - 3.5f) < 0.001f);
    game.SetState(mock); assert(std::abs(game.GetRenderedPosition(0)->x - 3.5f) < 0.001f);
    mock.players[0].position = XY{4,5}; game.SetState(mock);
    assert(game.GetRenderedPosition(0)->y == 4);
    testTime = 150.27;
    assert(game.GetRenderedPosition(0)->x == 4 && std::abs(game.GetRenderedPosition(0)->y - 4.5f) < 0.001f);
    testTime = 150.4; assert(game.GetRenderedPosition(0)->y == 5);
    mock.phase = Game_End; game.SetState(mock); pressedKeys[KEY_UP] = true;
    assert(!game.Update()); pressedKeys.fill(false);
    static_assert(GameView::WORLD_TILE_SIZE == 64);
    static_assert(GameView::MOVE_ANIMATION_DURATION == 0.18);
    // Camera math: edge clamp, centered follow, and maps smaller than the viewport.
    const auto viewport = GameView::VIEWPORT;
    const auto cameraNear = GameView::CalculateCamera({0, 0}, {1280, 1280}, viewport);
    assert(cameraNear.target.x == viewport.width / 2 && cameraNear.target.y == viewport.height / 2);
    const auto cameraFar = GameView::CalculateCamera({1280, 1280}, {1280, 1280}, viewport);
    assert(cameraFar.target.x + viewport.width / 2 == 1280);
    assert(cameraFar.target.y + viewport.height / 2 == 1280);
    const auto cameraSmall = GameView::CalculateCamera({0, 0}, {320, 160}, viewport);
    assert(cameraSmall.target.x == 160 && cameraSmall.target.y == 80);
    const auto miniWide = GameView::FitMinimap({20, 10}, {0, 0, 132, 132});
    assert(miniWide.width == 120 && miniWide.height == 60 && miniWide.y == 36);

    GameViewState follow;
    follow.phase = Game_Start; follow.localSlot = 0;
    follow.players[0] = {true, 0, XY{10, 10}};
    follow.players[1] = {true, 1, XY{15, 15}};
    testTime = 200; game.Reset(); game.SetState(follow);
    const auto firstMarker = *game.GetMinimapPlayerPosition();
    follow.players[0].position = XY{11, 10}; game.SetState(follow);
    testTime = 200.09;
    assert(std::abs(game.GetRenderedPosition(0)->x - 10.5f) < 0.001f);
    assert(game.GetCamera().target.x == 11 * 64); // follows fractional render center, not tile 11 center
    const auto midMarker = *game.GetMinimapPlayerPosition();
    assert(std::abs(midMarker.x - firstMarker.x - 3) < 0.001f); // minimap six pixels per tile
    assert(game.GetState().players[0].position->x == 11);
    const auto mini = game.GetMinimapMapRect();
    const auto box = game.GetMinimapViewportRect();
    assert(box.x >= mini.x && box.y >= mini.y && box.x + box.width <= mini.x + mini.width + 0.001f);
    assert(std::abs(box.width - viewport.width / 1280 * mini.width) < 0.001f);
    const auto selfMarker = *game.GetMinimapPlayerPosition();
    follow.players[1].position = XY{1, 1}; game.SetState(follow);
    assert(game.GetMinimapPlayerPosition()->x == selfMarker.x); // remote positions do not affect minimap marker
    pressedKeys.fill(false); heldKeys.fill(false);
    pressedKeys[KEY_M] = pressedKeys[KEY_D] = true;
    assert(game.IsMinimapVisible()); assert(game.Update() == right); assert(!game.IsMinimapVisible());
    pressedKeys.fill(false); game.Update(); assert(!game.IsMinimapVisible());
    pressedKeys[KEY_M] = true; game.Update(); assert(game.IsMinimapVisible());
    pressedKeys.fill(false);
    // At 180ms the single step is complete, without changing authoritative coordinates.
    testTime = 200.181; assert(game.GetRenderedPosition(0)->x == 11);
    // Burst of authoritative adjacent updates: bounded visual lag, monotonic movement, no target overwrite.
    float previousVisual = game.GetRenderedPosition(0)->x;
    for (int x = 12; x <= 18; ++x) {
        follow.players[0].position = XY{x, 10}; game.SetState(follow);
        assert(game.GetRenderedPosition(0)->x + 0.001f >= previousVisual);
        previousVisual = game.GetRenderedPosition(0)->x;
    }
    testTime += GameView::MOVE_ANIMATION_DURATION * 2 + 0.001;
    assert(game.GetRenderedPosition(0)->x == 18);
    follow.players[0].position = XY{17, 10}; follow.players[0].snapToPosition = true;
    game.SetState(follow); assert(game.GetRenderedPosition(0)->x == 17); // explicit adjacent teleport
    // Two clients have different cameras, but converge to identical authoritative tiles.
    GameView otherView(font, sprites);
    follow.players[0].snapToPosition = false; game.SetState(follow);
    auto otherState = follow; otherState.localSlot = 1; otherView.SetState(otherState);
    assert(game.GetCamera().target.x != otherView.GetCamera().target.x);
    for (int p = 0; p < 2; ++p) {
        assert(game.GetState().players[p].position->x == otherView.GetState().players[p].position->x);
        assert(game.GetState().players[p].position->y == otherView.GetState().players[p].position->y);
    }
    std::cout << "PASS: pure GUI input, interpolation, camera, minimap, phase gating and GUI snapshots\n";
}
