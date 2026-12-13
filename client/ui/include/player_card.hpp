#pragma once

#include <string>
#include "raylib.h"
struct CharacterSprite;
struct RankingPlayer {
    int playerId = -1, characterId = -1, rank = 0;
    bool isLocal = false;
};

struct LobbyPlayer {
    std::string name;
    bool occupied = false;
    bool isLocal = false;
    bool ready = false;
};

// Borrows the shared texture/font; the preview owns their lifetime.
class PlayerCard {
public:
    static constexpr float Width = 600;
    static constexpr float Height = 72;

    PlayerCard(const Texture2D& texture, const Font& font, const Texture2D* champion = nullptr);
    void Draw(Vector2 position, int slot, const LobbyPlayer& player) const;
    void DrawRanking(Vector2 position, const RankingPlayer& player, const CharacterSprite* sprite) const;

private:
    const Texture2D& texture_;
    const Font& font_;
    const Texture2D* champion_;
};
