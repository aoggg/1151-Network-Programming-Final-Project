#pragma once

#include <array>
#include <optional>
#include "button.hpp"

// UI identities only: the network adapter must explicitly map server character IDs.
enum class CharacterId { Coral, Honey, Sage, Mist };

struct CharacterPlayer {
    bool occupied = false;
    std::optional<CharacterId> confirmed;
};

struct CharacterSelectionState {
    std::array<CharacterPlayer, 4> players{};
    int localSlot = 0;
    bool cancelAllowed = true;
    bool selectionOpen = true; // Set false when the server ends character selection.
};

enum class CharacterSelectionAction { None, ConfirmRequested, CancelRequested };
struct CharacterSelectionRequest {
    CharacterSelectionAction action = CharacterSelectionAction::None;
    std::optional<CharacterId> character;
};

// Borrowed texture plus explicit frame metadata. Never infer a frame from a sheet's size.
struct CharacterSprite {
    Texture2D texture{};
    Rectangle standingFrame{};
    int scale = 4;
};

class CharacterSelection {
public:
    CharacterSelection(Texture2D& card, Texture2D& button, Texture2D& redButton, Font& font,
                       Font& detailFont, Font& bodyFont,
                       const std::array<CharacterSprite, 4>& sprites = {});
    void SetState(const CharacterSelectionState& state);
    const CharacterSelectionState& GetState() const;
    CharacterId GetPreview() const;
    // Explicitly start a NEW phase; SetState/confirm/cancel never restart time.
    void StartCountdown(double seconds);
    // Deadline uses raylib GetTime's local monotonic clock. The network adapter
    // must convert a server deadline or remaining duration into this clock domain.
    // No deadline means unknown time (no invented countdown for the live client).
    void SetCountdownDeadline(std::optional<double> deadline);
    std::optional<int> GetSecondsRemaining() const;
    bool IsCountdownExpired() const;
    bool CanConfirm() const;
    // Returns intent only. Confirm/cancel results must arrive through SetState.
    CharacterSelectionRequest Update();
    void Draw(const char* status = "GUI PREVIEW - MOCK DATA") const;

private:
    std::optional<CharacterId> LocalConfirmed() const;
    Texture2D& card_;
    Font& font_;
    Font& detailFont_;
    Font& bodyFont_;
    std::array<CharacterSprite, 4> sprites_;
    CharacterSelectionState state_;
    CharacterId preview_ = CharacterId::Coral;
    std::optional<double> countdownDeadline_;
    int pressedCard_ = -1;
    Button confirm_;
    Button cancel_;
};
