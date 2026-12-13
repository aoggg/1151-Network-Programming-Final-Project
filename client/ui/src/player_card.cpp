#include "player_card.hpp"
#include "ui_color.hpp"
#include "character_selection.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
constexpr float letterSpacing = 2;
void Center(const Font& font, const char* text, Rectangle bounds, float size, Color color,
            Vector2 opticalOffset = {0, 0}) {
    const Vector2 measured = MeasureTextEx(font, text, size, letterSpacing);
    DrawTextEx(font, text,
               {std::round(bounds.x + (bounds.width - measured.x) / 2 + opticalOffset.x),
                std::round(bounds.y + (bounds.height - measured.y) / 2 + opticalOffset.y)},
               size, letterSpacing, color);
}
}

PlayerCard::PlayerCard(const Texture2D& texture, const Font& font, const Texture2D* champion)
    : texture_(texture), font_(font), champion_(champion) {}

void PlayerCard::Draw(Vector2 position, int slot, const LobbyPlayer& player) const {
    const float x = std::round(position.x);
    const float y = std::round(position.y);
    const Rectangle bounds = {x, y, Width, Height};
    // Measured from player_card.png: fill bounds x=5..20, y=4..19.
    constexpr float spriteScale = 3;
    const Rectangle numberBounds = {
        x + 5 * spriteScale, y + 4 * spriteScale,
        16 * spriteScale, 16 * spriteScale
    };
    if (texture_.id != 0) {
        DrawTexturePro(texture_, {0, 0, 200, 24}, bounds, {0, 0}, 0, WHITE);
    } else {
        // Explicit temporary pixel frame, never presented as the supplied sprite.
        DrawRectangleRec(bounds, UIColors::Text);
        DrawRectangleRec({x + 3, y + 3, Width - 6, Height - 6}, UIColors::Panel);
        DrawRectangleRec(numberBounds, UIColors::Empty);
    }

    char number[3];
    std::snprintf(number, sizeof(number), "%02d", slot + 1);
    // Fusion Pixel digits have trailing advance space and asymmetric vertical
    // whitespace. Correct their visible center after measuring the 32px text.
    Center(font_, number, numberBounds, 32, UIColors::Text, {2, -1});

    const Rectangle nameBounds = {x + 84, y + 20, 252, 32};
    if (player.occupied) {
        constexpr float badgeWidth = 60;
        constexpr float badgeGap = 12;
        // Reserve room for YOU even when a server-provided name is long.
        const float nameWidth = player.isLocal
            ? nameBounds.width - badgeWidth - badgeGap : nameBounds.width;
        BeginScissorMode(static_cast<int>(nameBounds.x), static_cast<int>(y + 6),
                         static_cast<int>(nameWidth), 60);
        DrawTextEx(font_, player.name.c_str(), {nameBounds.x, nameBounds.y},
                   32, letterSpacing, UIColors::Text);
        EndScissorMode();
        if (player.isLocal) {
            const float textWidth = MeasureTextEx(font_, player.name.c_str(), 32, letterSpacing).x;
            const Rectangle badge = {
                std::round(nameBounds.x + std::min(textWidth, nameWidth) + badgeGap),
                y + 21, badgeWidth, 30
            };
            DrawRectangleRec(badge, UIColors::LocalPlayer);
            Center(font_, "YOU", badge, 16, UIColors::Text);
        }
    } else {
        DrawTextEx(font_, "WAITING FOR PLAYER...", {nameBounds.x, y + 28}, 16, 1, UIColors::WaitingText);
    }

    const char* status = !player.occupied ? "EMPTY" : player.ready ? "READY" : "NOT READY";
    const Color statusColor = !player.occupied ? UIColors::Empty : player.ready ? UIColors::Ready : UIColors::NotReady;
    const Rectangle statusBounds = {x + 360, y + 18, 216, 36};
    DrawRectangleRec(statusBounds, statusColor);
    Center(font_, status, statusBounds, 16, UIColors::Text);
}

void PlayerCard::DrawRanking(Vector2 position, const RankingPlayer& player, const CharacterSprite* sprite) const {
    const float x=std::round(position.x), y=std::round(position.y);
    const auto texture=player.rank==1 ? (champion_?*champion_:Texture2D{}) : texture_;
    if(texture.id) DrawTexturePro(texture,{0,0,200,24},{x,y,Width,Height},{0,0},0,WHITE);
    else {
        DrawRectangleRec({x,y,Width,Height},UIColors::Text);
        DrawRectangleRec({x+3,y+3,Width-6,Height-6},UIColors::Panel);
        DrawTextEx(font_,player.rank==1?"CHAMPION SPRITE MISSING":"CARD SPRITE MISSING",{x+84,y+3},12,1,UIColors::Error);
    }
    // Champion PNG already contains its crown and has no rank-number box.
    if(player.rank!=1) {
        const auto number=std::to_string(player.rank);
        Center(font_,number.c_str(),{x+15,y+12,48,48},32,UIColors::Text,{2,-1});
    }
    if(sprite && sprite->texture.id && sprite->standingFrame.width>0 && sprite->standingFrame.height>0) {
        const auto frame=sprite->standingFrame;
        const int scale=static_cast<int>(std::min(48/frame.width,48/frame.height));
        if(scale>0) DrawTexturePro(sprite->texture,frame,
            {std::round(x+78+(48-frame.width*scale)/2),std::round(y+12+(48-frame.height*scale)/2),frame.width*scale,frame.height*scale},
            {0,0},0,WHITE);
    } else Center(font_,"?",{x+78,y+12,48,48},32,UIColors::WaitingText);
    const bool known=player.characterId>=0 && player.characterId<ROOM_CHARACTER_COUNT;
    DrawTextEx(font_,known?CharacterReveal::CharacterName(static_cast<CharacterId>(player.characterId)):"AWAITING DATA",
        {x+144,y+20},known?32:16,2,UIColors::Text);
    const std::string id="P"+std::to_string(player.playerId+1);
    Center(font_,id.c_str(),{x+366,y+18,108,36},32,UIColors::Text);
    if(player.isLocal) {
        DrawRectangleRec({x+492,y+21,84,30},UIColors::LocalPlayer);
        Center(font_,"YOU",{x+492,y+21,84,30},16,UIColors::Text);
    }
}
