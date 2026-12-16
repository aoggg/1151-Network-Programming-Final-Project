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
      cancelReadyButton_(redButton, {252, 570, 216, 72}, "CANCEL READY", font, 32, UIColors::RedButtonText),
      leaveButton_(redButton, {492, 570, 216, 72}, "LEAVE ROOM", font, 32, UIColors::RedButtonText) {}

void Lobby::SetState(const LobbyState& state) {
    const auto* previous = LocalPlayer();
    const bool wasReady = previous && previous->ready;
    state_ = state;
    const auto* current = LocalPlayer();
    if (!current || wasReady != current->ready) {
        readyButton_.CancelPress();
        cancelReadyButton_.CancelPress();
    }
}
const LobbyState& Lobby::GetState() const { return state_; }

const LobbyPlayer* Lobby::LocalPlayer() const {
    for (const auto& player : state_.players) {
        if (player.occupied && player.isLocal) return &player;
    }
    return nullptr;
}

void Lobby::CancelInteraction() {
    readyButton_.CancelPress();
    cancelReadyButton_.CancelPress();
    leaveButton_.CancelPress();
}

LobbyAction Lobby::Update() {
    const auto* local = LocalPlayer();
    const bool isReady = local && local->ready;
    auto& button = isReady ? cancelReadyButton_ : readyButton_;
    const bool clicked = button.Update(local && state_.readyAllowed);
    if (leaveButton_.Update(state_.leaveAllowed)) return LobbyAction::LeaveRequested;
    if (clicked) return isReady ? LobbyAction::UnreadyRequested : LobbyAction::ReadyRequested;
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
    const auto* local = LocalPlayer();
    const auto& button = local && local->ready ? cancelReadyButton_ : readyButton_;
    button.Draw(local && state_.readyAllowed);
    leaveButton_.Draw(state_.leaveAllowed);
    if (*status != '\0') Center(font_, status, 666, 16, statusColor);
    if (missingSprite_) Center(font_, "MISSING player_card.png - PLACEHOLDER", 692, 16, UIColors::Error);
}
