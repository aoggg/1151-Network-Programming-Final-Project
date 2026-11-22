#pragma once

#include <string>
#include "raylib.h"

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

    PlayerCard(const Texture2D& texture, const Font& font);
    void Draw(Vector2 position, int slot, const LobbyPlayer& player) const;

private:
    const Texture2D& texture_;
    const Font& font_;
};
