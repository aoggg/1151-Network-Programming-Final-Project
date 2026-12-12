#pragma once

#include "game_view.hpp"

#include <fstream>

inline std::optional<GameMap> LoadOfflineArena(const char* path) {
    std::ifstream file(path);
    constexpr TileType tiles[] = {road, wall, weakwall};
    GameMap map{};
    std::string row;
    int y = 0;
    while (std::getline(file, row)) {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (y >= mapLength || row.size() != mapLength || row.find_first_not_of("012") != std::string::npos)
            return std::nullopt;
        for (int x = 0; x < mapLength; ++x)
            map[x][y] = tiles[row[x] - '0'];
        ++y;
    }
    if (!file.eof() || y != mapLength) return std::nullopt;
    return map;
}
