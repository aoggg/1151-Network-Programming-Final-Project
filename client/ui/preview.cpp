#include "game_view.hpp"
#include "ui_assets.hpp"
#include "ui_color.hpp"
#include <string_view>

int main(int argc, char* argv[]) {
    const char* screenshotPath = nullptr;
    bool walkDemo = false;
    int localPlayer = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--screenshot" && i + 1 < argc) screenshotPath = argv[++i];
        else if (std::string_view(argv[i]) == "--walk-demo") walkDemo = true;
        else if (std::string_view(argv[i]) == "--player" && i + 1 < argc) {
            const std::string_view player(argv[++i]);
            if (player != "0" && player != "1") return 1;
            localPlayer = player == "0" ? 0 : 1;
        }
    }
    InitWindow(960, 720, "Bomberman - Offline Game Preview");
    SetTargetFPS(60);
    UiAssets assets;
    GameView game(assets.font8, assets.characterSprites);
    if (!assets.Load() || !game.Load()) {
        game.Unload(); assets.Unload(); CloseWindow(); return 1;
    }
    GameViewState mock;
    mock.localSlot = localPlayer;
    mock.phase = walkDemo ? Game_Start : Game_Start_Countdown;
    // Offline-only fixtures; never inject these positions into the network ClientState.
    mock.players[0] = {true, 0, XY{3, 4}};
    mock.players[1] = {true, 1, XY{15, 6}};
    game.SetState(mock);
    const double demoStart = GetTime();
    int previousStep = 0;
    int frames = 0;
    while (!WindowShouldClose()) {
        if (walkDemo) {
            // Simulated server snapshots along two clear corridors; no local prediction.
            const int step = static_cast<int>((GetTime() - demoStart) / GameView::MOVE_ANIMATION_DURATION);
            if (step != previousStep) {
                const int cycle = step % 24;
                const int offset = cycle <= 12 ? cycle : 24 - cycle;
                mock.players[0].position = XY{3 + offset, 4};
                mock.players[1].position = XY{15 - offset, 6};
                game.SetState(mock);
                previousStep = step;
            }
        }
        game.Update(); // M toggles the minimap; movement intents stay offline and are discarded.
        BeginDrawing(); ClearBackground(UIColors::Background);
        game.Draw(walkDemo ? "OFFLINE WALK DEMO - MOCK SERVER POSITIONS" : "OFFLINE PREVIEW - TWO FIXED POSITIONS");
        EndDrawing();
        if (screenshotPath && ++frames == 3) { TakeScreenshot(screenshotPath); break; }
    }
    game.Unload(); assets.Unload(); CloseWindow();
    return 0;
}
