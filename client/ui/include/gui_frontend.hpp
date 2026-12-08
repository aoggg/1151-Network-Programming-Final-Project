#pragma once
#include "lobby.hpp"
#include "main_menu.hpp"
#include "game_view.hpp"
#include "ui_assets.hpp"

// GUI-facing data only. The future adapter supplies validated snapshots; no sockets,
// raw messages or wire commands belong to this interface.
enum class GuiScreen { Menu, Lobby, Selection, Game };
enum class GuiActionType { None, CreateRoom, JoinRoom, LeaveRoom, Ready, ConfirmCharacter, CancelCharacter, Move };
struct GuiAction {
    GuiActionType type = GuiActionType::None;
    int roomId = -1;
    CharacterId character = CharacterId::Coral;
    direction moveDirection = down;
};
struct GuiFrame {
    GuiScreen screen = GuiScreen::Menu;
    LobbyState lobby;
    CharacterSelectionState selection;
    GameViewState game;
    std::string status;
    bool joinError = false;
};
class GuiFrontend {
public:
    explicit GuiFrontend(UiAssets& assets);
    bool Load();
    void Unload();
    // Apply EACH received snapshot in order, not just the last position in a batch.
    // newStage explicitly resets presentation timing; normal snapshots don't.
    void ApplyFrame(const GuiFrame& frame, bool newStage = false);
    GuiAction Update();
    void Draw() const;
private:
    GuiFrame frame_;
    MainMenu menu_;
    Lobby lobby_;
    CharacterSelection selection_;
    GameView game_;
};
