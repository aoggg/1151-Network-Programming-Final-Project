#include "ui_assets.hpp"
#include "ui_color.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {
constexpr int tilePixels = 16;
constexpr unsigned floorBPercent = 15;
// Static preview positions only, not authoritative player spawns.
constexpr std::array<std::array<int, 2>, 4> previewPositions = {{{3, 4}, {15, 6}, {4, 12}, {15, 16}}};

bool LoadArena(std::vector<std::string>& rows) {
    std::ifstream file("maps/arena.txt");
    std::string row;
    while (std::getline(file, row)) {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row.empty() || row.find_first_not_of("012") != std::string::npos ||
            (!rows.empty() && row.size() != rows.front().size())) return false;
        rows.push_back(row);
    }
    return file.eof() && !rows.empty();
}

bool UseFloorB(int x, int y) {
    // Cosmetic variation only: stable across frames/runs, independent of game state.
    std::uint32_t hash = static_cast<std::uint32_t>(x) * 73856093u ^
                         static_cast<std::uint32_t>(y) * 19349663u ^ 0xB04B1234u;
    hash ^= hash >> 16;
    hash *= 0x7feb352du;
    hash ^= hash >> 15;
    return hash % 100 < floorBPercent;
}
}

int main(int argc, char* argv[]) {
    const char* screenshotPath = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--screenshot" && i + 1 < argc) screenshotPath = argv[++i];
    }
    std::vector<std::string> arena;
    if (!LoadArena(arena)) {
        TraceLog(LOG_ERROR, "Cannot load rectangular 0/1/2 map: maps/arena.txt");
        return 1;
    }
    constexpr int width = 960;
    constexpr int height = 720;
    const int columns = static_cast<int>(arena.front().size());
    const int rows = static_cast<int>(arena.size());
    const int scale = std::min((width - 80) / (columns * tilePixels),
                               (height - 80) / (rows * tilePixels));
    if (scale < 1) {
        TraceLog(LOG_ERROR, "Arena is too large for the preview at integer scale");
        return 1;
    }
    const int tileSize = tilePixels * scale;
    const int mapWidth = columns * tileSize;
    const int mapHeight = rows * tileSize;
    const int left = (width - mapWidth) / 2;
    const int top = (height - mapHeight) / 2;

    InitWindow(width, height, "Bomberman - Map Preview");
    SetTargetFPS(60);
    UiAssets assets;
    std::array<Texture2D, 4> tiles{};
    const auto unload = [&]() {
        for (const auto& tile : tiles) if (tile.id != 0) UnloadTexture(tile);
        assets.Unload();
        CloseWindow();
    };
    if (!assets.Load()) { unload(); return 1; }
    constexpr std::array<const char*, 4> paths = {{
        "client/assets/floorA.png", "client/assets/floorB.png",
        "client/assets/wall.png", "client/assets/box.png"
    }};
    for (std::size_t i = 0; i < tiles.size(); ++i) {
        tiles[i] = LoadTexture(paths[i]);
        if (tiles[i].id == 0 || tiles[i].width != tilePixels || tiles[i].height != tilePixels) {
            TraceLog(LOG_ERROR, "Map tile must be 16 x 16: %s", paths[i]);
            unload();
            return 1;
        }
        SetTextureFilter(tiles[i], TEXTURE_FILTER_POINT);
    }

    const auto centerLabel = [&](const char* label, float y, float size) {
        const auto measured = MeasureTextEx(assets.font8, label, size, 2);
        DrawTextEx(assets.font8, label, {std::round((width - measured.x) / 2), y},
                   size, 2, UIColors::SecondaryText);
    };
    int renderedFrames = 0;
    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(UIColors::Background);
        centerLabel("MAP PREVIEW", 4, 24);
        DrawRectangle(left - 3, top - 3, mapWidth + 6, mapHeight + 6, UIColors::Text);
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < columns; ++x) {
                const Rectangle dest = {static_cast<float>(left + x * tileSize),
                                        static_cast<float>(top + y * tileSize),
                                        static_cast<float>(tileSize), static_cast<float>(tileSize)};
                const Rectangle source = {0, 0, tilePixels, tilePixels};
                DrawTexturePro(tiles[UseFloorB(x, y) ? 1 : 0], source, dest, {0, 0}, 0, WHITE);
                // Same tile meanings as the existing arena: road / wall / weakwall.
                const char cell = arena[y][x];
                if (cell == '1' || cell == '2')
                    DrawTexturePro(tiles[cell == '1' ? 2 : 3], source, dest, {0, 0}, 0, WHITE);
            }
        }
        for (std::size_t i = 0; i < previewPositions.size(); ++i) {
            const int x = previewPositions[i][0];
            const int y = previewPositions[i][1];
            if (x >= columns || y >= rows || arena[y][x] != '0') continue;
            const auto& sprite = assets.characterSprites[i];
            if (sprite.texture.id == 0) continue;
            // Use the map's scale (2x here), not the selection card's 4x scale.
            // Keep the full transparent frame and anchor its feet to the tile.
            const float spriteWidth = sprite.standingFrame.width * scale;
            const float spriteHeight = sprite.standingFrame.height * scale;
            const Rectangle dest = {
                std::round(left + x * tileSize + (tileSize - spriteWidth) / 2),
                std::round(top + (y + 1) * tileSize - spriteHeight),
                spriteWidth, spriteHeight
            };
            DrawTexturePro(sprite.texture, sprite.standingFrame, dest, {0, 0}, 0, WHITE);
        }
        centerLabel("ARENA - OFFLINE PREVIEW", 692, 24);
        EndDrawing();
        if (screenshotPath != nullptr && ++renderedFrames == 3) {
            TakeScreenshot(screenshotPath);
            break;
        }
    }
    unload();
    return 0;
}
