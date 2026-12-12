#include "main_menu.hpp"
#include "ui_color.hpp"

#include <charconv>
#include <cmath>

namespace {
constexpr float width = 960;
constexpr int fontSize = 32;
constexpr float letterSpacing = 2;
constexpr float panelWidth = 420;
constexpr Rectangle createPanel = {48, 224, panelWidth, 340};
constexpr Rectangle joinPanel = {492, 224, panelWidth, 340};
constexpr Rectangle inputBounds = {594, joinPanel.y + 120, 216, 72};
constexpr Rectangle joinBounds = {inputBounds.x, inputBounds.y + inputBounds.height + 16, 216, 72};
constexpr Rectangle createBounds = {150, (inputBounds.y + joinBounds.y) / 2, 216, 72};

void DrawCenteredLabel(Font font, const char* label, Rectangle bounds,
                       float size, float spacing, Color color) {
    const Vector2 measured = MeasureTextEx(font, label, size, spacing);
    DrawTextEx(font, label, {
        std::round(bounds.x + (bounds.width - measured.x) / 2),
        std::round(bounds.y + (bounds.height - measured.y) / 2)
    }, size, spacing, color);
}
}

MainMenu::MainMenu(Texture2D& buttonTexture, Texture2D& inputTexture, Font& font)
    : font_(font),
      createButton_(buttonTexture, createBounds, "建立房間", font, fontSize, UIColors::ButtonText),
      joinButton_(buttonTexture, joinBounds, "加入房間", font, fontSize, UIColors::ButtonText),
      roomInput_(inputTexture, inputBounds, font, fontSize) {}

MenuRequest MainMenu::Update() {
    const bool enterPressed = roomInput_.Update();
    const bool create = createButton_.Update(createAllowed_);
    const bool join = joinButton_.Update(joinAllowed_) || (enterPressed && joinAllowed_);
    if (create) return {MenuAction::CreateRoom};
    if (!join) return {};

    const std::string& text = roomInput_.GetText();
    const char* end = text.data() + text.size();
    int roomId;
    const auto result = std::from_chars(text.data(), end, roomId);
    const bool invalid = result.ec != std::errc{} || result.ptr != end;
    roomInput_.SetError(invalid);
    return invalid ? MenuRequest{} : MenuRequest{MenuAction::JoinRoom, roomId};
}

void MainMenu::SetJoinError(bool error) {
    roomInput_.SetError(error);
}
void MainMenu::SetPermissions(bool create, bool join) { createAllowed_ = create; joinAllowed_ = join; }

void MainMenu::Draw(const char* status, Color statusColor) const {
    const Font titleFont = GetFontDefault();
    DrawCenteredLabel(titleFont, "BOMBERMAN", {0, 100, width, 72}, 70, 4, UIColors::Text);

    DrawRectangleRec(createPanel, UIColors::Panel);
    DrawRectangleRec(joinPanel, UIColors::Panel);
    DrawCenteredLabel(font_, "建立新房間", {createPanel.x, createPanel.y + 20, panelWidth, 44},
                      fontSize, letterSpacing, UIColors::Text);
    DrawCenteredLabel(font_, "加入現有房間", {joinPanel.x, joinPanel.y + 20, panelWidth, 44},
                      fontSize, letterSpacing, UIColors::Text);

    createButton_.Draw(createAllowed_);
    roomInput_.Draw();
    joinButton_.Draw(joinAllowed_);
    DrawCenteredLabel(titleFont, status, {0, 650, width, 40}, 20, 2, statusColor);
}
