#include "game_view.hpp"
#include "ui_color.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>

namespace {
constexpr int tilePixels = 16;
constexpr int framePixels = 24;
constexpr double frameSeconds = 0.1; // Presentation only; never affects server movement.
constexpr double moveRepeatSeconds = 0.15; // Input repeat rate; not tied to rendering FPS.
bool ValidPosition(XY p) { return p.x >= 0 && p.y >= 0 && p.x < mapLength && p.y < mapLength; }
bool UseFloorB(int x, int y) {
    std::uint32_t hash = static_cast<std::uint32_t>(x) * 73856093u ^
                         static_cast<std::uint32_t>(y) * 19349663u ^ 0xB04B1234u;
    hash ^= hash >> 16;
    hash *= 0x7feb352du;
    hash ^= hash >> 15;
    return hash % 100 < 15;
}
}

GameView::GameView(const Font& font, const std::array<CharacterSprite, ROOM_CHARACTER_COUNT>& standingSprites)
    : font_(font), standingSprites_(standingSprites) {}

bool GameView::Load(const char* mapPath) {
    Unload();
    std::ifstream file(mapPath);
    std::string row;
    while (std::getline(file, row)) {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row.size() != mapLength || row.find_first_not_of("012") != std::string::npos) {
            TraceLog(LOG_ERROR, "Invalid arena row: %s", mapPath);
            Unload(); return false;
        }
        arena_.push_back(row);
    }
    if (!file.eof() || arena_.size() != mapLength) {
        TraceLog(LOG_ERROR, "Arena must match mapLength (%d): %s", mapLength, mapPath);
        Unload(); return false;
    }
    constexpr std::array<const char*, 4> paths = {{
        "client/assets/floorA.png", "client/assets/floorB.png", "client/assets/wall.png", "client/assets/box.png"
    }};
    for (std::size_t i = 0; i < paths.size(); ++i) {
        tiles_[i] = LoadTexture(paths[i]);
        if (tiles_[i].id == 0 || tiles_[i].width != tilePixels || tiles_[i].height != tilePixels) {
            TraceLog(LOG_ERROR, "Map tile must be 16x16: %s", paths[i]);
            Unload(); return false;
        }
        SetTextureFilter(tiles_[i], TEXTURE_FILTER_POINT);
    }
    constexpr std::array<const char*, ROOM_CHARACTER_COUNT> roles = {{"coral", "honey", "sage", "mist"}};
    constexpr std::array<const char*, 3> sheets = {{"walk_up.png", "walk_down.png", "walk_side.png"}};
    for (std::size_t c = 0; c < roles.size(); ++c) {
        for (std::size_t d = 0; d < sheets.size(); ++d) {
            const std::string path = std::string("client/assets/") + roles[c] + "/" + sheets[d];
            auto& texture = walking_[c][d];
            if (FileExists(path.c_str())) texture = LoadTexture(path.c_str());
            if (texture.id != 0 && (texture.width != framePixels * 4 || texture.height != framePixels)) {
                UnloadTexture(texture); texture = {};
            }
            if (texture.id != 0) SetTextureFilter(texture, TEXTURE_FILTER_POINT);
            else TraceLog(LOG_WARNING, "Missing/invalid 96x24 walk sheet; using standing sprite: %s", path.c_str());
        }
    }
    return true;
}

void GameView::Unload() {
    for (auto& tile : tiles_) { if (tile.id != 0) UnloadTexture(tile); tile = {}; }
    for (auto& role : walking_) for (auto& texture : role) {
        if (texture.id != 0) UnloadTexture(texture);
        texture = {};
    }
    arena_.clear();
    Reset();
}

void GameView::Reset() {
    state_ = {}; motions_ = {};
    heldDirection_.reset(); nextMoveTime_ = 0;
    minimapVisible_ = true;
}
const GameViewState& GameView::GetState() const { return state_; }

std::optional<Vector2> GameView::GetRenderedPosition(int player) const {
    if (player < 0 || player >= ROOM_MAX_PLAYERS) return std::nullopt;
    const auto& current = state_.players[player];
    if (!current.occupied || !current.position || !ValidPosition(*current.position)) return std::nullopt;
    const double now = GetTime();
    for (const auto& step : motions_[player].steps) {
        if (now >= step.end) continue;
        const float t = static_cast<float>(std::clamp((now - step.start) / (step.end - step.start), 0.0, 1.0));
        return Vector2{step.from.x + (step.to.x - step.from.x) * t,
                       step.from.y + (step.to.y - step.from.y) * t};
    }
    return Vector2{static_cast<float>(current.position->x), static_cast<float>(current.position->y)};
}

void GameView::SetState(const GameViewState& state) {
    if (state.phase != state_.phase || state.localSlot != state_.localSlot) {
        heldDirection_.reset(); nextMoveTime_ = 0;
    }
    const double now = GetTime();
    for (std::size_t i = 0; i < state.players.size(); ++i) {
        const auto& old = state_.players[i];
        const auto& next = state.players[i];
        auto& motion = motions_[i];
        while (!motion.steps.empty() && now >= motion.steps.front().end) motion.steps.pop_front();
        if (!next.occupied || !next.position || !ValidPosition(*next.position) ||
            !old.occupied || !old.position || !ValidPosition(*old.position) ||
            old.characterId != next.characterId || next.snapToPosition || state.phase != Game_Start || state_.phase != Game_Start) {
            motion = {}; // Spawn/round boundary: align directly, never slide from a fake origin.
            continue;
        }
        const int dx = next.position->x - old.position->x;
        const int dy = next.position->y - old.position->y;
        if (dx == 0 && dy == 0) continue; // Repeated snapshots must not restart interpolation.
        const auto facing = dx > 0 ? right : dx < 0 ? left : dy > 0 ? down : up;
        if (std::abs(dx) + std::abs(dy) != 1 || motion.steps.size() >= 12) {
            // Teleport/resync or excessive backlog: do not invent a path through walls.
            motion = {};
            motion.facing = facing;
            continue;
        }
        if (motion.walkStarted < 0 || now - motion.lastMoveEnd > 0.08) motion.walkStarted = now;
        const double start = motion.steps.empty() ? now : motion.steps.back().end;
        motion.steps.push_back({{static_cast<float>(old.position->x), static_cast<float>(old.position->y)},
                                {static_cast<float>(next.position->x), static_cast<float>(next.position->y)},
                                facing, start, start + MOVE_ANIMATION_DURATION});
        // 180ms is the normal single-step animation, not a network speed rule.
        // Bound visual delay under faster/batched updates without discarding turns.
        constexpr double maxVisualDelay = MOVE_ANIMATION_DURATION * 2;
        if (motion.steps.back().end - now > maxVisualDelay) {
            const Vector2 visible = *GetRenderedPosition(static_cast<int>(i));
            const double factor = maxVisualDelay / (motion.steps.back().end - now);
            double cursor = now;
            for (auto& step : motion.steps) {
                const double remaining = step.end - std::max(now, step.start);
                if (&step == &motion.steps.front()) step.from = visible;
                step.start = cursor;
                step.end = cursor + remaining * factor;
                cursor = step.end;
            }
        }
        motion.lastMoveEnd = motion.steps.back().end;
        motion.facing = facing;
    }
    state_ = state; // Authoritative tiles remain unchanged by the visual interpolation.
}

std::optional<direction> GameView::Update() {
    if (IsKeyPressed(KEY_M)) minimapVisible_ = !minimapVisible_;
    if (state_.phase != Game_Start || state_.localSlot < 0 || state_.localSlot >= ROOM_MAX_PLAYERS ||
        !state_.players[state_.localSlot].occupied) {
        heldDirection_.reset(); nextMoveTime_ = 0;
        return std::nullopt;
    }
    constexpr std::array<int, 4> arrows = {{KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT}};
    constexpr std::array<int, 4> wasd = {{KEY_W, KEY_S, KEY_A, KEY_D}};
    constexpr std::array<direction, 4> directions = {{up, down, left, right}};
    std::array<bool, 4> held{};
    std::optional<direction> selected;
    bool newPress = false;
    for (std::size_t i = 0; i < directions.size(); ++i) {
        held[i] = IsKeyDown(arrows[i]) || IsKeyDown(wasd[i]);
        if (!selected && (IsKeyPressed(arrows[i]) || IsKeyPressed(wasd[i]))) {
            selected = directions[i];
            newPress = true;
        }
    }
    // A fresh press takes priority over an older held key; no diagonal commands.
    if (!selected && heldDirection_) {
        for (std::size_t i = 0; i < directions.size(); ++i)
            if (*heldDirection_ == directions[i] && held[i]) selected = directions[i];
    }
    if (!selected) {
        for (std::size_t i = 0; i < directions.size(); ++i)
            if (held[i]) { selected = directions[i]; break; }
    }
    if (!selected) {
        heldDirection_.reset(); nextMoveTime_ = 0;
        return std::nullopt;
    }
    const double now = GetTime();
    if (newPress || selected != heldDirection_ || now >= nextMoveTime_) {
        heldDirection_ = selected;
        // Never catch up with a burst after a slow frame or stalled connection.
        nextMoveTime_ = now + moveRepeatSeconds;
        return selected;
    }
    return std::nullopt;
}

Camera2D GameView::CalculateCamera(Vector2 focusWorld, Vector2 worldSize, Rectangle viewport) {
    const auto clampAxis = [](float focus, float length, float visible) {
        return length <= visible ? length / 2 : std::clamp(focus, visible / 2, length - visible / 2);
    };
    Camera2D camera{};
    camera.offset = {viewport.x + viewport.width / 2, viewport.y + viewport.height / 2};
    camera.target = {std::round(clampAxis(focusWorld.x, worldSize.x, viewport.width)),
                     std::round(clampAxis(focusWorld.y, worldSize.y, viewport.height))};
    camera.zoom = 1; // World pixels already use 4x assets; ClientState stays in tiles.
    return camera;
}

Camera2D GameView::GetCamera() const {
    const Vector2 worldSize = {mapLength * WORLD_TILE_SIZE, mapLength * WORLD_TILE_SIZE};
    Vector2 focus = {worldSize.x / 2, worldSize.y / 2};
    if (const auto local = GetRenderedPosition(state_.localSlot))
        focus = {(local->x + 0.5f) * WORLD_TILE_SIZE, (local->y + 0.5f) * WORLD_TILE_SIZE};
    return CalculateCamera(focus, worldSize, VIEWPORT);
}

Rectangle GameView::GetVisibleWorldRect() const {
    const auto camera = GetCamera();
    return {camera.target.x + VIEWPORT.x - camera.offset.x,
            camera.target.y + VIEWPORT.y - camera.offset.y, VIEWPORT.width, VIEWPORT.height};
}

Rectangle GameView::FitMinimap(Vector2 tileDimensions, Rectangle bounds) {
    if (tileDimensions.x <= 0 || tileDimensions.y <= 0) return {bounds.x, bounds.y, 0, 0};
    float cell = std::floor(std::min(bounds.width / tileDimensions.x, bounds.height / tileDimensions.y));
    if (cell < 1) cell = std::min(bounds.width / tileDimensions.x, bounds.height / tileDimensions.y);
    const float width = cell * tileDimensions.x, height = cell * tileDimensions.y;
    return {std::round(bounds.x + (bounds.width - width) / 2),
            std::round(bounds.y + (bounds.height - height) / 2), width, height};
}

Rectangle GameView::GetMinimapMapRect() const {
    return FitMinimap({mapLength, mapLength}, {806, 70, 132, 132});
}

Rectangle GameView::GetMinimapViewportRect() const {
    const auto mini = GetMinimapMapRect();
    const auto visible = GetVisibleWorldRect();
    constexpr float world = mapLength * WORLD_TILE_SIZE;
    const float x1 = std::clamp(visible.x, 0.0f, world), y1 = std::clamp(visible.y, 0.0f, world);
    const float x2 = std::clamp(visible.x + visible.width, 0.0f, world);
    const float y2 = std::clamp(visible.y + visible.height, 0.0f, world);
    return {mini.x + x1 / world * mini.width, mini.y + y1 / world * mini.height,
            (x2 - x1) / world * mini.width, (y2 - y1) / world * mini.height};
}

std::optional<Vector2> GameView::GetMinimapPlayerPosition() const {
    const auto local = GetRenderedPosition(state_.localSlot);
    if (!local) return std::nullopt;
    const auto mini = GetMinimapMapRect();
    return Vector2{mini.x + (local->x + 0.5f) / mapLength * mini.width,
                   mini.y + (local->y + 0.5f) / mapLength * mini.height};
}

bool GameView::IsMinimapVisible() const { return minimapVisible_; }

void GameView::Draw(const char* status) const {
    constexpr int scale = WORLD_TILE_SIZE / tilePixels;
    const auto centeredLabel = [&](const char* text, float y) {
        const auto measured = MeasureTextEx(font_, text, 24, 2);
        DrawTextEx(font_, text, {std::round((960 - measured.x) / 2), y}, 24, 2, UIColors::SecondaryText);
    };
    if (arena_.size() != mapLength) { centeredLabel("MAP UNAVAILABLE", 340); return; }
    const char* heading = state_.phase == Game_Start_Countdown ? "GET READY" :
                          state_.phase == Game_End ? "GAME ENDED" : "BOMBERMAN";
    DrawTextEx(font_, heading, {VIEWPORT.x, 8}, 24, 2, UIColors::Text);
    DrawRectangleRec({VIEWPORT.x - 3, VIEWPORT.y - 3, VIEWPORT.width + 6, VIEWPORT.height + 6}, UIColors::Text);
    DrawRectangleRec(VIEWPORT, UIColors::Panel);
    const auto camera = GetCamera();
    const auto visible = GetVisibleWorldRect();
    BeginScissorMode(static_cast<int>(VIEWPORT.x), static_cast<int>(VIEWPORT.y),
                     static_cast<int>(VIEWPORT.width), static_cast<int>(VIEWPORT.height));
    BeginMode2D(camera);
    for (int y = 0; y < mapLength; ++y) for (int x = 0; x < mapLength; ++x) {
        const Rectangle dest = {static_cast<float>(x * WORLD_TILE_SIZE), static_cast<float>(y * WORLD_TILE_SIZE),
                                WORLD_TILE_SIZE, WORLD_TILE_SIZE};
        if (!CheckCollisionRecs(dest, visible)) continue;
        const Rectangle source = {0, 0, tilePixels, tilePixels};
        DrawTexturePro(tiles_[UseFloorB(x, y) ? 1 : 0], source, dest, {0, 0}, 0, WHITE);
        const auto cell = static_cast<TileType>(arena_[y][x] - '0');
        if (cell == wall || cell == weakwall)
            DrawTexturePro(tiles_[cell == wall ? 2 : 3], source, dest, {0, 0}, 0, WHITE);
    }
    std::array<int, ROOM_MAX_PLAYERS> order{};
    std::array<std::optional<Vector2>, ROOM_MAX_PLAYERS> renderedPositions{};
    for (int p = 0; p < ROOM_MAX_PLAYERS; ++p) { order[p] = p; renderedPositions[p] = GetRenderedPosition(p); }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return renderedPositions[a].value_or(Vector2{-1, -1}).y < renderedPositions[b].value_or(Vector2{-1, -1}).y;
    });
    for (int p : order) {
        const auto& player = state_.players[p];
        if (!renderedPositions[p] || player.characterId < 0 || player.characterId >= ROOM_CHARACTER_COUNT) continue;
        const auto& standing = standingSprites_[player.characterId];
        Texture2D texture = standing.texture;
        Rectangle source = standing.standingFrame;
        const auto& motion = motions_[p];
        const double now = GetTime();
        direction facing = motion.facing;
        bool moving = false;
        for (const auto& step : motion.steps) {
            if (now >= step.end) continue;
            facing = step.facing; moving = now >= step.start; break;
        }
        const int sheet = facing == up ? 0 : facing == down ? 1 : 2;
        const auto walk = walking_[player.characterId][sheet];
        if (walk.id != 0) {
            const double elapsed = std::max(0.0, now - motion.walkStarted);
            const int frame = state_.phase == Game_Start && moving ? static_cast<int>(elapsed / frameSeconds) % 4 : 0;
            texture = walk;
            source = {static_cast<float>(frame * framePixels), 0, framePixels, framePixels};
            if (facing == left) source.width = -source.width;
        }
        if (texture.id == 0) continue;
        const float w = std::abs(source.width) * scale, h = source.height * scale;
        const Vector2 rendered = *renderedPositions[p];
        const Rectangle dest = {std::round(rendered.x * WORLD_TILE_SIZE + (WORLD_TILE_SIZE - w) / 2),
                                std::round((rendered.y + 1) * WORLD_TILE_SIZE - h), w, h};
        if (CheckCollisionRecs(dest, visible)) DrawTexturePro(texture, source, dest, {0, 0}, 0, WHITE);
    }
    EndMode2D();
    EndScissorMode();
    if (minimapVisible_) {
        DrawTextEx(font_, "MAP / M", {800, 40}, 12, 2, UIColors::SecondaryText);
        DrawRectangleRec({800, 64, 144, 144}, UIColors::Text);
        DrawRectangleRec({803, 67, 138, 138}, UIColors::Panel);
        const auto mini = GetMinimapMapRect();
        const float cell = mini.width / mapLength;
        for (int y = 0; y < mapLength; ++y) for (int x = 0; x < mapLength; ++x) {
            const auto tile = static_cast<TileType>(arena_[y][x] - '0');
            const Color color = tile == wall ? UIColors::MinimapWall :
                                tile == weakwall ? UIColors::MinimapBox : UIColors::MinimapGrass;
            DrawRectangleRec({mini.x + x * cell, mini.y + y * cell, cell, cell}, color);
        }
        auto viewBox = GetMinimapViewportRect();
        viewBox.x = std::round(viewBox.x); viewBox.y = std::round(viewBox.y);
        viewBox.width = std::round(viewBox.width); viewBox.height = std::round(viewBox.height);
        DrawRectangleLinesEx(viewBox, 1, UIColors::Text);
        // Deliberately no loop over other players: minimap must not reveal them.
        if (const auto self = GetMinimapPlayerPosition())
            DrawRectangleRec({std::round(self->x - 3), std::round(self->y - 3), 6, 6}, UIColors::LocalPlayer);
    }
    centeredLabel(status, 692);
}
