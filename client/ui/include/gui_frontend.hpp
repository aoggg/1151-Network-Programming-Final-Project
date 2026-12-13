#pragma once
#include "lobby.hpp"
#include "main_menu.hpp"
#include "game_view.hpp"
#include "game_results.hpp"
#include "ui_assets.hpp"
#include "client/include/gui_entry.h"
#include <unordered_set>

struct GuiFrame {
    GuiScreenId screen = GUI_MENU;
    LobbyState lobby;
    CharacterSelectionState selection;
    GameViewState game;
    GuiPermissions allowed{};
    std::optional<double> selectionDeadline;
    std::string status = "WAITING FOR C CLIENT";
    bool joinError = false;
    Color statusColor = UIColors::SecondaryText;
    GuiErrorPopup error{};
    GameResultsState results;
};
class GuiFrontend {
public:
    explicit GuiFrontend(UiAssets& assets);
    bool Load(); // Assets only; formal GUI never opens an arena file.
    void Unload();
    void ApplyFrame(const GuiFrame& frame, bool newStage = false);
    std::vector<GuiEffectEvent> TakePendingEffects();
    std::vector<GuiIntent> Update();
    void Draw() const;
    GuiScreenId GetScreen() const { return screen_; }
    bool IsErrorPopupVisible() const;
    std::optional<int> GetSelectionSecondsRemaining() const { return selection_.GetSecondsRemaining(); }
    std::optional<int> GetResultsSecondsRemaining() const { return results_.GetSecondsRemaining(); }
private:
    GuiScreenId screen_ = GUI_MENU;
    std::string status_;
    Color statusColor_ = UIColors::SecondaryText;
    GuiErrorPopup error_{};
    MainMenu menu_;
    Lobby lobby_;
    CharacterSelection selection_;
    CharacterReveal reveal_;
    GameResults results_;
    GameView game_;
    Button errorOk_;
    Font& popupBaseFont_;
    Font popupFont_{}; // Same Fusion Pixel font, atlas includes the supplied error text.
    std::string popupText_;
    std::unordered_set<std::uint64_t> dismissedErrors_;
    int popupScroll_ = 0;
    float popupWheel_ = 0;
    bool inSelectionPhase_ = false;
    std::uint64_t selectionStage_ = 0;
    std::optional<double> selectionEstimateDeadline_;
    void DrawErrorPopup() const;
};
