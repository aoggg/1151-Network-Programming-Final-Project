#pragma once

#include <array>
#include <string>
#include "common.h"
#include "button.hpp"
#include "player_card.hpp"

struct LobbyState {
    std::string roomId;
    std::array<LobbyPlayer, ROOM_MAX_PLAYERS> players{};
    bool readyAllowed = true, leaveAllowed = true;
};

enum class LobbyAction { None, ReadyRequested, UnreadyRequested, LeaveRequested };

class Lobby {
public:
    Lobby(Texture2D& cardTexture, Texture2D& blueButton, Texture2D& redButton, Font& font);
    // Supply a complete authoritative room snapshot here when networking is added.
    void SetState(const LobbyState& state);
    const LobbyState& GetState() const;
    void CancelInteraction();
    // Returns intent only. Never changes the displayed ready state itself.
    LobbyAction Update();
    void Draw(const char* status = "GUI PREVIEW - MOCK DATA", Color statusColor = UIColors::SecondaryText) const;

private:
    const LobbyPlayer* LocalPlayer() const;

    LobbyState state_;
    Font& font_;
    bool missingSprite_;
    PlayerCard card_;
    Button readyButton_;
    Button cancelReadyButton_;
    Button leaveButton_;
};
