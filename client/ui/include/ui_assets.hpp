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

    Texture2D characterCard{};
    std::array<CharacterSprite, 4> characterSprites{};

    bool Load();
    void Unload();
};
