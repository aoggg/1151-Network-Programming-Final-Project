#pragma once

#include "character_selection.hpp"

struct UiAssets {
    Font font{};
    Font font8{};
    Font font10{};
    Texture2D blueButton{};
    Texture2D input{};
    Texture2D redButton{};
    Texture2D playerCard{};
    Texture2D championCard{}; // 200x24, crown already embedded.

    Texture2D characterCard{};
    std::array<CharacterSprite, ROOM_CHARACTER_COUNT> characterSprites{};

    bool Load();
    void Unload();
};
