#pragma once

#include <array>
#include <deque>
#include <optional>
#include <string>
#include <vector>
#include "character_selection.hpp"

struct GameViewPlayer {
    bool occupied = false;
    int characterId = -1;
    std::optional<XY> position; // Unknown until an authoritative position is received.
    bool snapToPosition = false; // Future teleport/resync event, even for adjacent tiles.
};

struct GameViewState {
    State phase = Game_Start_Countdown;
    int localSlot = -1;
    std::array<GameViewPlayer, ROOM_MAX_PLAYERS> players{};
};

class GameView {
public:
    static constexpr int WORLD_TILE_SIZE = 16 * 4;
    static constexpr double MOVE_ANIMATION_DURATION = 0.18;
    static constexpr Rectangle VIEWPORT = {16, 48, 760, 624};
    static Camera2D CalculateCamera(Vector2 focusWorld, Vector2 worldSize, Rectangle viewport);
    static Rectangle FitMinimap(Vector2 tileDimensions, Rectangle bounds);
    Camera2D GetCamera() const;
    Rectangle GetVisibleWorldRect() const;
    Rectangle GetMinimapMapRect() const;
    Rectangle GetMinimapViewportRect() const;
    std::optional<Vector2> GetMinimapPlayerPosition() const;
    bool IsMinimapVisible() const;
    GameView(const Font& font, const std::array<CharacterSprite, ROOM_CHARACTER_COUNT>& standingSprites);
    bool Load(const char* mapPath = "maps/arena.txt");
    void Unload();
    void Reset();
    void SetState(const GameViewState& state);
    const GameViewState& GetState() const;
    // Presentation-only fractional tile position; never written to ClientState.
    std::optional<Vector2> GetRenderedPosition(int player) const;
    // Input intent only: neither this method nor sending MOVE changes a position.
    std::optional<direction> Update();
    void Draw(const char* status = "OFFLINE PREVIEW - TWO FIXED POSITIONS") const;

private:
    struct VisualStep {
        Vector2 from, to;
        direction facing;
        double start, end;
    };
    struct Motion {
        direction facing = down;
        double walkStarted = -1;
        double lastMoveEnd = -1;
        std::deque<VisualStep> steps;
    };
    const Font& font_;
    const std::array<CharacterSprite, ROOM_CHARACTER_COUNT>& standingSprites_;
    std::vector<std::string> arena_;
    std::array<Texture2D, 4> tiles_{};
    // Verified sheets: up/down/side, each 96x24 = four 24x24 frames.
    std::array<std::array<Texture2D, 3>, ROOM_CHARACTER_COUNT> walking_{};
    GameViewState state_;
    std::array<Motion, ROOM_MAX_PLAYERS> motions_{};
    std::optional<direction> heldDirection_;
    double nextMoveTime_ = 0;
    bool minimapVisible_ = true;
};
