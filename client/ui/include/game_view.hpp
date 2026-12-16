#pragma once

#include <array>
#include <deque>
#include <optional>
#include <string>
#include <vector>
#include <cstdint>
#include <unordered_map>
#include "character_selection.hpp"
#include "client/include/gui_entry.h"

struct GameViewPlayer {
    bool occupied = false;
    int characterId = -1;
    std::optional<XY> position; // Unknown until an authoritative position is received.
    bool snapToPosition = false; // Snap to the new tile without interpolation, even for adjacent tiles.
    bool dead = false;
    bool dizzy = false;
    bool canSpectate = true;
    bool isInvisible = false;
    GuiPlayerCombatSnapshot combat{}; // presentation data only, unknown until C supplies it
    bool chaosAffected = false;
};

using GameMap = std::array<std::array<TileType, mapLength>, mapLength>;
struct GameViewState {
    std::uint64_t stageId = 0;
    State phase = Game_Start_Countdown;
    int localSlot = -1;
    std::array<GameViewPlayer, ROOM_MAX_PLAYERS> players{};
    std::optional<GameMap> map;
    std::vector<XY> bombs;
    std::vector<GuiEffectEvent> effectEvents; // Only this snapshot's one-shot events.
    GuiPortalSnapshot portal{};
    GuiLocalHudSnapshot localHud{};
};

struct MovementInput {
    std::uint32_t held = 0, pressed = 0, released = 0;
    std::optional<direction> preferred;
};

enum class FlameShape { Center, Vertical, Horizontal, UpEnd, DownEnd, LeftEnd, RightEnd };
struct DeathRender {
    Vector2 position{};
    bool silhouette = false;
    unsigned char alpha = 255;
};

class GameView {
public:
    static constexpr int WORLD_TILE_SIZE = 16 * 4;
    static constexpr double MOVE_ANIMATION_DURATION = 0.18;
    // Cosmetic only; neither duration changes C/Server damage or collision rules.
    static constexpr double EFFECT_FRAME_DURATION = 0.10;
    static constexpr double FLAME_ANIMATION_DURATION = 0.60;
    static constexpr double CRATE_BREAK_DURATION = 0.30;
    static constexpr double COLLISION_SPARK_DURATION = 0.30;
    static constexpr double BOMB_ANIMATION_DURATION = 5.0; // Local visual estimate only.
    static constexpr double DEATH_ANIMATION_DURATION = 0.45;
    static constexpr double PORTAL_FRAME_DURATION = 0.12;
    static constexpr double TELEPORT_FRAME_DURATION = 0.10;
    static constexpr double TELEPORT_DURATION = 0.30;
    static constexpr Rectangle VIEWPORT = {16, 48, 696, 624};
    static Camera2D CalculateCamera(Vector2 focusWorld, Vector2 worldSize, Rectangle viewport);
    static Rectangle FitMinimap(Vector2 tileDimensions, Rectangle bounds);
    Camera2D GetCamera() const;
    Rectangle GetVisibleWorldRect() const;
    Rectangle GetMinimapMapRect() const;
    Rectangle GetMinimapViewportRect() const;
    std::optional<Vector2> GetMinimapPlayerPosition() const;
    std::optional<Vector2> GetMinimapPlayerPosition(int player) const;
    std::optional<Vector2> GetMinimapPortalPosition() const;
    std::vector<Vector2> GetMinimapBombPositions() const;
    bool IsPlayerVisible(int player) const;
    unsigned char GetPlayerOpacity(int player) const; // hidden remote: 0, visible while invisible: 128
    bool IsMinimapVisible() const;
    GameView(const Font& font, const std::array<CharacterSprite, ROOM_CHARACTER_COUNT>& standingSprites);
    bool Load();
    void Unload();
    void Reset();
    void SetState(const GameViewState& state);
    const GameViewState& GetState() const;
    Color GetBackgroundColor() const;
    std::optional<int> GetSkillCooldownSeconds() const;
    bool IsSkillShaded() const;
    std::optional<int> GetChaosFrame(int player) const;
    std::optional<int> GetPortalFrame() const;
    std::optional<int> GetTeleportFrame(int player, bool arriving) const;
    // Receipt inbox; draining does NOT stop the animations activated by SetState.
    // Replayed event IDs are ignored; Reset/new stage clears all effect state.
    std::vector<GuiEffectEvent> TakePendingEffects();
    std::optional<int> GetFlameFrame(XY tile) const;
    std::optional<int> GetCrateBreakFrame(XY tile) const;
    std::optional<int> GetCollisionSparkFrame(XY tile) const;
    unsigned GetFlameConnections(XY tile) const; // bit 1u << common.h direction
    bool IsFlameCenter(XY tile) const;
    static FlameShape SelectFlameShape(unsigned connections);
    std::optional<double> GetBombAge(XY tile) const;
    std::optional<int> GetBombFrame(XY tile) const;
    static int SelectBombFrame(double elapsed, int frameCount);
    static Color BombBodyTint(double elapsed);
    std::optional<DeathRender> GetDeathRender(int player) const;
    // Presentation-only fractional tile position; never written to ClientState.
    std::optional<Vector2> GetRenderedPosition(int player) const;
    // Offline mock repeat only. Formal input uses ReadMovementInput; C schedules it.
    std::optional<direction> Update();
    void UpdatePresentation(); // M / spectator controls; no movement scheduling.
    void CancelInteraction();
    MovementInput ReadMovementInput(); // Raw input state, never a network command.
    void Draw(const char* status = "OFFLINE PREVIEW - TWO FIXED POSITIONS", Color statusColor = UIColors::SecondaryText) const;

private:
    Vector2 ProjectMinimapTile(Vector2 tile) const;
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
    std::array<Texture2D, 4> tiles_{};
    std::array<Texture2D, 7> flameSheets_{};
    Texture2D crateBreakSheet_{};
    Texture2D collisionSparkSheet_{};
    Shader deathShader_{};
    // Verified sheets: up/down/side, each 96x24 = four 24x24 frames.
    std::array<std::array<Texture2D, 3>, ROOM_CHARACTER_COUNT> walking_{};
    GameViewState state_;
    struct PortalVisual { bool active=false; XY position{}; double started=0; };
    PortalVisual portalVisual_{};
    struct TeleportVisual { int actor; bool arriving; XY position; double started; };
    std::vector<TeleportVisual> teleportVisuals_;
    std::unordered_map<std::uint64_t,double> skillStarts_;
    std::optional<double> skillDeadline_;
    void DrawSidebar() const;
    std::array<Motion, ROOM_MAX_PLAYERS> motions_{};
    double nextMoveTime_ = 0;
    bool minimapVisible_ = true;
    std::uint32_t previousInputMask_ = 0;
    std::optional<direction> preferredInput_;
    std::vector<GuiEffectEvent> pendingEffects_;
    std::uint64_t effectStage_ = 0, lastEffectId_ = 0;
    bool effectStageKnown_ = false;
    struct TileEffect { double started = -1; };
    using EffectGrid = std::array<std::array<TileEffect, mapLength>, mapLength>;
    EffectGrid flames_{}, breakingCrates_{}, collisionSparks_{};
    struct FlameSource { GuiExplosionTile geometry; double started; };
    std::array<std::array<std::vector<FlameSource>,mapLength>,mapLength> flameSources_{};
    std::unordered_map<std::uint64_t,double> explosionStarts_;
    EffectGrid bombVisuals_{};
    int bombFrameCount_ = 1;
    struct SpriteFrame { Texture2D texture{}; Rectangle source{}; };
    SpriteFrame SamplePlayerSprite(int player) const;
    struct DeathVisual {
        double started = -1;
        Vector2 position{};
        SpriteFrame sprite;
    };
    std::array<DeathVisual, ROOM_MAX_PLAYERS> deaths_{};
};

// Offline preview/test helper; formal spectator selection is handled by the view.
bool SetGameViewSpectator(GameView& view, int slot);
