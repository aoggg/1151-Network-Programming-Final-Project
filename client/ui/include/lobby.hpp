#pragma once

#include <array>
#include <string>
#include "common.h"
#include "button.hpp"
#include "player_card.hpp"

struct LobbyState {
    std::string roomId;
    std::array<LobbyPlayer, ROOM_MAX_PLAYERS> players{};
};

enum class LobbyAction { None, ToggleReadyRequested, LeaveRequested };

class Lobby {
public:
    Lobby(Texture2D& cardTexture, Texture2D& blueButton, Texture2D& redButton, Font& font);
    // Supply a complete authoritative room snapshot here when networking is added.
    void SetState(const LobbyState& state);
    const LobbyState& GetState() const;
    // Returns intent only. Never changes the displayed ready state itself.
    LobbyAction Update();
    void Draw(const char* status = "GUI PREVIEW - MOCK DATA") const;

private:
    LobbyState state_;
    Font& font_;
    bool missingSprite_;
    PlayerCard card_;
    Button readyButton_;
    Button leaveButton_;
};
