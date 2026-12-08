#include "gui_frontend.hpp"
#include "ui_color.hpp"

GuiFrontend::GuiFrontend(UiAssets& a)
    : menu_(a.blueButton, a.input, a.font),
      lobby_(a.playerCard, a.blueButton, a.redButton, a.font),
      selection_(a.characterCard, a.blueButton, a.redButton, a.font, a.font10, a.font8, a.characterSprites),
      game_(a.font8, a.characterSprites) {}
bool GuiFrontend::Load() { return game_.Load(); }
void GuiFrontend::Unload() { game_.Unload(); }
void GuiFrontend::ApplyFrame(const GuiFrame& frame, bool newStage) {
    if (newStage || frame.screen != frame_.screen) {
        game_.Reset();
        if (frame.screen == GuiScreen::Selection) selection_.StartCountdown(10);
        else selection_.SetCountdownDeadline(std::nullopt);
    }
    frame_ = frame;
    menu_.SetJoinError(frame.joinError);
    lobby_.SetState(frame.lobby);
    selection_.SetState(frame.selection);
    if (frame.screen == GuiScreen::Game) game_.SetState(frame.game);
}
GuiAction GuiFrontend::Update() {
    GuiAction action;
    switch (frame_.screen) {
        case GuiScreen::Menu: {
            const auto request = menu_.Update();
            if (request.action == MenuAction::CreateRoom) action.type = GuiActionType::CreateRoom;
            if (request.action == MenuAction::JoinRoom) { action.type = GuiActionType::JoinRoom; action.roomId = request.roomId; }
            break;
        }
        case GuiScreen::Lobby: {
            const auto request = lobby_.Update();
            if (request == LobbyAction::LeaveRequested) action.type = GuiActionType::LeaveRoom;
            if (request == LobbyAction::ToggleReadyRequested) action.type = GuiActionType::Ready;
            break;
        }
        case GuiScreen::Selection: {
            const auto request = selection_.Update();
            if (request.action == CharacterSelectionAction::ConfirmRequested && request.character) {
                action.type = GuiActionType::ConfirmCharacter; action.character = *request.character;
            }
            if (request.action == CharacterSelectionAction::CancelRequested) action.type = GuiActionType::CancelCharacter;
            break;
        }
        case GuiScreen::Game:
            if (const auto move = game_.Update()) { action.type = GuiActionType::Move; action.moveDirection = *move; }
            break;
    }
    return action;
}
void GuiFrontend::Draw() const {
    ClearBackground(UIColors::Background);
    switch (frame_.screen) {
        case GuiScreen::Menu: menu_.Draw(frame_.status.c_str(), UIColors::SecondaryText); break;
        case GuiScreen::Lobby: lobby_.Draw(frame_.status.c_str()); break;
        case GuiScreen::Selection: selection_.Draw(frame_.status.c_str()); break;
        case GuiScreen::Game: game_.Draw(frame_.status.c_str()); break;
    }
}
