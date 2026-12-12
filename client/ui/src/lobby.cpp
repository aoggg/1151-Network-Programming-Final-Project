#include "lobby.hpp"
#include "ui_color.hpp"
#include <cmath>

namespace {
void Center(const Font& font, const std::string& text, float y, float size, Color color) {
    const auto measured = MeasureTextEx(font, text.c_str(), size, 2);
    DrawTextEx(font, text.c_str(), {std::round((960 - measured.x) / 2), std::round(y)}, size, 2, color);
}
}

Lobby::Lobby(Texture2D& cardTexture, Texture2D& blueButton, Texture2D& redButton, Font& font)
    : font_(font), missingSprite_(cardTexture.id == 0), card_(cardTexture, font),
      readyButton_(blueButton, {252, 570, 216, 72}, "READY", font, 32, UIColors::ButtonText),
      leaveButton_(redButton, {492, 570, 216, 72}, "LEAVE ROOM", font, 32, UIColors::RedButtonText) {}

void Lobby::SetState(const LobbyState& state) { state_ = state; }
const LobbyState& Lobby::GetState() const { return state_; }

LobbyAction Lobby::Update() {
    const bool ready = readyButton_.Update(state_.readyAllowed);
    const bool leave = leaveButton_.Update(state_.leaveAllowed);
    if (leave) return LobbyAction::LeaveRequested;
    if (ready) {
        for (const auto& player : state_.players) {
            if (player.occupied && player.isLocal) return LobbyAction::ToggleReadyRequested;
        }
    }
    return LobbyAction::None;
}

void Lobby::Draw(const char* status, Color statusColor) const {
    Center(font_, "ROOM " + state_.roomId, 62, 48, UIColors::Text);
    int count = 0;
    for (const auto& player : state_.players) if (player.occupied) ++count;
    Center(font_, std::to_string(count) + " / " + std::to_string(ROOM_MAX_PLAYERS) + " Players", 126, 32, UIColors::SecondaryText);
    for (std::size_t i = 0; i < state_.players.size(); ++i) {
        card_.Draw({180, 190 + static_cast<float>(i) * 90}, static_cast<int>(i), state_.players[i]);
    }
    readyButton_.Draw(state_.readyAllowed);
    leaveButton_.Draw(state_.leaveAllowed);
    if (*status != '\0') Center(font_, status, 666, 16, statusColor);
    if (missingSprite_) Center(font_, "MISSING player_card.png - PLACEHOLDER", 692, 16, UIColors::Error);
}
