#include "ui_assets.hpp"

bool UiAssets::Load() {
    const char* path = "client/assets/fusion-pixel-12px.ttf";
    int count = 0;
    int* codepoints = LoadCodepoints(
        "建立新房間並等待其他玩家加入現有輸朋友提供的號"
        "短時間內隱藏自己，讓其他玩家無法看見你。"
        "擁有兩條生命，比其他角色多一次生存機會。"
        "使用傳送門，在地圖上的不同位置之間快速移動。"
        "短時間內隨機打亂其他玩家的 WASD 方向對應。"
        "規劃：按 Q 隱形，暫時讓其他玩家看不見你。"
        "規劃：被動擁有額外生命。"
        "規劃：按 Q 放置傳送門；再次按 Q，傳回先前放置的位置。"
        "規劃：按 Q 暫時打亂其他玩家的移動方向。"
        "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz /.-?!':·,", &count);
    // raylib sizes by ascent minus descent, not the design's nominal pixel size.
    // These fonts have line heights 16/12/14 for the 12/8/10px designs respectively.
    // Loading at those heights maps each design pixel to one atlas pixel.
    font = LoadFontEx(path, 16, codepoints, count);
    font8 = LoadFontEx("client/assets/fusion-pixel-8px.ttf", 12, codepoints, count);
    font10 = LoadFontEx("client/assets/fusion-pixel-10px.ttf", 14, codepoints, count);
    UnloadCodepoints(codepoints);
    if (font.texture.id == 0 || font.texture.id == GetFontDefault().texture.id) {
        TraceLog(LOG_ERROR, "Cannot load font: %s", path);
        font = {};
        return false;
    }

    if (font8.texture.id == 0 || font10.texture.id == 0 ||
        font8.texture.id == GetFontDefault().texture.id ||
        font10.texture.id == GetFontDefault().texture.id) {
        TraceLog(LOG_ERROR, "Cannot load Fusion Pixel 8px/10px fonts");
        if (font8.texture.id == GetFontDefault().texture.id) font8 = {};
        if (font10.texture.id == GetFontDefault().texture.id) font10 = {};
        return false;
    }

    blueButton = LoadTexture("client/assets/button_blue.png");
    input = LoadTexture("client/assets/input.png");
    redButton = LoadTexture("client/assets/button_red.png");
    if (blueButton.id == 0 || input.id == 0 || redButton.id == 0) return false;

    playerCard = LoadTexture("client/assets/player_card.png");
    if (playerCard.id != 0 && (playerCard.width != 200 || playerCard.height != 24)) {
        TraceLog(LOG_WARNING, "player_card.png must be 200 x 24; using placeholder");
        UnloadTexture(playerCard);
        playerCard = {};
    }

    SetTextureFilter(font.texture, TEXTURE_FILTER_POINT);
    SetTextureFilter(font8.texture, TEXTURE_FILTER_POINT);
    SetTextureFilter(font10.texture, TEXTURE_FILTER_POINT);
    SetTextureFilter(blueButton, TEXTURE_FILTER_POINT);
    SetTextureFilter(input, TEXTURE_FILTER_POINT);
    SetTextureFilter(redButton, TEXTURE_FILTER_POINT);
    if (playerCard.id != 0) SetTextureFilter(playerCard, TEXTURE_FILTER_POINT);
    if (FileExists("client/assets/champion.png")) championCard=LoadTexture("client/assets/champion.png");
    if (championCard.id && (championCard.width!=200 || championCard.height!=24)) {
        TraceLog(LOG_WARNING,"champion.png must be 200x24; using explicit results placeholder");
        UnloadTexture(championCard); championCard={};
    }
    if (championCard.id) SetTextureFilter(championCard,TEXTURE_FILTER_POINT);
    const char* cardPath = "client/assets/character_card.png";
    if (FileExists(cardPath)) characterCard = LoadTexture(cardPath);
    if (characterCard.id != 0 && (characterCard.width != 48 || characterCard.height != 64)) {
        TraceLog(LOG_WARNING, "character_card.png must be 48 x 64; using placeholder");
        UnloadTexture(characterCard);
        characterCard = {};
    }
    if (characterCard.id != 0) SetTextureFilter(characterCard, TEXTURE_FILTER_POINT);
    // The supplied PNGs are verified 24x24 front-facing single frames.
    constexpr std::array<const char*, ROOM_CHARACTER_COUNT> spritePaths = {{
        "client/assets/coral.png", "client/assets/honey.png",
        "client/assets/sage.png", "client/assets/mist.png"
    }};
    for (std::size_t i = 0; i < characterSprites.size(); ++i) {
        auto& sprite = characterSprites[i];
        if (FileExists(spritePaths[i])) sprite.texture = LoadTexture(spritePaths[i]);
        if (sprite.texture.id != 0 && (sprite.texture.width != 24 || sprite.texture.height != 24)) {
            TraceLog(LOG_WARNING, "%s frame metadata must be checked; using placeholder", spritePaths[i]);
            UnloadTexture(sprite.texture);
            sprite.texture = {};
        }
        sprite.standingFrame = {0, 0, 24, 24};
        sprite.scale = 4;
        if (sprite.texture.id) SetTextureFilter(sprite.texture, TEXTURE_FILTER_POINT);
    }
    return true;
}

void UiAssets::Unload() {
    if (championCard.id) UnloadTexture(championCard);
    for (const auto& sprite : characterSprites)
        if (sprite.texture.id != 0) UnloadTexture(sprite.texture);
    if (characterCard.id != 0) UnloadTexture(characterCard);
    if (playerCard.id != 0) UnloadTexture(playerCard);
    if (redButton.id != 0) UnloadTexture(redButton);
    if (input.id != 0) UnloadTexture(input);
    if (blueButton.id != 0) UnloadTexture(blueButton);
    if (font10.texture.id != 0) UnloadFont(font10);
    if (font8.texture.id != 0) UnloadFont(font8);
    if (font.texture.id != 0) UnloadFont(font);
}
