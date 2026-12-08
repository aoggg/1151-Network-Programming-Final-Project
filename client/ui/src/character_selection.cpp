#include "character_selection.hpp"
#include "ui_color.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace {
constexpr float spacing = 2;
struct CharacterInfo {
    const char* name;
    Color color;
    const char* skill;
    const char* description;
    bool passive;
};
constexpr std::array<CharacterInfo, ROOM_CHARACTER_COUNT> characters = {{
    {"CORAL", UIColors::Coral, "INVISIBILITY",
     "短時間內隱藏自己，讓其他玩家無法看見你。", false},
    {"HONEY", UIColors::Honey, "EXTRA LIFE",
     "擁有兩條生命，比其他角色多一次生存機會。", true},
    {"SAGE", UIColors::Sage, "PORTAL",
     "使用傳送門，在地圖上的不同位置之間快速移動。", false},
    {"MIST", UIColors::Mist, "CONTROL CHAOS",
     "短時間內隨機打亂其他玩家的 WASD 方向對應。", false}
}};

bool Valid(CharacterId id) {
    const int index = static_cast<int>(id);
    return index >= 0 && index < static_cast<int>(characters.size());
}
Rectangle CardBounds(int i) { return {156.0f + i * 168, 132, 144, 192}; }

void Text(const Font& font, const std::string& text, Vector2 pos, float size, Color color,
          float textSpacing = spacing) {
    DrawTextEx(font, text.c_str(), {std::round(pos.x), std::round(pos.y)}, size, textSpacing, color);
}
void Center(const Font& font, const std::string& text, Rectangle bounds, float size, Color color,
            float textSpacing = spacing) {
    const auto measured = MeasureTextEx(font, text.c_str(), size, textSpacing);
    Text(font, text, {bounds.x + (bounds.width - measured.x) / 2,
                     bounds.y + (bounds.height - measured.y) / 2}, size, color, textSpacing);
}
// Trace a pixel-cut silhouette and its inset, keeping both frame weights square
// and aligned to integer pixels without covering the existing card sprite.
void PixelOutline(Rectangle r, Color color, int thickness = 3) {
    const auto cut = [](int row, int height) {
        const int edge = std::min(row, height - 1 - row);
        return edge < 3 ? 6 : edge < 6 ? 3 : 0;
    };
    const int height = static_cast<int>(r.height);
    for (int row = 0; row < height; ++row) {
        const int outer = cut(row, height);
        if (row < thickness || row >= height - thickness) {
            DrawRectangleRec({r.x + outer, r.y + row, r.width - outer * 2, 1}, color);
        } else {
            const int inner = thickness + cut(row - thickness, height - 2 * thickness);
            const float width = static_cast<float>(std::max(0, inner - outer));
            DrawRectangleRec({r.x + outer, r.y + row, width, 1}, color);
            DrawRectangleRec({r.x + r.width - inner, r.y + row, width, 1}, color);
        }
    }
}
bool HasFrame(const CharacterSprite& sprite) {
    const auto r = sprite.standingFrame;
    return sprite.texture.id != 0 && sprite.scale > 0 && r.x >= 0 && r.y >= 0 &&
           r.width > 0 && r.height > 0 && r.x + r.width <= sprite.texture.width &&
           r.y + r.height <= sprite.texture.height;
}
}

CharacterSelection::CharacterSelection(Texture2D& card, Texture2D& button, Texture2D& redButton, Font& font,
                                     Font& detailFont, Font& bodyFont,
                                     const std::array<CharacterSprite, ROOM_CHARACTER_COUNT>& sprites)
    : card_(card), font_(font), detailFont_(detailFont), bodyFont_(bodyFont), sprites_(sprites),
      confirm_(button, {372, 616, 216, 72}, "CONFIRM", detailFont, 42, UIColors::ButtonText),
      cancel_(redButton, {372, 616, 216, 72}, "CANCEL", detailFont, 42, UIColors::RedButtonText) {
    if (card_.id != 0) SetTextureFilter(card_, TEXTURE_FILTER_POINT);
    for (const auto& sprite : sprites_)
        if (sprite.texture.id != 0) SetTextureFilter(sprite.texture, TEXTURE_FILTER_POINT);
}

std::optional<CharacterId> CharacterSelection::LocalConfirmed() const {
    if (state_.localSlot < 0 || state_.localSlot >= ROOM_MAX_PLAYERS) return std::nullopt;
    const auto& local = state_.players[state_.localSlot];
    if (local.occupied && local.confirmed && Valid(*local.confirmed)) return local.confirmed;
    return std::nullopt;
}

void CharacterSelection::SetState(const CharacterSelectionState& state) {
    if (state_.localSlot != state.localSlot || state_.selectionOpen != state.selectionOpen)
        pressedCard_ = -1;
    state_ = state;
    if (const auto confirmed = LocalConfirmed()) preview_ = *confirmed;
}
const CharacterSelectionState& CharacterSelection::GetState() const { return state_; }
CharacterId CharacterSelection::GetPreview() const { return preview_; }

void CharacterSelection::StartCountdown(double seconds) {
    SetCountdownDeadline(GetTime() + std::max(0.0, seconds));
}

void CharacterSelection::SetCountdownDeadline(std::optional<double> deadline) {
    countdownDeadline_ = deadline;
}

std::optional<int> CharacterSelection::GetSecondsRemaining() const {
    if (!countdownDeadline_) return std::nullopt;
    // Ceil keeps 00:10 visible for the first second and 00:01 until expiry.
    return static_cast<int>(std::ceil(std::max(0.0, *countdownDeadline_ - GetTime())));
}

bool CharacterSelection::IsCountdownExpired() const {
    return countdownDeadline_ && GetTime() >= *countdownDeadline_;
}

bool CharacterSelection::CanConfirm() const {
    if (!state_.selectionOpen || IsCountdownExpired() || state_.localSlot < 0 || state_.localSlot >= ROOM_MAX_PLAYERS ||
        !state_.players[state_.localSlot].occupied || LocalConfirmed()) return false;
    for (int p = 0; p < ROOM_MAX_PLAYERS; ++p) {
        const auto& player = state_.players[p];
        if (p != state_.localSlot && player.occupied && player.confirmed == preview_) return false;
    }
    return true;
}

CharacterSelectionRequest CharacterSelection::Update() {
    const auto confirmed = LocalConfirmed();
    const auto mouse = GetMousePosition();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        pressedCard_ = -1;
        if (state_.selectionOpen && !confirmed) {
            for (int i = 0; i < ROOM_CHARACTER_COUNT; ++i)
                if (CheckCollisionPointRec(mouse, CardBounds(i))) pressedCard_ = i;
        }
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        if (state_.selectionOpen && !confirmed && pressedCard_ >= 0 &&
            CheckCollisionPointRec(mouse, CardBounds(pressedCard_)))
            preview_ = static_cast<CharacterId>(pressedCard_);
        pressedCard_ = -1;
    }
    const bool confirmClicked = confirm_.Update(CanConfirm());
    const bool cancelClicked = cancel_.Update(state_.selectionOpen && !IsCountdownExpired() &&
                                              state_.cancelAllowed && confirmed.has_value());
    if (!state_.selectionOpen || IsCountdownExpired() || state_.localSlot < 0 || state_.localSlot >= ROOM_MAX_PLAYERS ||
        !state_.players[state_.localSlot].occupied) return {};
    if (confirmed && cancelClicked) return {CharacterSelectionAction::CancelRequested, std::nullopt};
    if (CanConfirm() && confirmClicked) return {CharacterSelectionAction::ConfirmRequested, preview_};
    return {};
}

void CharacterSelection::Draw(const char* status) const {
    Center(detailFont_, "SELECT CHARACTER", {0, 30, 960, 64}, 42, UIColors::Text);
    const auto localConfirmed = LocalConfirmed();
    const auto remaining = GetSecondsRemaining();
    const char* hint = !state_.selectionOpen ? "SELECTION CLOSED" :
        IsCountdownExpired() ? "TIME'S UP" :
        localConfirmed ? (state_.cancelAllowed ? "CANCEL TO CHANGE" : "SELECTION LOCKED") :
                         "CLICK TO PREVIEW";
    Text(font_, hint, {156, 98}, 16, UIColors::SecondaryText);
    std::string timer = state_.selectionOpen ? "TIME LEFT --:--" : "SELECTION ENDED";
    Color timerColor = UIColors::SecondaryText;
    if (state_.selectionOpen && remaining) {
        const int minutes = *remaining / 60;
        const int seconds = *remaining % 60;
        timer = "TIME LEFT " + std::string(minutes < 10 ? "0" : "") + std::to_string(minutes) +
                ":" + (seconds < 10 ? "0" : "") + std::to_string(seconds);
        timerColor = *remaining == 0 ? UIColors::TimerExpired :
                     *remaining <= 3 ? UIColors::TimerWarning : UIColors::Text;
    }
    const auto timerSize = MeasureTextEx(bodyFont_, timer.c_str(), 24, spacing);
    Text(bodyFont_, timer, {804 - timerSize.x, 94}, 24, timerColor);
    bool missingSprite = false;
    for (int i = 0; i < ROOM_CHARACTER_COUNT; ++i) {
        const auto r = CardBounds(i);
        const auto& info = characters[i];
        if (card_.id != 0) DrawTexturePro(card_, {0, 0, 48, 64}, r, {0, 0}, 0, WHITE);
        else {
            DrawRectangleRec(r, UIColors::Panel);
            PixelOutline(r, UIColors::Text);
        }
        DrawRectangleRec({r.x + 15, r.y + 15, 114, 9}, info.color);
        const auto& sprite = sprites_[i];
        if (HasFrame(sprite)) {
            // Keep the complete frame, including transparent margins. The 96px
            // display area ends before the name and starts below the color bar.
            constexpr float displayTop = 24;
            constexpr float displayHeight = 96;
            // Fit large frames with a whole-number scale; never stretch a sheet.
            const int fit = static_cast<int>(std::min(108 / sprite.standingFrame.width,
                                                     displayHeight / sprite.standingFrame.height));
            if (fit >= 1) {
                const int scale = std::min(sprite.scale, fit);
                const float w = sprite.standingFrame.width * scale;
                const float h = sprite.standingFrame.height * scale;
                DrawTexturePro(sprite.texture, sprite.standingFrame,
                               {std::round(r.x + (r.width - w) / 2),
                                std::round(r.y + displayTop + (displayHeight - h) / 2), w, h}, {0, 0}, 0, WHITE);
            } else {
                missingSprite = true;
                Center(bodyFont_, "FRAME TOO BIG", {r.x, r.y + 60, 144, 48}, 12, UIColors::SecondaryText);
            }
        } else {
            missingSprite = true;
            // Explicit stand-in, not invented character artwork.
            DrawRectangleRec({r.x + 51, r.y + 42, 42, 54}, UIColors::Empty);
            Center(font_, "?", {r.x + 51, r.y + 42, 42, 54}, 32, UIColors::SecondaryText);
            Center(bodyFont_, "NO SPRITE", {r.x, r.y + 102, 144, 20}, 12, UIColors::SecondaryText);
        }
        std::array<int, ROOM_MAX_PLAYERS> occupants{};
        int tagCount = 0;
        for (int p = 0; p < ROOM_MAX_PLAYERS; ++p) {
            const auto& player = state_.players[p];
            if (player.occupied && player.confirmed == static_cast<CharacterId>(i))
                occupants[tagCount++] = p;
        }
        // Only the rare 3/4-tag case needs a second row; move its name up 12px.
        const float nameY = tagCount > 2 ? 111.0f : 123.0f;
        Center(bodyFont_, info.name, {r.x, r.y + nameY, 144, 36}, 24, UIColors::Text);
        for (int tag = 0; tag < tagCount; ++tag) {
            const int row = tag / 2;
            const int rowCount = std::min(2, tagCount - row * 2);
            constexpr float badgeWidth = 54;
            constexpr float gap = 6;
            const float rowWidth = rowCount * badgeWidth + (rowCount - 1) * gap;
            const float tagY = tagCount > 2 ? 138.0f + row * 27 : 162.0f;
            const Rectangle badge = {
                r.x + (r.width - rowWidth) / 2 + (tag % 2) * (badgeWidth + gap),
                r.y + tagY, badgeWidth, 24
            };
            const int p = occupants[tag];
            DrawRectangleRec(badge, p == state_.localSlot ? UIColors::LocalPlayer : UIColors::PlayerTag);
            Center(bodyFont_, p == state_.localSlot ? "YOU" : "P" + std::to_string(p + 1),
                   badge, 24, UIColors::Text, 0);
        }
        if (localConfirmed == static_cast<CharacterId>(i))
            PixelOutline({r.x - 6, r.y - 6, r.width + 12, r.height + 12}, UIColors::LocalPlayer);
        else if (state_.selectionOpen && !localConfirmed && static_cast<int>(preview_) == i)
            PixelOutline({r.x - 6, r.y - 6, r.width + 12, r.height + 12}, UIColors::LocalPlayer);

    }

    const auto& info = characters[static_cast<int>(preview_)];
    DrawRectangleRec({156, 356, 648, 150}, UIColors::Panel);
    DrawRectangleRec({156, 356, 6, 150}, info.color);
    Text(bodyFont_, info.name, {180, 366}, 24, UIColors::Text);
    const std::string type = info.passive ? "PASSIVE" : "ACTIVE / PRESS Q";
    const auto typeSize = MeasureTextEx(font_, type.c_str(), 16, spacing);
    Text(font_, type, {780 - typeSize.x, 370}, 16, UIColors::Text);
    Text(bodyFont_, info.skill, {180, 398}, 24, UIColors::Text);
    // 10px design at 2x: 20px Chinese glyphs in a 28px line box.
    // All four complete descriptions measure below the panel's 600px text width.
    Text(detailFont_, info.description, {180, 440}, 28, UIColors::Text);

    int participants = 0;
    int confirmedCount = 0;
    std::string waiting;
    for (int p = 0; p < ROOM_MAX_PLAYERS; ++p) {
        const auto& player = state_.players[p];
        if (!player.occupied) continue;
        ++participants;
        if (player.confirmed && Valid(*player.confirmed)) ++confirmedCount;
        else {
            if (!waiting.empty()) waiting += ", ";
            waiting += "P" + std::to_string(p + 1);
        }
    }
    Center(bodyFont_, std::to_string(confirmedCount) + " / " +
           std::to_string(participants) + " CONFIRMED", {156, 518, 648, 28}, 24, UIColors::Text);
    const float progressWidth = participants > 0 ? participants * 36.0f - 6 : 0;
    int block = 0;
    for (const auto& player : state_.players) {
        if (!player.occupied) continue;
        const bool confirmed = player.confirmed && Valid(*player.confirmed);
        DrawRectangleRec({(960 - progressWidth) / 2 + block * 36, 552, 30, 9},
                         confirmed ? UIColors::Ready : UIColors::Unconfirmed);
        ++block;
    }
    const std::string progressHint = participants == 0 ? "WAITING FOR PLAYERS" :
        waiting.empty() ? "ALL CONFIRMED - WAITING FOR SERVER" : "WAITING FOR " + waiting;
    Center(font_, progressHint, {156, 572, 648, 24}, 16, UIColors::SecondaryText);
    if (localConfirmed) cancel_.Draw(state_.selectionOpen && !IsCountdownExpired() && state_.cancelAllowed);
    else confirm_.Draw(CanConfirm());

    Center(bodyFont_, missingSprite ? "CHARACTER SPRITES MISSING - PLACEHOLDERS" : status,
           {0, 696, 960, 24}, 24, UIColors::SecondaryText);
    if (card_.id == 0)
        Center(bodyFont_, "MISSING character_card.png - PLACEHOLDER", {0, 334, 960, 18}, 12, UIColors::Error);
}
