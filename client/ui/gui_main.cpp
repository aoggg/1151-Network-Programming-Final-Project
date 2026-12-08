#include "gui_frontend.hpp"

// Offline GUI harness only. Replace this harness with an adapter to the user's
// C implementation once its interface is agreed; do not parse/send protocol here.
namespace {
GuiFrame MockFrame(GuiScreen screen) {
    GuiFrame frame;
    frame.screen = screen;
    frame.status = "OFFLINE GUI - MOCK DATA - F1/F2/F3/F4 SCREENS";
    frame.lobby.roomId = "1234";
    frame.lobby.players[0] = {"PLAYER 0", true, true, false};
    frame.lobby.players[1] = {"PLAYER 1", true, false, true};
    frame.selection.players[0] = {true, std::nullopt};
    frame.selection.players[1] = {true, CharacterId::Honey};
    frame.game.phase = Game_Start;
    frame.game.localSlot = 0;
    frame.game.players[0] = {true, 0, XY{3,4}};
    frame.game.players[1] = {true, 1, XY{15,6}};
    return frame;
}
}
int main() {
    InitWindow(960, 720, "Bomberman - Offline GUI"); SetTargetFPS(60);
    UiAssets assets;
    if (!assets.Load()) { assets.Unload(); CloseWindow(); return 1; }
    GuiFrontend gui(assets);
    if (!gui.Load()) { gui.Unload(); assets.Unload(); CloseWindow(); return 1; }
    auto frame = MockFrame(GuiScreen::Menu);
    gui.ApplyFrame(frame, true);
    while (!WindowShouldClose()) {
        bool changedScreen = false;
        if (IsKeyPressed(KEY_F1)) { frame = MockFrame(GuiScreen::Menu); changedScreen = true; }
        if (IsKeyPressed(KEY_F2)) { frame = MockFrame(GuiScreen::Lobby); changedScreen = true; }
        if (IsKeyPressed(KEY_F3)) { frame = MockFrame(GuiScreen::Selection); changedScreen = true; }
        if (IsKeyPressed(KEY_F4)) { frame = MockFrame(GuiScreen::Game); changedScreen = true; }
        if (changedScreen) gui.ApplyFrame(frame, true);
        const auto action = gui.Update();
        // Explicit UI mock responses. None of these actions contacts a server.
        if (action.type == GuiActionType::CreateRoom || action.type == GuiActionType::JoinRoom) {
            frame = MockFrame(GuiScreen::Lobby);
            if (action.type == GuiActionType::JoinRoom) frame.lobby.roomId = std::to_string(action.roomId);
            gui.ApplyFrame(frame, true);
        } else if (action.type == GuiActionType::LeaveRoom) {
            frame = MockFrame(GuiScreen::Menu); gui.ApplyFrame(frame, true);
        } else if (action.type == GuiActionType::Ready) {
            frame = MockFrame(GuiScreen::Selection); gui.ApplyFrame(frame, true);
        } else if (action.type == GuiActionType::ConfirmCharacter) {
            frame.selection.players[0].confirmed = action.character; gui.ApplyFrame(frame);
        } else if (action.type == GuiActionType::CancelCharacter) {
            frame.selection.players[0].confirmed.reset(); gui.ApplyFrame(frame);
        }
        // Move is returned to the future C adapter; offline fixtures stay fixed.
        BeginDrawing(); gui.Draw(); EndDrawing();
    }
    gui.Unload(); assets.Unload(); CloseWindow(); return 0;
}
