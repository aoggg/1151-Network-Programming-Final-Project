#include "character_selection.hpp"
#include "ui_assets.hpp"
#include "ui_color.hpp"

#include <string_view>

namespace {
CharacterSelectionState MakeMockSelection() {
    return {{{{true, std::nullopt}, {true, CharacterId::Honey},
              {true, CharacterId::Mist}, {true, std::nullopt}}}, 0};
}
// Offline authority simulation: re-check the latest room state, even if the UI
// already disabled a taken role. A real server must perform this check atomically.
bool ApplyMockSelectionRequest(CharacterSelectionState& state, const CharacterSelectionRequest& request) {
    if (!state.selectionOpen || state.localSlot < 0 || state.localSlot >= 4 ||
        !state.players[state.localSlot].occupied) return false;
    auto& local = state.players[state.localSlot];
    if (request.action == CharacterSelectionAction::CancelRequested) {
        if (!local.confirmed) return false;
        local.confirmed.reset();
        return true;
    }
    if (request.action != CharacterSelectionAction::ConfirmRequested || local.confirmed ||
        !request.character || static_cast<int>(*request.character) < 0 ||
        static_cast<int>(*request.character) >= 4) return false;
    for (int p = 0; p < 4; ++p) {
        if (p != state.localSlot && state.players[p].occupied &&
            state.players[p].confirmed == request.character) return false;
    }
    local.confirmed = request.character;
    return true;
}

}

int main(int argc, char* argv[]) {
    const char* screenshotPath = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--screenshot" && i + 1 < argc) screenshotPath = argv[++i];
    }
    InitWindow(960, 720, "Bomberman - Character Selection Preview");
    SetTargetFPS(60);

    UiAssets assets;
    if (!assets.Load()) {
        assets.Unload();
        CloseWindow();
        return 1;
    }
    CharacterSelection selection(assets.characterCard, assets.blueButton, assets.redButton, assets.font,
                                 assets.font10, assets.font8, assets.characterSprites);
    selection.SetState(MakeMockSelection());
    selection.StartCountdown(10.0); // Offline phase start only; never in SetState.

    int renderedFrames = 0;
    while (!WindowShouldClose()) {
        const auto request = selection.Update();
        if (request.action != CharacterSelectionAction::None && !selection.IsCountdownExpired()) {
            // Offline server-reply simulation ONLY. Production must send the intent
            // through its adapter and wait for the server's authoritative snapshot.
            auto mockReply = selection.GetState();
            if (ApplyMockSelectionRequest(mockReply, request)) selection.SetState(mockReply);
        }
        BeginDrawing();
        ClearBackground(UIColors::Background);
        selection.Draw();
        EndDrawing();
        if (screenshotPath != nullptr && ++renderedFrames == 3) {
            TakeScreenshot(screenshotPath);
            break;
        }
    }
    assets.Unload();
    CloseWindow();
    return 0;
}
