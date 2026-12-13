#include "game_view.hpp"
#include "offline_arena.hpp"
#include "ui_assets.hpp"
#include "ui_color.hpp"
#include <string_view>
#include <algorithm>
#include <cstdlib>
#include <cmath>

int main(int argc, char* argv[]) {
    const char* screenshotPath = nullptr;
    bool walkDemo = false;
    bool dizzyDemo = false, edgeDemo = false, bombDemo = false;
    bool deadDemo = false;
    bool effectsDemo = false;
    bool collisionDemo = false;
    bool deathAnimationDemo = false;
    bool minimapDemo = false, invisibleDemo = false;
    double screenshotAfter = -1;
    int spectatorDemo = -1;
    int localPlayer = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--screenshot" && i + 1 < argc) screenshotPath = argv[++i];
        else if (std::string_view(argv[i]) == "--walk-demo") walkDemo = true;
        else if (std::string_view(argv[i]) == "--dizzy-demo") dizzyDemo = true;
        else if (std::string_view(argv[i]) == "--edge-demo") edgeDemo = true;
        else if (std::string_view(argv[i]) == "--bomb-demo") bombDemo = true;
        else if (std::string_view(argv[i]) == "--minimap-demo") minimapDemo = true;
        else if (std::string_view(argv[i]) == "--invisible-demo") invisibleDemo = minimapDemo = true;
        else if (std::string_view(argv[i]) == "--dead-demo") deadDemo = true;
        else if (std::string_view(argv[i]) == "--effects-demo") effectsDemo = true;
        else if (std::string_view(argv[i]) == "--collision-demo") collisionDemo = true;
        else if (std::string_view(argv[i]) == "--death-animation-demo") deathAnimationDemo = true;
        else if (std::string_view(argv[i]) == "--screenshot-after" && i+1<argc) {
            char* end=nullptr;
            screenshotAfter=std::strtod(argv[++i],&end);
            if(!end || *end || !std::isfinite(screenshotAfter) || screenshotAfter<0) return 1;
        }
        else if (std::string_view(argv[i]) == "--spectate" && i + 1 < argc) {
            const std::string_view slot(argv[++i]);
            if (slot.size() != 1 || slot[0] < '1' || slot[0] > '4') return 1;
            spectatorDemo = slot[0] - '1';
        }
        else if (std::string_view(argv[i]) == "--player" && i + 1 < argc) {
            const std::string_view player(argv[++i]);
            if (player != "0" && player != "1") return 1;
            localPlayer = player == "0" ? 0 : 1;
        }
    }
    GameViewState mock;
    mock.map = LoadOfflineArena("maps/arena.txt");
    if (!mock.map) {
        TraceLog(LOG_ERROR, "Cannot load maps/arena.txt");
        return 1;
    }

    InitWindow(960, 720, "Bomberman - Offline Game Preview");
    SetTargetFPS(60);
    UiAssets assets;
    GameView game(assets.font8, assets.characterSprites);
    if (!assets.Load() || !game.Load()) {
        game.Unload(); assets.Unload(); CloseWindow(); return 1;
    }
    mock.localSlot = localPlayer;
    mock.phase = Game_Start;
    // Offline-only fixtures; never inject these positions into the network ClientState.
    mock.players[0] = {true, 0, XY{3, 4}};
    mock.players[1] = {true, 1, XY{15, 6}};
    if (effectsDemo) {
        mock.players[localPlayer].position=XY{9,9};
        // Explicit mock affected cells, not a Client/GUI blast-range algorithm.
        for (int x=6;x<=13;++x) for(int y=5;y<=9;++y) (*mock.map)[x][y]=road;
        (*mock.map)[10][7]=weakwall;
    }
    if (collisionDemo) {
        mock.players[localPlayer].position=XY{7,6};
        mock.players[1-localPlayer].position=XY{8,6};
        for(int x=7;x<=9;++x) (*mock.map)[x][6]=road;
    }
    if (edgeDemo) mock.players[localPlayer].position = XY{0, 0};
    mock.players[localPlayer].dizzy = dizzyDemo;
    std::vector<XY> mockBombs;
    if (bombDemo) {
        const XY p = *mock.players[localPlayer].position;
        mockBombs.push_back({p.x == mapLength - 1 ? p.x - 1 : p.x + 1, p.y});
    }
    if (minimapDemo) {
        mock.players[2] = {true, 2, XY{8,8}};
        mock.players[3] = {true, 3, XY{12,10}};
        mock.players[0].isInvisible = invisibleDemo;
        const XY local = *mock.players[localPlayer].position;
        mockBombs.push_back({local.x+1,local.y});
        mockBombs.push_back({local.x+2,local.y+1});
        mockBombs.push_back({1,18}); // offscreen bomb must not appear on minimap
        for (auto b : mockBombs) (*mock.map)[b.x][b.y]=road;
    }
    if (deadDemo) {
        mock.players[2] = {true, 2, XY{8, 8}};
        mock.players[3] = {true, 3, XY{12, 10}};
        mock.players[localPlayer].occupied = false;
        mock.players[localPlayer].position.reset();
        mock.players[localPlayer].dead = true;
    }
    mock.bombs = mockBombs; game.SetState(mock);
    if (spectatorDemo >= 0) SetGameViewSpectator(game, spectatorDemo);
    const double demoStart = GetTime();
    int previousStep = 0;
    int frames = 0;
    int effectCycle = -1;
    bool mockExplosionSent = false;
    int deathCycle = -1;
    bool mockDeathSent = false;
    std::uint64_t nextEffectId = 1;
    while (!WindowShouldClose()) {
        if(deathAnimationDemo) {
            const double elapsed=GetTime()-demoStart;
            const int cycle=static_cast<int>(elapsed/2.0);
            if(cycle!=deathCycle) {
                deathCycle=cycle; mockDeathSent=false;
                mock.players[localPlayer].occupied=true; mock.players[localPlayer].dead=false;
                mock.players[localPlayer].position=XY{3,4};
                game.SetState(mock);
            }
            if(!mockDeathSent && elapsed-cycle*2.0>=0.7) {
                mock.players[localPlayer].dead=true; mock.players[localPlayer].occupied=false;
                mock.players[localPlayer].position.reset();
                mockDeathSent=true;
            }
        }
        if (effectsDemo || collisionDemo) {
            const double elapsed=GetTime()-demoStart;
            const int cycle=static_cast<int>(elapsed/2.0);
            if (cycle!=effectCycle) {
                effectCycle=cycle; mockExplosionSent=false;
                if (effectsDemo) (*mock.map)[10][7]=weakwall;
                if (collisionDemo) mock.players[1-localPlayer].position=XY{8,6};
                mock.effectEvents.clear();
            }
            if (!mockExplosionSent && elapsed-cycle*2.0>=0.7) {
                constexpr XY affected[]={{8,7},{8,5},{8,6},{8,8},{8,9},{6,7},{7,7},{9,7},{10,7},
                                         {12,7},{12,8},{13,8}};
                if (effectsDemo) for (const auto p:affected)
                    mock.effectEvents.push_back({nextEffectId++,GUI_EFFECT_EXPLOSION_TILE,p.x,p.y,-1,-1,GUI_NO_DIRECTION});
                if (effectsDemo) {
                    mock.effectEvents.push_back({nextEffectId++,GUI_EFFECT_CRATE_BREAK,10,7,-1,-1,GUI_NO_DIRECTION});
                    (*mock.map)[10][7]=road;
                }
                if (collisionDemo) {
                    mock.effectEvents.push_back({nextEffectId++,GUI_EFFECT_COLLISION_SPARK,8,6,localPlayer,1-localPlayer,right});
                    mock.players[1-localPlayer].position=XY{9,6};
                }
                mockExplosionSent=true;
            }
        }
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
        const auto move = game.Update();
        if (move && !walkDemo && !dizzyDemo) {
            XY next = *mock.players[localPlayer].position;
            switch (*move) {
                case up: --next.y; break; case down: ++next.y; break;
                case left: --next.x; break; case right: ++next.x; break;
            }
            const bool blockedByBomb = std::any_of(mockBombs.begin(), mockBombs.end(),
                [next](XY b) { return next.x == b.x && next.y == b.y; });
            if (next.x >= 0 && next.y >= 0 && next.x < mapLength && next.y < mapLength &&
                (*mock.map)[next.x][next.y] == road && !blockedByBomb) {
                mock.players[localPlayer].position = next;
                game.SetState(mock);
            }
        }
        if (IsKeyPressed(KEY_SPACE) && mock.players[localPlayer].occupied && !dizzyDemo && mockBombs.size() < maxbomb) {
            const XY position = *mock.players[localPlayer].position;
            const bool exists = std::any_of(mockBombs.begin(), mockBombs.end(),
                [position](XY b) { return b.x == position.x && b.y == position.y; });
            if (!exists) mockBombs.push_back(position);
        }
        mock.bombs = mockBombs; game.SetState(mock);
        BeginDrawing(); ClearBackground(UIColors::Background);
        game.Draw(deathAnimationDemo ? "MOCK DEATH ANIMATION - REPEATS EVERY 2S" :
                  invisibleDemo ? "MOCK - CORAL INVISIBLE (SELF VISIBLE) - M: MAP" :
                  minimapDemo ? "MOCK - GLOBAL PLAYERS / BOMBS IN CAMERA VIEW - M: MAP" :
                  collisionDemo ? "MOCK CONTACT SPARK - REPEATS EVERY 2S" :
                  effectsDemo ? "MOCK FX DEMO - CONFIRMED CELLS ONLY - REPEATS EVERY 2S" :
                  deadDemo ? "MOCK - SPECTATE: CLICK / 1-4 - M: MAP" :
                  walkDemo ? "OFFLINE WALK DEMO - MOCK SERVER POSITIONS" :
                  "MOCK - WASD / ARROWS: MOVE - SPACE: BOMB - M: MAP");
        EndDrawing();
        const double captureAt=screenshotAfter>=0 ? screenshotAfter : deathAnimationDemo?0.85:collisionDemo?0.75:effectsDemo?0.85:0;
        if (screenshotPath && ++frames>=3 && GetTime()-demoStart>=captureAt) {
            TakeScreenshot(screenshotPath); break;
        }
    }
    game.Unload(); assets.Unload(); CloseWindow();
    return 0;
}
