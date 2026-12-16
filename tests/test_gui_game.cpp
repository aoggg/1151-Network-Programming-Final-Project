// Pure GUI tests: mock input/time and typed snapshots only.
// C declarations are shared with the owner; no parser, sockets or C implementation is called.
#include "game_view.hpp"
#include <array>
#include <cassert>
#include <cstring>
#include <iostream>
#include <type_traits>

static_assert(std::is_same_v<decltype(GuiSnapshot{}.phase), State>);
static_assert(std::is_same_v<std::remove_reference_t<decltype(GuiSnapshot{}.map[0][0])>, TileType>);
static_assert(std::extent_v<decltype(GuiSnapshot{}.players)> == ROOM_MAX_PLAYERS);
static_assert(std::extent_v<decltype(GuiSnapshot{}.map)> == mapLength);
static_assert(std::extent_v<decltype(GuiSnapshot{}.bombs)> == maxbomb);
static_assert(GUI_INTENT_CREATE_ROOM == 1 && GUI_INTENT_MOVE_INPUT == 7 && GUI_INTENT_DISMISS_ERROR == 11);

namespace {
std::array<bool, 512> pressedKeys{};
std::array<bool, 512> heldKeys{};
double testTime = 1.0;
bool TestKeyDown(int key) { return heldKeys[key]; }
bool TestKeyPressed(int key) { return pressedKeys[key]; }
double TestVisualTime() { return testTime; }
Vector2 testMouse{};
bool mouseDown=false, mousePressed=false, mouseReleased=false;
Vector2 TestMousePosition() { return testMouse; }
bool TestMouseDown(int) { return mouseDown; }
bool TestMousePressed(int) { return mousePressed; }
bool TestMouseReleased(int) { return mouseReleased; }
}
#define IsKeyDown TestKeyDown
#define IsKeyPressed TestKeyPressed
#define GetTime TestVisualTime
#define GetMousePosition TestMousePosition
#define IsMouseButtonDown TestMouseDown
#define IsMouseButtonPressed TestMousePressed
#define IsMouseButtonReleased TestMouseReleased
#include "../client/ui/src/button.cpp"
#include "../client/ui/src/game_view.cpp"
#include "../client/ui/src/character_selection.cpp"
#include "../client/ui/src/game_results.cpp"
#include "../client/ui/src/gui_frontend.cpp"
#include "../client/ui/gui_main.cpp"
#undef GetTime
#undef IsKeyPressed
#undef IsKeyDown
#undef GetMousePosition
#undef IsMouseButtonDown
#undef IsMouseButtonPressed
#undef IsMouseButtonReleased

namespace {
struct FakeHost {
    std::vector<GuiSnapshot> queue;
    std::vector<GuiIntent> intents;
    std::size_t read = 0;
    int ending = GUI_NEXT_IDLE;
    static int Next(void* ptr, GuiSnapshot* out) {
        auto& host = *static_cast<FakeHost*>(ptr);
        if (host.read == host.queue.size()) return host.ending;
        *out = host.queue[host.read++]; return GUI_NEXT_SNAPSHOT;
    }
    static void Intent(void* ptr, const GuiIntent* intent) { static_cast<FakeHost*>(ptr)->intents.push_back(*intent); }
    GuiHost Interface() { return {GUI_ABI_VERSION, this, Next, Intent}; }
};
GuiSnapshot Snapshot(uint64_t seq, int x = 3, int y = 4) {
    GuiSnapshot s{}; s.sequence = seq; s.stage_id = 1; s.screen = GUI_GAME; s.phase = Game_Start;
    s.room_id = 7; s.local_slot = 0; s.map_valid = 1;
    for (auto& p : s.players) p.character_id = -1;
    s.players[0].present = 1; s.players[0].character_id = 0;
    s.players[0].position_known = 1; s.players[0].x = x; s.players[0].y = y;
    s.players[1].present = 1; s.players[1].character_id = 1;
    s.players[1].position_known = 1; s.players[1].x = 15; s.players[1].y = 6; s.players[1].can_spectate = 1;
    return s;
}
}
int main() {
    Font font{};
    std::array<CharacterSprite, ROOM_CHARACTER_COUNT> sprites{};
    GameView game(font, sprites);
    GameViewState mock;
    mock.phase = Game_Start_Countdown; mock.localSlot = 0;
    assert(!mock.players[0].position);
    mock.players[0] = {true, 0, XY{3,4}};
    mock.players[1] = {true, 1, XY{15,6}};
    game.SetState(mock); pressedKeys[KEY_UP] = true;
    assert(!game.Update());
    mock.phase = Game_Start; game.SetState(mock);
    const std::array<int, 8> keys = {{KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_W, KEY_S, KEY_A, KEY_D}};
    const std::array<direction, 4> moves = {{up, down, left, right}};
    for (std::size_t i = 0; i < keys.size(); ++i) {
        testTime += 0.181;
        pressedKeys.fill(false); pressedKeys[keys[i]] = true;
        assert(game.Update() == moves[i % moves.size()]);
        assert(mock.players[0].position->x == 3 && game.GetState().players[0].position->x == 3);
        pressedKeys.fill(false); assert(!game.Update());
    }
    // Hold W: repeat by elapsed time, unaffected by per-frame server snapshots.
    testTime = 10; heldKeys[KEY_W] = true; pressedKeys[KEY_W] = true;
    assert(game.Update() == up);
    pressedKeys.fill(false);
    testTime = 10.179; assert(!game.Update());
    testTime = 10.181; assert(game.Update() == up);
    game.SetState(mock);
    testTime = 10.20; assert(!game.Update());
    testTime = 10.362; assert(game.Update() == up);
    testTime = 100; assert(game.Update() == up); assert(!game.Update()); // no catch-up burst
    // A freshly pressed D overrides held W, but cannot bypass the shared interval.
    heldKeys[KEY_D] = true; pressedKeys[KEY_D] = true;
    testTime = 100.05; assert(!game.Update());
    pressedKeys.fill(false);
    testTime = 100.181; assert(game.Update() == right);
    pressedKeys.fill(false); heldKeys[KEY_D] = false;
    assert(!game.Update());
    testTime = 100.362; assert(game.Update() == up);
    heldKeys.fill(false); assert(!game.Update());
    // A release and quick re-press is also limited; no tap-to-accelerate loophole.
    testTime = 100.40; pressedKeys[KEY_W] = true; assert(!game.Update());
    pressedKeys.fill(false); assert(!game.Update());
    // Arrow + WASD aliases still yield only one command per repeat interval.
    heldKeys[KEY_UP] = heldKeys[KEY_W] = true;
    pressedKeys[KEY_UP] = pressedKeys[KEY_W] = true;
    testTime = 100.543;
    assert(game.Update() == up);
    pressedKeys.fill(false); testTime = 100.55; assert(!game.Update());
    heldKeys.fill(false); assert(!game.Update());
    assert(mock.players[0].position->x == 3 && game.GetState().players[0].position->x == 3);
    pressedKeys.fill(false); heldKeys.fill(false);
    testTime = 150;
    mock.players[0].position = XY{4,4}; game.SetState(mock);
    assert(game.GetRenderedPosition(0)->x == 3 && mock.players[0].position->x == 4);
    testTime = 150.09; assert(std::abs(game.GetRenderedPosition(0)->x - 3.5f) < 0.001f);
    game.SetState(mock); assert(std::abs(game.GetRenderedPosition(0)->x - 3.5f) < 0.001f);
    mock.players[0].position = XY{4,5}; game.SetState(mock);
    assert(game.GetRenderedPosition(0)->y == 4);
    testTime = 150.27;
    assert(game.GetRenderedPosition(0)->x == 4 && std::abs(game.GetRenderedPosition(0)->y - 4.5f) < 0.001f);
    testTime = 150.4; assert(game.GetRenderedPosition(0)->y == 5);
    mock.phase = Game_End; game.SetState(mock); pressedKeys[KEY_UP] = true;
    assert(!game.Update()); pressedKeys.fill(false);
    static_assert(GameView::WORLD_TILE_SIZE == 64);
    static_assert(GameView::MOVE_ANIMATION_DURATION == 0.18);
    // Camera follows at the edges too; the renderer supplies lawn outside the arena.
    const auto viewport = GameView::VIEWPORT;
    const auto cameraNear = GameView::CalculateCamera({0, 0}, {1280, 1280}, viewport);
    assert(cameraNear.target.x == 0 && cameraNear.target.y == 0);
    const auto cameraFar = GameView::CalculateCamera({1280, 1280}, {1280, 1280}, viewport);
    assert(cameraFar.target.x == 1280 && cameraFar.target.y == 1280);
    const auto cameraSmall = GameView::CalculateCamera({0, 0}, {320, 160}, viewport);
    assert(cameraSmall.target.x == 0 && cameraSmall.target.y == 0);
    assert(cameraNear.offset.x == viewport.x + viewport.width / 2);
    assert(cameraNear.offset.y == viewport.y + viewport.height / 2);
    const auto miniWide = GameView::FitMinimap({20, 10}, {0, 0, 132, 132});
    assert(miniWide.width == 120 && miniWide.height == 60 && miniWide.y == 36);

    // Global player markers, camera-limited bombs, and authoritative invisibility.
    GameView minimapView(font,sprites);
    GameViewState miniState;
    miniState.phase=Game_Start; miniState.localSlot=0;
    for (int p=0;p<ROOM_MAX_PLAYERS;++p) miniState.players[p]={true,p,XY{p==0?10:p,10}};
    miniState.bombs={{10,10},{15,10},{16,10},{0,0},{-1,10}};
    minimapView.SetState(miniState);
    for (int p=0;p<ROOM_MAX_PLAYERS;++p) assert(minimapView.GetMinimapPlayerPosition(p));
    assert(minimapView.GetMinimapBombPositions().size()==2); // includes partially visible tile
    miniState.players[1].isInvisible=true; miniState.players[0].isInvisible=true;
    minimapView.SetState(miniState);
    assert(!minimapView.GetMinimapPlayerPosition(1) && !minimapView.IsPlayerVisible(1));
    assert(minimapView.GetMinimapPlayerPosition(0) && minimapView.IsPlayerVisible(0));
    assert(minimapView.GetPlayerOpacity(0)==128 && minimapView.GetPlayerOpacity(1)==0);
    GameView invisibleObserver(font,sprites);
    auto observedInvisible=miniState; observedInvisible.localSlot=1;
    invisibleObserver.SetState(observedInvisible);
    assert(invisibleObserver.GetPlayerOpacity(0)==0 && !invisibleObserver.GetMinimapPlayerPosition(0));
    observedInvisible.players[0].isInvisible=false;
    invisibleObserver.SetState(observedInvisible);
    assert(invisibleObserver.GetPlayerOpacity(0)==255 && invisibleObserver.GetMinimapPlayerPosition(0));
    assert(minimapView.GetPlayerOpacity(-1)==0 && minimapView.GetPlayerOpacity(ROOM_MAX_PLAYERS)==0);
    miniState.players[1].isInvisible=false; miniState.players[2].dead=true;
    miniState.players[3].position.reset();
    minimapView.SetState(miniState);
    assert(minimapView.GetMinimapPlayerPosition(1));
    assert(!minimapView.GetMinimapPlayerPosition(2) && !minimapView.GetMinimapPlayerPosition(3));
    miniState.players[0].position=XY{0,0}; miniState.players[0].snapToPosition=true;
    minimapView.SetState(miniState);
    assert(minimapView.GetMinimapBombPositions().size()==1);
    miniState.players[0].dead=true;
    minimapView.SetState(miniState);
    miniState.players[1].isInvisible=true;
    minimapView.SetState(miniState);
    assert(!SetGameViewSpectator(minimapView,1)); // camera must not leak hidden coordinates
    auto hiddenSnapshot=Snapshot(79);
    hiddenSnapshot.players[1].is_invisible=1;
    assert(FrameFromSnapshot(hiddenSnapshot).game.players[1].isInvisible);

    GameViewState follow;
    follow.phase = Game_Start; follow.localSlot = 0;
    follow.players[0] = {true, 0, XY{10, 10}};
    follow.players[1] = {true, 1, XY{15, 15}};
    testTime = 200; game.Reset(); game.SetState(follow);
    const auto firstMarker = *game.GetMinimapPlayerPosition();
    follow.players[0].position = XY{11, 10}; game.SetState(follow);
    testTime = 200.09;
    assert(std::abs(game.GetRenderedPosition(0)->x - 10.5f) < 0.001f);
    assert(game.GetCamera().target.x == 11 * 64); // follows fractional render center, not tile 11 center
    const auto midMarker = *game.GetMinimapPlayerPosition();
    assert(std::abs(midMarker.x - firstMarker.x - game.GetMinimapMapRect().width/mapLength/2) < 0.001f);
    assert(game.GetState().players[0].position->x == 11);
    const auto mini = game.GetMinimapMapRect();
    const auto box = game.GetMinimapViewportRect();
    assert(box.x >= mini.x && box.y >= mini.y && box.x + box.width <= mini.x + mini.width + 0.001f);
    assert(std::abs(box.width - viewport.width / 1280 * mini.width) < 0.001f);
    const auto selfMarker = *game.GetMinimapPlayerPosition();
    follow.players[1].position = XY{1, 1}; game.SetState(follow);
    assert(game.GetMinimapPlayerPosition()->x == selfMarker.x); // remote positions do not affect minimap marker
    pressedKeys.fill(false); heldKeys.fill(false);
    pressedKeys[KEY_M] = pressedKeys[KEY_D] = true;
    assert(game.IsMinimapVisible()); assert(game.Update() == right); assert(!game.IsMinimapVisible());
    pressedKeys.fill(false); game.Update(); assert(!game.IsMinimapVisible());
    pressedKeys[KEY_M] = true; game.Update(); assert(game.IsMinimapVisible());
    pressedKeys.fill(false);
    // At 180ms the single step is complete, without changing authoritative coordinates.
    testTime = 200.181; assert(game.GetRenderedPosition(0)->x == 11);
    // Burst of authoritative adjacent updates: bounded visual lag, monotonic movement, no target overwrite.
    float previousVisual = game.GetRenderedPosition(0)->x;
    for (int x = 12; x <= 18; ++x) {
        follow.players[0].position = XY{x, 10}; game.SetState(follow);
        assert(game.GetRenderedPosition(0)->x + 0.001f >= previousVisual);
        previousVisual = game.GetRenderedPosition(0)->x;
    }
    testTime += GameView::MOVE_ANIMATION_DURATION * 2 + 0.001;
    assert(game.GetRenderedPosition(0)->x == 18);
    follow.players[0].position = XY{17, 10}; follow.players[0].snapToPosition = true;
    game.SetState(follow); assert(game.GetRenderedPosition(0)->x == 17); // explicit adjacent teleport
    // Two clients have different cameras, but converge to identical authoritative tiles.
    GameView otherView(font, sprites);
    follow.players[0].snapToPosition = false; game.SetState(follow);
    auto otherState = follow; otherState.localSlot = 1; otherView.SetState(otherState);
    assert(game.GetCamera().target.x != otherView.GetCamera().target.x);
    for (int p = 0; p < 2; ++p) {
        assert(game.GetState().players[p].position->x == otherView.GetState().players[p].position->x);
        assert(game.GetState().players[p].position->y == otherView.GetState().players[p].position->y);
    }
    // Ordered snapshots preserve a turn even when both updates arrive in one batch.
    FakeHost host;
    host.queue = {Snapshot(1), Snapshot(2,4,4), Snapshot(3,4,5)};
    auto api = host.Interface(); SnapshotCursor cursor;
    GameView receiver(font, sprites);
    testTime = 500;
    std::vector<bool> stages;
    assert(DrainSnapshots(api, cursor, [&](const GuiSnapshot& s, bool reset) {
        stages.push_back(reset); if (reset) receiver.Reset(); receiver.SetState(FrameFromSnapshot(s).game);
    }) == 0);
    assert(stages == std::vector<bool>({true,false,false}));
    assert(receiver.GetState().players[0].position->x == 4 && receiver.GetState().players[0].position->y == 5);
    testTime = 500.09;
    assert(std::abs(receiver.GetRenderedPosition(0)->x - 3.5f) < 0.001f && receiver.GetRenderedPosition(0)->y == 4);
    testTime = 500.27;
    assert(receiver.GetRenderedPosition(0)->x == 4 && std::abs(receiver.GetRenderedPosition(0)->y - 4.5f) < 0.001f);
    // Snapshot validation, stage boundaries, stop/error, and bounded queue draining.
    host.queue.push_back(Snapshot(4)); host.queue.back().stage_id = 2;
    assert(DrainSnapshots(api, cursor, [&](const GuiSnapshot&, bool reset) { assert(reset); }) == 0);
    host.ending = GUI_NEXT_STOP; assert(DrainSnapshots(api,cursor,[](const auto&,bool){}) == GUI_RUN_HOST_STOP);
    host.ending = GUI_NEXT_ERROR; assert(DrainSnapshots(api,cursor,[](const auto&,bool){}) == GUI_RUN_HOST_ERROR);
    host.ending = GUI_NEXT_IDLE; host.queue.push_back(Snapshot(4));
    assert(DrainSnapshots(api,cursor,[](const auto&,bool){}) == GUI_RUN_BAD_SNAPSHOT);
    auto invalid = Snapshot(1); invalid.map[2][3] = static_cast<TileType>(99); assert(!ValidSnapshot(invalid));
    invalid = Snapshot(1); invalid.players[0].x = mapLength; assert(!ValidSnapshot(invalid));
    invalid = Snapshot(1); std::memset(invalid.status,'X',sizeof invalid.status); assert(!ValidSnapshot(invalid));
    for (const State phase : {Game_End_Countdown, Game_End}) {
        auto ending=Snapshot(1); ending.phase=phase;
        assert(ValidSnapshot(ending));
        assert(FrameFromSnapshot(ending).game.phase==phase);
        assert(FrameFromSnapshot(ending).screen==GUI_GAME);
    }
    FakeHost burst;
    for (int i=0;i<300;++i) burst.queue.push_back(Snapshot(i+1));
    auto burstApi=burst.Interface(); SnapshotCursor burstCursor; int applied=0;
    assert(DrainSnapshots(burstApi,burstCursor,[&](const auto&,bool){++applied;}) == 0 && applied == 256);
    assert(DrainSnapshots(burstApi,burstCursor,[&](const auto&,bool){++applied;}) == 0 && applied == 300);

    auto live = Snapshot(10);
    live.map[5][3]=weakwall; live.map[3][5]=wall;
    live.bombs[0]={1,2,3}; live.players[1].dizzy=1;
    auto view = FrameFromSnapshot(live);
    assert(view.game.map && (*view.game.map)[5][3]==weakwall && (*view.game.map)[3][5]==wall);
    assert(view.game.players[1].dizzy && view.game.bombs.size()==1);
    live.map[5][3]=road; live.bombs[0].active=0; live.players[1].dizzy=0;
    auto updated=FrameFromSnapshot(live);
    assert(updated.game.map && (*updated.game.map)[5][3]==road && (*view.game.map)[5][3]==weakwall);
    assert(updated.game.bombs.empty() && !updated.game.players[1].dizzy);
    // Three one-shot FX types, with contact position independent of final recoil.
    auto fx = Snapshot(11,3,4);
    fx.effect_count = 3;
    fx.effects[0] = {1,GUI_EFFECT_CRATE_BREAK,5,3,-1,-1,GUI_NO_DIRECTION};
    fx.effects[1] = {2,GUI_EFFECT_EXPLOSION_TILE,5,3,-1,-1,GUI_NO_DIRECTION};
    fx.effects[2] = {3,GUI_EFFECT_COLLISION_SPARK,4,4,0,1,right};
    assert(ValidSnapshot(fx));
    GameView fxView(font,sprites);
    auto fxFrame = FrameFromSnapshot(fx);
    fxView.SetState(fxFrame.game);
    fxView.SetState(fxFrame.game); // replay must not duplicate FX
    fx.sequence++; fx.effect_count = 1;
    fx.effects[0] = {4,GUI_EFFECT_EXPLOSION_TILE,6,3,-1,-1,GUI_NO_DIRECTION};
    fxView.SetState(FrameFromSnapshot(fx).game);
    const auto pending = fxView.TakePendingEffects();
    assert(pending.size()==4 && pending[0].type==GUI_EFFECT_CRATE_BREAK &&
           pending[2].type==GUI_EFFECT_COLLISION_SPARK && pending[3].event_id==4);
    assert(pending[2].x==4 && fxView.GetState().players[0].position->x==3);
    assert(fxView.TakePendingEffects().empty());
    fxView.SetState(fxFrame.game); assert(fxView.TakePendingEffects().empty()); // drained IDs stay seen
    fx.stage_id++; fx.effects[0].event_id=1;
    fxView.SetState(FrameFromSnapshot(fx).game); assert(fxView.TakePendingEffects().size()==1);
    fxView.SetState(FrameFromSnapshot(fx).game); fxView.Reset(); assert(fxView.TakePendingEffects().empty());
    fxView.SetState(FrameFromSnapshot(fx).game); assert(fxView.TakePendingEffects().size()==1);
    auto invalidFx=fx; invalidFx.effect_count=GUI_MAX_EFFECT_EVENTS+1; assert(!ValidSnapshot(invalidFx));
    invalidFx=fx; invalidFx.effect_count=-1; assert(!ValidSnapshot(invalidFx));
    invalidFx=fx; invalidFx.effects[0].event_id=0; assert(!ValidSnapshot(invalidFx));
    invalidFx=fx; invalidFx.effects[0].type=999; assert(!ValidSnapshot(invalidFx));
    invalidFx=fx; invalidFx.effects[0].x=mapLength; assert(!ValidSnapshot(invalidFx));
    invalidFx=fx; invalidFx.effects[0].source_slot=ROOM_MAX_PLAYERS; assert(!ValidSnapshot(invalidFx));
    invalidFx=fx; invalidFx.effects[0].direction=99; assert(!ValidSnapshot(invalidFx));
    invalidFx=fx; invalidFx.screen=GUI_MENU; assert(!ValidSnapshot(invalidFx));
    invalidFx=fx; invalidFx.effect_count=2; invalidFx.effects[0].event_id=2; invalidFx.effects[1]=fx.effects[0];
    assert(!ValidSnapshot(invalidFx)); // out-of-order events cannot silently lose a lower ID
    GameView flameView(font,sprites);
    auto fireState=FrameFromSnapshot(Snapshot(30)).game;
    constexpr XY fireCells[]={{8,7},{8,5},{8,6},{8,8},{8,9},{6,7},{7,7},{9,7},{10,7},
                              {12,7},{12,8},{13,8}};
    std::uint64_t fireId=1;
    for (const auto p:fireCells) fireState.effectEvents.push_back({fireId++,GUI_EFFECT_EXPLOSION_TILE,p.x,p.y,-1,-1,GUI_NO_DIRECTION});
    fireState.effectEvents.push_back({fireId++,GUI_EFFECT_CRATE_BREAK,10,7,-1,-1,GUI_NO_DIRECTION});
    testTime=600; flameView.SetState(fireState);
    assert(flameView.GetFlameFrame({8,7})==0 && flameView.GetCrateBreakFrame({10,7})==0);
    assert(flameView.GetFlameConnections({8,7})==15);
    assert(GameView::SelectFlameShape(flameView.GetFlameConnections({8,6}))==FlameShape::Vertical);
    assert(GameView::SelectFlameShape(flameView.GetFlameConnections({7,7}))==FlameShape::Horizontal);
    assert(GameView::SelectFlameShape(flameView.GetFlameConnections({8,5}))==FlameShape::UpEnd);
    assert(GameView::SelectFlameShape(flameView.GetFlameConnections({8,9}))==FlameShape::DownEnd);
    assert(GameView::SelectFlameShape(flameView.GetFlameConnections({6,7}))==FlameShape::LeftEnd);
    assert(GameView::SelectFlameShape(flameView.GetFlameConnections({10,7}))==FlameShape::RightEnd);
    assert(flameView.GetFlameConnections({12,8})==((1u<<up)|(1u<<right)));
    assert(GameView::SelectFlameShape(flameView.GetFlameConnections({12,8}))==FlameShape::Center);
    // Original neighbour-based rendering retains junctions between adjacent crosses:
    // xxxoxxx / xooooox / xooooox / xxxoxxx / xxxoxxx
    GameView parallelView(font,sprites);
    auto parallelState=FrameFromSnapshot(Snapshot(31)).game;
    constexpr const char* parallelRows[]={"xxxoxxx","xooooox","xooooox","xxxoxxx","xxxoxxx"};
    std::uint64_t parallelId=1;
    for(int y=0;y<5;++y) for(int x=0;x<7;++x) if(parallelRows[y][x]=='o')
        parallelState.effectEvents.push_back({parallelId++,GUI_EFFECT_EXPLOSION_TILE,x+3,y+3,-1,-1,GUI_NO_DIRECTION});
    parallelView.SetState(parallelState);
    for(int y : {4,5}) for(int x : {5,7})
        assert(GameView::SelectFlameShape(parallelView.GetFlameConnections({x,y}))==FlameShape::Center);
    assert(GameView::SelectFlameShape(parallelView.GetFlameConnections({6,4}))==FlameShape::Center);
    assert(GameView::SelectFlameShape(parallelView.GetFlameConnections({6,5}))==FlameShape::Center);
    assert(GameView::SelectFlameShape((1u<<up)|(1u<<down)|(1u<<left))==FlameShape::Center);
    assert(GameView::SelectFlameShape((1u<<up)|(1u<<down)|(1u<<right))==FlameShape::Center);
    assert(!flameView.GetFlameFrame({8,4}) && !flameView.GetFlameFrame({-1,0})); // no inferred blast propagation
    (void)flameView.TakePendingEffects(); assert(flameView.GetFlameFrame({8,7})==0);
    testTime=600.11; assert(flameView.GetFlameFrame({8,7})==1 && flameView.GetCrateBreakFrame({10,7})==1);
    flameView.SetState(fireState); // replayed events do not restart visuals
    testTime=600.21; assert(flameView.GetFlameFrame({8,7})==2 && flameView.GetCrateBreakFrame({10,7})==2);
    testTime=600.31; assert(flameView.GetFlameFrame({8,7})==0 && !flameView.GetCrateBreakFrame({10,7}));
    testTime=600.61; assert(!flameView.GetFlameFrame({8,7}));
    assert((*flameView.GetState().map)[10][7]==road); // effects never change authority
    fireState.effectEvents={{fireId++,GUI_EFFECT_EXPLOSION_TILE,0,0,-1,-1,GUI_NO_DIRECTION},
                            {fireId++,GUI_EFFECT_EXPLOSION_TILE,1,0,-1,-1,GUI_NO_DIRECTION}};
    flameView.SetState(fireState);
    assert(flameView.GetFlameConnections({0,0})==(1u<<right)); // boundary never indexes outside map
    testTime+=0.1;
    fireState.effectEvents={{fireId++,GUI_EFFECT_EXPLOSION_TILE,2,0,-1,-1,GUI_NO_DIRECTION}};
    flameView.SetState(fireState);
    assert(GameView::SelectFlameShape(flameView.GetFlameConnections({1,0}))==FlameShape::Horizontal);
    testTime=601.22; assert(flameView.GetFlameConnections({2,0})==0); // older neighbour expired
    fireState.stageId++; fireState.effectEvents.clear(); flameView.SetState(fireState);
    assert(!flameView.GetFlameFrame({2,0}));
    GameView sparkView(font,sprites);
    auto sparkState=FrameFromSnapshot(Snapshot(39)).game;
    sparkState.effectEvents={{1,GUI_EFFECT_COLLISION_SPARK,4,4,0,1,right}};
    sparkState.players[0].dizzy=true;
    testTime=640; sparkView.SetState(sparkState);
    assert(sparkView.GetCollisionSparkFrame({4,4})==0 && !sparkView.GetCollisionSparkFrame({3,4}));
    assert(sparkView.GetState().players[0].position->x==3); // fixed contact, not recoil position
    assert(!sparkView.GetCollisionSparkFrame({-1,4}));
    (void)sparkView.TakePendingEffects(); assert(sparkView.GetCollisionSparkFrame({4,4})==0);
    testTime=640.11; sparkView.SetState(sparkState); assert(sparkView.GetCollisionSparkFrame({4,4})==1);
    testTime=640.21; assert(sparkView.GetCollisionSparkFrame({4,4})==2);
    testTime=640.31; sparkState.effectEvents.clear(); sparkView.SetState(sparkState);
    assert(!sparkView.GetCollisionSparkFrame({4,4}) && sparkView.GetState().players[0].dizzy);
    sparkState.effectEvents={{2,GUI_EFFECT_COLLISION_SPARK,4,4,0,1,right}};
    sparkView.SetState(sparkState); assert(sparkView.GetCollisionSparkFrame({4,4})==0);
    sparkState.stageId++; sparkState.effectEvents.clear(); sparkView.SetState(sparkState);
    assert(!sparkView.GetCollisionSparkFrame({4,4}));
    sparkState.effectEvents={{1,GUI_EFFECT_COLLISION_SPARK,4,4,0,1,right}};
    sparkView.SetState(sparkState); sparkView.Reset(); assert(!sparkView.GetCollisionSparkFrame({4,4}));
    assert(GameView::SelectFlameShape((1u<<up)|(1u<<left))==FlameShape::Center);
    assert(GameView::SelectFlameShape((1u<<down)|(1u<<right))==FlameShape::Center);
    assert(GameView::SelectFlameShape(0)==FlameShape::Center);
    GameView bombView(font,sprites);
    auto bombState=FrameFromSnapshot(Snapshot(40)).game;
    bombState.bombs={{4,4}};
    testTime=650; bombView.SetState(bombState);
    assert(bombView.GetBombAge({4,4})==0 && bombView.GetBombFrame({4,4})==0);
    assert(!bombView.GetBombAge({5,4}) && !bombView.GetBombFrame({-1,4}));
    testTime=652; bombView.SetState(bombState); // repeated snapshots preserve first seen time
    assert(bombView.GetBombAge({4,4})==2);
    assert(GameView::SelectBombFrame(*bombView.GetBombAge({4,4}),3)==1);
    assert(GameView::SelectBombFrame(0,3)==0 && GameView::SelectBombFrame(0.199,3)==0);
    assert(GameView::SelectBombFrame(0.20,3)==1 && GameView::SelectBombFrame(0.40,3)==2);
    assert(GameView::SelectBombFrame(0.60,3)==0 && GameView::SelectBombFrame(3.0,3)==0);
    assert(GameView::SelectBombFrame(3.119,3)==0 && GameView::SelectBombFrame(3.12,3)==1);
    assert(GameView::SelectBombFrame(3.24,3)==2 && GameView::SelectBombFrame(3.36,3)==0);
    assert(GameView::SelectBombFrame(4.0,3)==2 && GameView::SelectBombFrame(4.079,3)==0);
    assert(GameView::SelectBombFrame(4.159,3)==1 && GameView::SelectBombFrame(4.239,3)==2);
    for(int i=0;i<4;++i) {
        assert(GameView::SelectBombFrame(3.36+i*0.12,3)==i%3);
        assert(GameView::SelectBombFrame(4.32+i*0.08,3)==i%3);
    } // Both accelerated stages wrap 0 -> 1 -> 2 -> 0 while the body also flashes.
    assert(GameView::SelectBombFrame(6,3)>=0 && GameView::SelectBombFrame(6,3)<3);
    assert(GameView::SelectBombFrame(2,1)==0);
    assert(GameView::BombBodyTint(2.99).r==255 && GameView::BombBodyTint(3.0).r==255);
    assert(GameView::BombBodyTint(3.3).r==150 && GameView::BombBodyTint(3.5).r==255);
    int earlySwitches=0,lateSwitches=0;
    for(int i=1;i<=500;++i) {
        const double delta=i*0.001;
        if(GameView::BombBodyTint(3+delta).r!=GameView::BombBodyTint(3+delta-0.001).r) ++earlySwitches;
        if(GameView::BombBodyTint(4.5+delta).r!=GameView::BombBodyTint(4.5+delta-0.001).r) ++lateSwitches;
    }
    assert(lateSwitches>earlySwitches); // accelerates rather than resetting flash phase each frame
    testTime=656; bombView.SetState(bombState);
    assert(bombView.GetBombAge({4,4})==6 && bombView.GetState().bombs.size()==1); // never self-explodes
    assert(!bombView.GetFlameFrame({4,4}));
    bombState.bombs.clear(); bombView.SetState(bombState); assert(!bombView.GetBombAge({4,4}));
    bombState.bombs={{4,4}}; bombView.SetState(bombState); assert(bombView.GetBombAge({4,4})==0);
    testTime=658; bombState.stageId++; bombView.SetState(bombState); assert(bombView.GetBombAge({4,4})==0);
    bombView.Reset(); assert(!bombView.GetBombAge({4,4}));
    assert(DizzyFrame(0)==0 && DizzyFrame(0.13)==1 && DizzyFrame(0.25)==2 && DizzyFrame(0.37)==0);
    live.status_kind=GUI_STATUS_ERROR; std::strcpy(live.status,"MOVE REJECTED"); live.join_error=1;
    live.selection_open=1; live.selection_time_known=1; live.selection_remaining_ms=0;
    live.allowed.confirm_character=1; live.allowed.confirmable_characters=15;
    auto rejected=FrameFromSnapshot(live);
    assert(rejected.status=="MOVE REJECTED" && rejected.statusColor.r==UIColors::Error.r && rejected.joinError);
    assert(rejected.selection.selectionOpen && rejected.selection.confirmAllowed); // zero clock does not lock

    // A minimal atlas allows headless widget construction/measurement (no textures drawn).
    std::array<GlyphInfo,95> glyphs{}; std::array<Rectangle,95> recs{};
    for(int i=0;i<95;++i){glyphs[i].value=i+32;glyphs[i].advanceX=6;recs[i]={0,0,6,12};}
    Font widgetFont{}; widgetFont.baseSize=12; widgetFont.glyphCount=95;
    widgetFont.glyphs=glyphs.data(); widgetFont.recs=recs.data();
    Texture2D empty{};
    CharacterSelection selection(empty,empty,empty,widgetFont,widgetFont,widgetFont,sprites);
    auto cs=rejected.selection; cs.players[0].confirmed.reset(); selection.SetState(cs);
    selection.SetCountdownDeadline(0); assert(selection.IsCountdownExpired() && selection.CanConfirm());
    cs.confirmAllowed=false; selection.SetState(cs); assert(!selection.CanConfirm());

    UiAssets fakeAssets; fakeAssets.font=fakeAssets.font8=fakeAssets.font10=widgetFont;
    GameResults results(fakeAssets);
    auto resultsSnapshot=Snapshot(80); resultsSnapshot.screen=GUI_RESULTS; resultsSnapshot.phase=Game_End;
    resultsSnapshot.results.complete=1; resultsSnapshot.results.count=4;
    resultsSnapshot.allowed.leave_room=resultsSnapshot.allowed.back_to_room=1;
    resultsSnapshot.results.players[0]={0,3,4}; resultsSnapshot.results.players[1]={2,0,1};
    resultsSnapshot.results.players[2]={1,2,3}; resultsSnapshot.results.players[3]={3,1,2};
    for(auto& p:resultsSnapshot.players) {p.present=0;p.character_id=-1;} // room reset cannot erase round results
    assert(ValidSnapshot(resultsSnapshot));
    auto resultsFrame=FrameFromSnapshot(resultsSnapshot);
    results.SetState(resultsFrame.results);
    assert(results.GetRows().size()==4 && results.GetRows()[0].playerId==2 && results.GetRows()[0].characterId==0);
    assert(results.GetRows()[3].playerId==0 && results.GetRows()[3].rank==4 && results.GetRows()[3].isLocal);
    auto otherResults=resultsSnapshot; otherResults.local_slot=2;
    GameResults otherResultsView(fakeAssets); otherResultsView.SetState(FrameFromSnapshot(otherResults).results);
    assert(otherResultsView.GetRows()[0].isLocal && !results.GetRows()[0].isLocal);
    for(const std::array<int,4> ranks : {std::array<int,4>{1,2,3,4},{1,1,3,4},{1,2,2,4},{1,2,3,3}}) {
        for(int p=0;p<4;++p) resultsSnapshot.results.players[p]={p,p,ranks[p]};
        results.SetState(FrameFromSnapshot(resultsSnapshot).results);
        for(const auto& row:results.GetRows()) assert(row.rank==ranks[row.playerId]);
        assert(results.GetRows()[0].playerId==0); // fixed ID ordering for ties only
    }
    resultsSnapshot.results.count=2;
    resultsSnapshot.results.players[0]={3,1,2}; resultsSnapshot.results.players[1]={1,0,1};
    results.SetState(FrameFromSnapshot(resultsSnapshot).results);
    assert(results.GetRows().size()==2 && results.GetRows()[0].playerId==1);
    auto incompleteResults=resultsSnapshot; incompleteResults.results.complete=0;
    results.SetState(FrameFromSnapshot(incompleteResults).results);
    assert(results.GetRows().empty() && !results.CanLeave() && !results.CanReturn());
    resultsFrame=FrameFromSnapshot(resultsSnapshot); results.SetState(resultsFrame.results);
    mouseDown=mousePressed=true; testMouse={300,600};
    assert(results.Update()==ResultsAction::None);
    mouseDown=mousePressed=false; mouseReleased=true;
    assert(results.Update()==ResultsAction::LeaveRoom && !results.CanLeave() && !results.CanReturn());
    results.SetState(resultsFrame.results); assert(!results.CanLeave()); // unrelated snapshots do not unlock pending request
    assert(results.Update()==ResultsAction::None);
    resultsFrame.results.actionRevision++; results.SetState(resultsFrame.results);
    assert(results.CanLeave() && results.CanReturn()); // C response/rejection permits retry
    resultsFrame.results.actionPending=true; results.SetState(resultsFrame.results); assert(!results.CanReturn());
    resultsFrame.results.actionPending=false; results.SetState(resultsFrame.results);
    mouseReleased=false; testMouse={600,600}; mouseDown=mousePressed=true;
    assert(results.Update()==ResultsAction::None);
    mouseDown=mousePressed=false; mouseReleased=true;
    assert(results.Update()==ResultsAction::BackToRoom);
    mouseReleased=false; testMouse={0,0};
    GuiFrontend resultFrontend(fakeAssets);
    resultFrontend.ApplyFrame(resultsFrame,true);
    testMouse={600,600}; mouseDown=mousePressed=true; (void)resultFrontend.Update();
    mouseDown=mousePressed=false; mouseReleased=true;
    const auto returnIntents=resultFrontend.Update();
    assert(std::count_if(returnIntents.begin(),returnIntents.end(),[](const GuiIntent& i){return i.type==GUI_INTENT_BACK_TO_ROOM;})==1);
    assert(resultFrontend.GetScreen()==GUI_RESULTS); // no local RETURN success fabrication
    mouseReleased=false; testMouse={0,0};
    auto returned=resultsFrame; returned.screen=GUI_LOBBY; returned.game.phase=Wait_For_Join;
    returned.lobby.roomId="7"; resultFrontend.ApplyFrame(returned);
    assert(resultFrontend.GetScreen()==GUI_LOBBY);
    // A rematch can reuse the same room, stage, and action revision.
    resultFrontend.ApplyFrame(resultsFrame);
    testMouse={600,600}; mouseDown=mousePressed=true; (void)resultFrontend.Update();
    mouseDown=mousePressed=false; mouseReleased=true;
    const auto rematchReturnIntents=resultFrontend.Update();
    assert(std::count_if(rematchReturnIntents.begin(),rematchReturnIntents.end(),[](const GuiIntent& i){return i.type==GUI_INTENT_BACK_TO_ROOM;})==1);
    mouseReleased=false; testMouse={0,0};
    auto invalidResults=resultsSnapshot; invalidResults.results.count=ROOM_MAX_PLAYERS+1; assert(!ValidSnapshot(invalidResults));
    invalidResults=resultsSnapshot; invalidResults.results.players[1].player_id=invalidResults.results.players[0].player_id;
    assert(!ValidSnapshot(invalidResults));
    invalidResults=resultsSnapshot; invalidResults.results.players[0].rank=0; assert(!ValidSnapshot(invalidResults));
    static_assert(GUI_INTENT_BACK_TO_ROOM==12 && GUI_RESULTS==5 && GUI_GAME==3 && GUI_REVEAL==4);
    GuiFrontend estimatedTimer(fakeAssets);
    auto selecting=Snapshot(60); selecting.screen=GUI_SELECTION; selecting.phase=Select_Character;
    selecting.selection_open=1; selecting.allowed.confirm_character=1;
    selecting.allowed.confirmable_characters=(1u<<ROOM_CHARACTER_COUNT)-1;
    selecting.players[0].character_id=-1;
    testTime=700;
    estimatedTimer.ApplyFrame(FrameFromSnapshot(selecting),true);
    assert(estimatedTimer.GetSelectionSecondsRemaining()==10);
    testTime=703.25; selecting.players[1].character_id=2; selecting.sequence++;
    selecting.selection_time_known=1; selecting.selection_remaining_ms=10000;
    estimatedTimer.ApplyFrame(FrameFromSnapshot(selecting));
    assert(estimatedTimer.GetSelectionSecondsRemaining()==7); // choice/clock snapshot cannot reset estimate
    testTime=705.5; selecting.players[0].character_id=0; selecting.sequence++;
    estimatedTimer.ApplyFrame(FrameFromSnapshot(selecting));
    assert(estimatedTimer.GetSelectionSecondsRemaining()==5); // own confirmation does not reset
    selecting.players[0].character_id=-1; selecting.allowed.confirm_character=0;
    estimatedTimer.ApplyFrame(FrameFromSnapshot(selecting));
    assert(estimatedTimer.GetSelectionSecondsRemaining()==5); // cancellation/permission update does not reset
    testTime=711;
    assert(estimatedTimer.GetSelectionSecondsRemaining()==0 && estimatedTimer.GetScreen()==GUI_SELECTION);
    selecting.phase=Select_Character_Countdown; selecting.screen=GUI_REVEAL;
    selecting.selection_time_known=0;
    estimatedTimer.ApplyFrame(FrameFromSnapshot(selecting));
    assert(!estimatedTimer.GetSelectionSecondsRemaining());
    selecting.phase=Select_Character; selecting.screen=GUI_SELECTION;
    estimatedTimer.ApplyFrame(FrameFromSnapshot(selecting));
    assert(estimatedTimer.GetSelectionSecondsRemaining()==10); // re-entering a selection phase starts anew
    testTime=714; selecting.stage_id++;
    estimatedTimer.ApplyFrame(FrameFromSnapshot(selecting));
    assert(estimatedTimer.GetSelectionSecondsRemaining()==10); // a new round has its own estimate
    CharacterReveal reveal(widgetFont,widgetFont,widgetFont,sprites);
    CharacterSelectionState revealState;
    for (int count=2;count<=ROOM_MAX_PLAYERS;++count) for(int local=0;local<count;++local) {
        revealState={}; revealState.localSlot=local;
        for(int p=0;p<count;++p) revealState.players[p]={true,static_cast<CharacterId>(p)};
        reveal.SetState(revealState);
        assert(reveal.GetLocalCharacter()==static_cast<CharacterId>(local));
        const auto others=reveal.GetOtherSlots();
        assert(others.size()==static_cast<std::size_t>(count-1));
        assert(std::find(others.begin(),others.end(),local)==others.end());
    }
    // Sparse room IDs and incomplete confirmation must not manufacture players/roles.
    revealState={}; revealState.localSlot=3;
    revealState.players[0]={true,CharacterId::Coral};
    revealState.players[2]={true,std::nullopt}; revealState.players[3]={true,CharacterId::Mist};
    reveal.SetState(revealState);
    assert(reveal.GetLocalCharacter()==CharacterId::Mist && reveal.GetOtherSlots()==std::vector<int>({0,2}));
    revealState.players[3].confirmed.reset(); reveal.SetState(revealState); assert(!reveal.GetLocalCharacter());
    revealState.localSlot=-1; reveal.SetState(revealState);
    assert(!reveal.GetLocalCharacter() && reveal.GetOtherSlots().empty());
    assert(std::strcmp(CharacterReveal::CharacterName(static_cast<CharacterId>(99)),"AWAITING DATA")==0);
    GuiFrontend revealFrontend(fakeAssets);
    auto revealSnapshot=Snapshot(50); revealSnapshot.screen=GUI_REVEAL;
    revealSnapshot.phase=Select_Character_Countdown;
    revealSnapshot.allowed.confirm_character=revealSnapshot.allowed.preview_character=1;
    revealSnapshot.allowed.move=revealSnapshot.allowed.put_bomb=1; // ignored on a display-only screen
    assert(ValidSnapshot(revealSnapshot));
    revealFrontend.ApplyFrame(FrameFromSnapshot(revealSnapshot),true);
    pressedKeys.fill(false); heldKeys.fill(false);
    pressedKeys[KEY_ENTER]=pressedKeys[KEY_SPACE]=pressedKeys[KEY_W]=true;
    auto revealInput=revealFrontend.Update();
    assert(revealInput.size()==1 && revealInput[0].type==GUI_INTENT_MOVE_INPUT && revealInput[0].held_directions==0);
    assert(revealFrontend.GetScreen()==GUI_REVEAL);
    testTime+=10000; // no local countdown can advance a reveal
    assert(revealFrontend.Update().size()==1 && revealFrontend.GetScreen()==GUI_REVEAL);
    revealSnapshot.phase=Game_Start_Countdown;
    revealFrontend.ApplyFrame(FrameFromSnapshot(revealSnapshot));
    assert(revealFrontend.GetScreen()==GUI_REVEAL);
    revealSnapshot.phase=Game_Start; revealSnapshot.screen=GUI_GAME;
    revealFrontend.ApplyFrame(FrameFromSnapshot(revealSnapshot));
    assert(revealFrontend.GetScreen()==GUI_GAME);
    assert(revealFrontend.Update().size()==2); // raw W + Space available immediately, no transition wait
    pressedKeys.fill(false); heldKeys.fill(false);
    GuiFrontend authoritative(fakeAssets);
    auto menuSnapshot=Snapshot(1); menuSnapshot.screen=GUI_MENU; menuSnapshot.phase=Wait_For_Join;
    menuSnapshot.room_id=-1; menuSnapshot.local_slot=-1;
    menuSnapshot.allowed.create_room=1; menuSnapshot.allowed.join_room=1;
    assert(ValidSnapshot(menuSnapshot));
    authoritative.ApplyFrame(FrameFromSnapshot(menuSnapshot),true);
    testMouse={200,410}; mouseDown=mousePressed=true;
    (void)authoritative.Update();
    mouseDown=mousePressed=false; mouseReleased=true;
    const auto create=authoritative.Update();
    assert(std::count_if(create.begin(),create.end(),[](const GuiIntent& i){return i.type==GUI_INTENT_CREATE_ROOM;})==1);
    assert(authoritative.GetScreen()==GUI_MENU); // intent alone never changes screen
    mouseReleased=false; testMouse={0,0};
    auto lobbySnapshot=menuSnapshot; lobbySnapshot.screen=GUI_LOBBY; lobbySnapshot.room_id=4321;
    lobbySnapshot.local_slot=0; lobbySnapshot.allowed.create_room=0;
    lobbySnapshot.allowed.ready=1;
    std::strcpy(lobbySnapshot.players[0].name,"ALICE"); std::strcpy(lobbySnapshot.players[1].name,"BOB");
    const auto lobbyFrame=FrameFromSnapshot(lobbySnapshot);
    assert(lobbyFrame.lobby.roomId=="4321" && lobbyFrame.lobby.players[0].name=="ALICE" &&
           lobbyFrame.lobby.players[1].name=="BOB" && lobbyFrame.lobby.players[1].occupied);
    authoritative.ApplyFrame(lobbyFrame);
    assert(authoritative.GetScreen()==GUI_LOBBY);
    const auto clickReadyButton = [&](int intentType) {
        testMouse={350,606}; mouseDown=mousePressed=true;
        (void)authoritative.Update();
        mouseDown=mousePressed=false; mouseReleased=true;
        const auto actions=authoritative.Update();
        mouseReleased=false; testMouse={0,0};
        assert(std::count_if(actions.begin(),actions.end(),[&](const GuiIntent& intent){
            return intent.type==intentType;
        })==1);
    };
    clickReadyButton(GUI_INTENT_READY);
    lobbySnapshot.players[0].ready=1;
    authoritative.ApplyFrame(FrameFromSnapshot(lobbySnapshot));
    clickReadyButton(GUI_INTENT_UNREADY);
    assert(authoritative.GetScreen()==GUI_LOBBY);
    lobbySnapshot.players[0].ready=0;
    authoritative.ApplyFrame(FrameFromSnapshot(lobbySnapshot));
    clickReadyButton(GUI_INTENT_READY);
    GuiFrontend frontend(fakeAssets);
    pressedKeys.fill(false);heldKeys.fill(false);
    frontend.ApplyFrame(updated,true);
    pressedKeys[KEY_W]=true;heldKeys[KEY_W]=true;pressedKeys[KEY_SPACE]=true;
    auto intents=frontend.Update();
    assert(intents.size()==2 && intents[0].type==GUI_INTENT_MOVE_INPUT && intents[1].type==GUI_INTENT_PUT_BOMB);
    assert(intents[0].direction==up && intents[0].held_directions==1 && intents[0].pressed_directions==1);
    // C permissions are false here: raw game input still goes to C, never a GUI send decision.
    pressedKeys.fill(false); testTime+=0.001;
    auto held=frontend.Update(); assert(held.size()==1 && held[0].held_directions==1 && held[0].pressed_directions==0);
    heldKeys.fill(false); auto release=frontend.Update(); assert(release[0].released_directions==1 && release[0].held_directions==0);
    for(const auto& intent:intents) api.on_intent(api.context,&intent);
    assert(host.intents.size()==2 && host.intents[1].type==GUI_INTENT_PUT_BOMB);

    auto errorSnapshot=Snapshot(20);
    errorSnapshot.error.active=1; errorSnapshot.error.error_id=12;
    errorSnapshot.error.severity=GUI_ERROR_FAILURE; errorSnapshot.error.blocking=1;
    std::strcpy(errorSnapshot.error.title,"JOIN FAILED");
    std::strcpy(errorSnapshot.error.message,"Room is full. Choose another room.");
    assert(ValidSnapshot(errorSnapshot));
    auto errorFrame=FrameFromSnapshot(errorSnapshot);
    frontend.ApplyFrame(errorFrame);
    assert(frontend.IsErrorPopupVisible());
    heldKeys[KEY_W]=true; pressedKeys[KEY_SPACE]=true;
    auto blocked=frontend.Update();
    assert(blocked.size()==1 && blocked[0].type==GUI_INTENT_MOVE_INPUT &&
           blocked[0].held_directions==0 && blocked[0].direction==GUI_NO_DIRECTION);
    // Snapshots keep updating behind a blocking popup, including positions.
    errorFrame.game.players[0].position=XY{4,4}; frontend.ApplyFrame(errorFrame);
    pressedKeys.fill(false); pressedKeys[KEY_ENTER]=true;
    auto dismissed=frontend.Update();
    assert(dismissed.size()==2 && dismissed[0].type==GUI_INTENT_DISMISS_ERROR &&
           dismissed[0].error_id==12 && dismissed[1].held_directions==0);
    assert(!frontend.IsErrorPopupVisible());
    frontend.ApplyFrame(errorFrame); assert(!frontend.IsErrorPopupVisible()); // C hasn't cleared it yet
    errorFrame.game.stageId++; frontend.ApplyFrame(errorFrame,true);
    assert(!frontend.IsErrorPopupVisible()); // IDs are global to this gui_run
    pressedKeys.fill(false); heldKeys.fill(false);
    errorFrame.error.error_id=13; errorFrame.error.blocking=0; frontend.ApplyFrame(errorFrame);
    assert(frontend.IsErrorPopupVisible());
    heldKeys[KEY_W]=true; pressedKeys[KEY_SPACE]=true;
    auto nonblocking=frontend.Update();
    assert(nonblocking.size()==2 && nonblocking[0].held_directions==1 && nonblocking[1].type==GUI_INTENT_PUT_BOMB);
    errorFrame.error.active=0; frontend.ApplyFrame(errorFrame); assert(!frontend.IsErrorPopupVisible());
    auto invalidError=errorSnapshot; invalidError.error.error_id=0; assert(!ValidSnapshot(invalidError));
    invalidError=errorSnapshot; invalidError.error.severity=999; assert(!ValidSnapshot(invalidError));
    invalidError=errorSnapshot; std::memset(invalidError.error.title,'X',sizeof invalidError.error.title);
    assert(!ValidSnapshot(invalidError));
    invalidError=errorSnapshot; std::memset(invalidError.error.message,'X',sizeof invalidError.error.message);
    assert(!ValidSnapshot(invalidError));
    auto measureFont=widgetFont; measureFont.texture.id=1; // Measure only: no GPU calls.
    const auto wrapped=PopupLines(measureFont,"ABC DEF\nGHI",16,40);
    assert(wrapped.size()>2);
    for(const auto& line:wrapped) assert(MeasureTextEx(measureFont,line.c_str(),16,2).x<=40);

    // Death is explicit and spectator input never changes the owner's local slot.
    GameView observer(font,sprites); GameViewState watched;
    watched.phase=Game_Start; watched.localSlot=0;
    watched.players[0]={true,0,XY{3,4}};watched.players[1]={true,1,XY{15,6}};
    watched.players[2]={true,2,XY{8,8}};
    testTime=1000;observer.SetState(watched);const auto deathFocus=observer.GetCamera().target;
    watched.players[0].occupied=false;watched.players[0].position.reset();watched.players[0].dead=true;
    observer.SetState(watched);
    assert(LocalPlayerDead(watched) && SpectatedSlot(&observer,watched)==-1);
    GameView coralSpectator(font,sprites);
    auto hiddenCoral = watched;
    hiddenCoral.players[1].characterId = static_cast<int>(CharacterId::Coral);
    hiddenCoral.players[1].isInvisible = true;
    coralSpectator.SetState(hiddenCoral);
    assert(coralSpectator.GetPlayerOpacity(1) == 0);
    assert(SetGameViewSpectator(coralSpectator, 1) && coralSpectator.GetPlayerOpacity(1) == 128);
    assert(!coralSpectator.GetMinimapPlayerPosition(1));
    assert(SetGameViewSpectator(coralSpectator, 2) && coralSpectator.GetPlayerOpacity(1) == 0);
    hiddenCoral.players[1].canSpectate = false;
    coralSpectator.SetState(hiddenCoral);
    assert(!SetGameViewSpectator(coralSpectator, 1));
    coralSpectator.Reset();
    assert(observer.GetCamera().target.x==deathFocus.x);
    assert(!SetGameViewSpectator(observer,0) && !SetGameViewSpectator(observer,3));
    pressedKeys.fill(false);heldKeys.fill(false);pressedKeys[KEY_TWO]=pressedKeys[KEY_W]=true;
    assert(!observer.Update() && SpectatedSlot(&observer,watched)==1 && observer.GetState().localSlot==0);
    assert(observer.GetCamera().target.x==15.5f*64 && !observer.GetMinimapPlayerPosition());
    watched.players[1].position=XY{14,6};observer.SetState(watched);testTime+=0.09;
    assert(std::abs(observer.GetCamera().target.x-15*64)<0.001f);
    watched.players[1].occupied=false;watched.players[1].position.reset();observer.SetState(watched);
    pressedKeys.fill(false);assert(!observer.Update() && SpectatedSlot(&observer,watched)==-1);
    watched.players[2].canSpectate=false;observer.SetState(watched);assert(!SetGameViewSpectator(observer,2));
    observer.Reset();assert(!LocalPlayerDead(observer.GetState()) && spectators.find(&observer)==spectators.end());
    GameView deathView(font,sprites);
    auto deathState=FrameFromSnapshot(Snapshot(70)).game;
    testTime=1200; deathView.SetState(deathState);
    deathState.players[0].position=XY{4,4}; deathView.SetState(deathState);
    testTime=1200.09;
    const auto lastVisual=*deathView.GetRenderedPosition(0);
    deathState.players[0].dead=true; deathState.players[0].occupied=false;
    deathState.players[0].position.reset(); deathView.SetState(deathState);
    const double diedAt=testTime;
    auto pose=*deathView.GetDeathRender(0);
    assert(std::abs(pose.position.x-lastVisual.x)<0.001f && pose.position.y==lastVisual.y);
    assert(!pose.silhouette && pose.alpha==255 && !deathView.GetRenderedPosition(0));
    assert(deathView.GetState().players[0].dead && !deathView.GetState().players[0].occupied);
    assert(!deathView.GetMinimapPlayerPosition()); // visible corpse is never an authoritative live player
    testTime=diedAt+0.03; assert(deathView.GetDeathRender(0)->alpha==0);
    testTime=diedAt+0.06; assert(deathView.GetDeathRender(0)->alpha==255);
    testTime=diedAt+0.11; deathView.SetState(deathState); // repeated death must not restart animation
    assert(deathView.GetDeathRender(0)->silhouette && deathView.GetDeathRender(0)->alpha==255);
    testTime=diedAt+0.24; assert(deathView.GetDeathRender(0)->alpha==255);
    testTime=diedAt+0.35;
    assert(deathView.GetDeathRender(0)->silhouette && deathView.GetDeathRender(0)->alpha>=127 &&
           deathView.GetDeathRender(0)->alpha<=129);
    assert(std::abs(deathView.GetDeathRender(0)->position.x-lastVisual.x)<0.001f);
    testTime=diedAt+0.451; assert(!deathView.GetDeathRender(0));
    deathView.SetState(deathState); assert(!deathView.GetDeathRender(0));
    deathState.players[1].dead=true; deathState.players[1].occupied=false; deathState.players[1].position.reset();
    deathView.SetState(deathState); assert(deathView.GetDeathRender(1));
    deathState.stageId++; deathView.SetState(deathState); assert(!deathView.GetDeathRender(1));
    GameView alreadyDead(font,sprites); alreadyDead.SetState(deathState); assert(!alreadyDead.GetDeathRender(0));
    deathView.Reset(); assert(!deathView.GetDeathRender(0) && !deathView.GetDeathRender(1));
    assert(gui_run(nullptr)==GUI_RUN_SETUP_ERROR);
    auto badApi=api;badApi.abi_version=0;assert(gui_run(&badApi)==GUI_RUN_SETUP_ERROR);
    // Local bomb quota and per-player skill both come from the host.
    auto combatSnapshot=Snapshot(900);
    assert(combatSnapshot.players[0].combat.skill_status==GUI_SKILL_UNKNOWN);
    auto& combat=combatSnapshot.players[0].combat;
    combatSnapshot.local_hud = {1, 7, maxbomb4player};
    combat.skill_status=GUI_SKILL_PORTAL_SET; combat.skill_usable=1;
    assert(ValidSnapshot(combatSnapshot));
    const auto combatFrame=FrameFromSnapshot(combatSnapshot);
    assert(combatFrame.game.localHud.bomb_available==7);
    assert(combatFrame.game.players[0].combat.skill_usable);
    auto badCombat=combatSnapshot; badCombat.local_hud.bomb_available=maxbomb4player+1;
    assert(!ValidSnapshot(badCombat));
    badCombat=combatSnapshot; badCombat.players[0].combat.skill_status=GUI_SKILL_PASSIVE;
    assert(!ValidSnapshot(badCombat));
    badCombat.players[0].combat.skill_usable=0; assert(ValidSnapshot(badCombat));

    // Adjacent arms remain straight; origin metadata always keeps a real center.
    auto sourceFire=Snapshot(901); sourceFire.effect_count=4;
    const unsigned horizontal=(1u<<left)|(1u<<right);
    sourceFire.effects[0]={1,GUI_EFFECT_EXPLOSION_TILE,8,8,-1,-1,GUI_NO_DIRECTION,{101,8,8,horizontal,1,1}};
    sourceFire.effects[1]={2,GUI_EFFECT_EXPLOSION_TILE,9,8,-1,-1,GUI_NO_DIRECTION,{101,8,8,0,0,1}};
    sourceFire.effects[2]={3,GUI_EFFECT_EXPLOSION_TILE,8,9,-1,-1,GUI_NO_DIRECTION,{102,8,9,horizontal,1,1}};
    sourceFire.effects[3]={4,GUI_EFFECT_EXPLOSION_TILE,9,9,-1,-1,GUI_NO_DIRECTION,{102,8,9,horizontal,0,1}};
    assert(ValidSnapshot(sourceFire));
    GameView sourceView(font,sprites); testTime=1000;
    sourceView.SetState(FrameFromSnapshot(sourceFire).game);
    assert(sourceView.IsFlameCenter({8,8}) && sourceView.IsFlameCenter({8,9}));
    assert(!sourceView.IsFlameCenter({9,8}));
    assert(GameView::SelectFlameShape(sourceView.GetFlameConnections({9,8}))==FlameShape::RightEnd);
    assert(GameView::SelectFlameShape(sourceView.GetFlameConnections({9,9}))==FlameShape::Horizontal);
    auto badSource=sourceFire; badSource.effects[0].explosion.complete=0; assert(!ValidSnapshot(badSource));
    badSource=sourceFire; badSource.effects[1].explosion.is_center=1; assert(!ValidSnapshot(badSource));
    auto farArm=sourceFire; farArm.effect_count=1; farArm.sequence++;
    farArm.effects[0]={5,GUI_EFFECT_EXPLOSION_TILE,10,8,-1,-1,GUI_NO_DIRECTION,{101,8,8,0,0,1}};
    assert(ValidSnapshot(farArm));
    sourceView.SetState(FrameFromSnapshot(farArm).game);
    assert(sourceView.GetFlameConnections({9,8})==horizontal);
    assert(GameView::SelectFlameShape(sourceView.GetFlameConnections({10,8}))==FlameShape::RightEnd);
    // A later crossing explosion must not extend the old horizontal arms' life.
    sourceFire.effect_count=1; sourceFire.sequence++;
    sourceFire.effects[0]={6,GUI_EFFECT_EXPLOSION_TILE,9,8,-1,-1,GUI_NO_DIRECTION,{103,9,7,(1u<<up)|(1u<<down)|(1u<<right),0,1}};
    assert(ValidSnapshot(sourceFire)); testTime=1000.3;
    sourceView.SetState(FrameFromSnapshot(sourceFire).game);
    assert(sourceView.IsFlameCenter({9,7})); // center can be deduplicated by the protocol
    assert(!sourceView.GetFlameFrame({10,7})); // shape inference does not spread the blast
    assert(sourceView.GetFlameConnections({9,8})==15);
    testTime=1000.61;
    assert(!sourceView.GetFlameFrame({8,8}) && !sourceView.IsFlameCenter({8,8}));
    assert(sourceView.GetFlameConnections({9,8})==((1u<<up)|(1u<<down)));
    testTime=1000.91; assert(!sourceView.GetFlameFrame({9,8}));
    sourceView.Reset(); assert(!sourceView.GetFlameFrame({9,8}));
    // Two crossing rows own the shared cells, so the vertical explosion only
    // reports its origin and tips. Reconnect through the already reported cells.
    auto chain = Snapshot(905);
    const unsigned vertical = (1u<<up)|(1u<<down);
    chain.effect_count = 4;
    chain.effects[0]={1,GUI_EFFECT_EXPLOSION_TILE,8,7,-1,-1,GUI_NO_DIRECTION,{201,7,7,horizontal,0,1}};
    chain.effects[1]={2,GUI_EFFECT_EXPLOSION_TILE,9,7,-1,-1,GUI_NO_DIRECTION,{201,7,7,0,0,1}};
    chain.effects[2]={3,GUI_EFFECT_EXPLOSION_TILE,8,9,-1,-1,GUI_NO_DIRECTION,{202,7,9,horizontal,0,1}};
    chain.effects[3]={4,GUI_EFFECT_EXPLOSION_TILE,9,9,-1,-1,GUI_NO_DIRECTION,{202,7,9,0,0,1}};
    assert(ValidSnapshot(chain));
    const auto firstChainFrame=FrameFromSnapshot(chain);
    GameView chainView(font,sprites);
    testTime=1050; chainView.SetState(firstChainFrame.game);
    chain.sequence++;
    chain.effect_count = 2;
    chain.effects[0]={5,GUI_EFFECT_EXPLOSION_TILE,8,6,-1,-1,GUI_NO_DIRECTION,{203,8,8,0,0,1}};
    chain.effects[1]={6,GUI_EFFECT_EXPLOSION_TILE,8,10,-1,-1,GUI_NO_DIRECTION,{203,8,8,0,0,1}};
    assert(ValidSnapshot(chain));
    const auto nextChainFrame=FrameFromSnapshot(chain);
    testTime=1050.02; chainView.SetState(nextChainFrame.game);
    assert(chainView.GetFlameConnections({8,7})==(horizontal|vertical));
    assert(chainView.GetFlameConnections({8,9})==(horizontal|vertical));
    assert(GameView::SelectFlameShape(chainView.GetFlameConnections({8,6}))==FlameShape::UpEnd);
    assert(GameView::SelectFlameShape(chainView.GetFlameConnections({8,10}))==FlameShape::DownEnd);
    assert(GameView::SelectFlameShape(chainView.GetFlameConnections({9,7}))==FlameShape::RightEnd);
    assert(!chainView.GetFlameFrame({8,5}));
    GameView separatedBlasts(font,sprites);
    testTime=1051; separatedBlasts.SetState(firstChainFrame.game);
    testTime=1051.3; separatedBlasts.SetState(nextChainFrame.game);
    assert(separatedBlasts.GetFlameConnections({8,7})==horizontal);
    // Results countdown begins on entry, not each rank/permission/action response.
    GuiFrontend resultsClock(fakeAssets);
    auto clockFrame=resultsFrame; clockFrame.screen=GUI_RESULTS;
    testTime=1100; resultsClock.ApplyFrame(clockFrame,true);
    assert(resultsClock.GetResultsSecondsRemaining()==10);
    testTime=1101.1; clockFrame.results.actionRevision++;
    resultsClock.ApplyFrame(clockFrame); assert(resultsClock.GetResultsSecondsRemaining()==9);
    testTime=1110.1; resultsClock.ApplyFrame(clockFrame);
    assert(resultsClock.GetResultsSecondsRemaining()==0 && resultsClock.GetScreen()==GUI_RESULTS);
    clockFrame.screen=GUI_LOBBY; resultsClock.ApplyFrame(clockFrame);
    testTime=1120; clockFrame.screen=GUI_RESULTS; resultsClock.ApplyFrame(clockFrame);
    assert(resultsClock.GetResultsSecondsRemaining()==10);
    testTime=1125; clockFrame.results.roundId++; resultsClock.ApplyFrame(clockFrame);
    assert(resultsClock.GetResultsSecondsRemaining()==10);
    GameResults countdownControls(fakeAssets); countdownControls.SetState(clockFrame.results);
    testTime=1136; assert(countdownControls.GetSecondsRemaining()==0 && countdownControls.CanReturn());
    // Q is a discrete intent, never a wire request or local skill-state change.
    GuiFrontend skillInput(fakeAssets);
    auto skillFrame=FrameFromSnapshot(Snapshot(950));
    skillInput.ApplyFrame(skillFrame,true);
    pressedKeys.fill(false); heldKeys.fill(false);
    pressedKeys[KEY_Q]=heldKeys[KEY_Q]=true;
    const auto countSkill=[](const std::vector<GuiIntent>& intents) {
        return std::count_if(intents.begin(),intents.end(),[](const GuiIntent& i){return i.type==GUI_INTENT_USE_SKILL;});
    };
    assert(countSkill(skillInput.Update())==1);
    pressedKeys.fill(false); assert(countSkill(skillInput.Update())==0); // held Q does not repeat
    heldKeys.fill(false); pressedKeys[KEY_Q]=true;
    assert(countSkill(skillInput.Update())==1);
    skillFrame.screen=GUI_LOBBY; skillInput.ApplyFrame(skillFrame);
    assert(countSkill(skillInput.Update())==0);
    skillFrame.screen=GUI_GAME; skillFrame.error.active=1; skillFrame.error.error_id=500;
    skillFrame.error.blocking=1; skillFrame.error.severity=GUI_ERROR_NOTICE;
    skillInput.ApplyFrame(skillFrame); assert(countSkill(skillInput.Update())==0);
    pressedKeys.fill(false); heldKeys.fill(false);
    static_assert(GUI_INTENT_USE_SKILL==13 && GUI_INTENT_PUT_BOMB==8);
    // Sidebar cosmetic cooldowns start on state transition, and never grant READY.
    GameView skillSidebar(font,sprites);
    auto sidebarState=FrameFromSnapshot(Snapshot(960)).game;
    constexpr int durations[]={15,0,20,25};
    for(int role:{0,2,3}) {
        testTime=1400+role*100;
        sidebarState.players[0].characterId=role;
        sidebarState.players[0].combat={}; sidebarState.players[0].combat.skill_status=GUI_SKILL_ACTIVE;
        skillSidebar.SetState(sidebarState);
        assert(skillSidebar.IsSkillShaded() && !skillSidebar.GetSkillCooldownSeconds());
        sidebarState.players[0].combat.skill_status=GUI_SKILL_COOLDOWN;
        skillSidebar.SetState(sidebarState); assert(skillSidebar.GetSkillCooldownSeconds()==durations[role]);
        testTime+=1.1; skillSidebar.SetState(sidebarState);
        assert(skillSidebar.GetSkillCooldownSeconds()==durations[role]-1);
        testTime+=durations[role]; assert(skillSidebar.GetSkillCooldownSeconds()==0 && skillSidebar.IsSkillShaded());
        sidebarState.players[0].combat.skill_status=GUI_SKILL_READY;
        skillSidebar.SetState(sidebarState); assert(!skillSidebar.IsSkillShaded() && !skillSidebar.GetSkillCooldownSeconds());
    }
    sidebarState.players[0].characterId=1; sidebarState.players[0].combat.skill_status=GUI_SKILL_PASSIVE;
    skillSidebar.SetState(sidebarState); assert(!skillSidebar.IsSkillShaded());
    sidebarState.players[0].combat.skill_status=GUI_SKILL_UNAVAILABLE;
    skillSidebar.SetState(sidebarState); assert(skillSidebar.IsSkillShaded() && !skillSidebar.GetSkillCooldownSeconds());
    sidebarState.players[0].characterId=0; sidebarState.players[0].combat.skill_status=GUI_SKILL_COOLDOWN;
    testTime=1900; skillSidebar.SetState(sidebarState);
    testTime=1901.3;
    pressedKeys[KEY_M]=true; skillSidebar.UpdatePresentation(); pressedKeys.fill(false);
    assert(!skillSidebar.IsMinimapVisible() && skillSidebar.GetSkillCooldownSeconds()==14);
    auto sageSnapshot=Snapshot(1000,8,8);
    sageSnapshot.players[0].character_id=2;
    sageSnapshot.players[0].chaos_affected=1;
    sageSnapshot.players[0].combat.skill_status=GUI_SKILL_PORTAL_SET;
    sageSnapshot.portal={1,0,8,8};
    assert(ValidSnapshot(sageSnapshot));
    auto sageFrame=FrameFromSnapshot(sageSnapshot);
    assert(sageFrame.game.portal.active && sageFrame.game.players[0].chaosAffected);
    GameView sageView(font,sprites); testTime=2000; sageView.SetState(sageFrame.game);
    assert(sageView.GetPortalFrame()==0 && sageView.GetSkillCooldownSeconds()==20);
    const auto portalMarker = sageView.GetMinimapPortalPosition();
    const auto playerMarker = sageView.GetMinimapPlayerPosition();
    assert(portalMarker && playerMarker && portalMarker->x==playerMarker->x && portalMarker->y==playerMarker->y);
    auto otherViewer = sageFrame.game;
    otherViewer.localSlot = 1; // An accidentally forwarded portal stays off other players' maps.
    GameView remotePortalView(font,sprites);
    remotePortalView.SetState(otherViewer);
    assert(!remotePortalView.GetMinimapPortalPosition());
    testTime=2000.13; assert(sageView.GetPortalFrame()==1);
    testTime=2000.25; assert(sageView.GetPortalFrame()==2);
    testTime=2000.37; assert(sageView.GetPortalFrame()==0);
    sageSnapshot.sequence++;
    sageView.SetState(FrameFromSnapshot(sageSnapshot).game); assert(sageView.GetPortalFrame()==0); // no restart
    sageSnapshot.portal.active=0;
    sageSnapshot.players[0].combat.skill_status=GUI_SKILL_COOLDOWN;
    sageSnapshot.players[0].x=9; sageSnapshot.players[0].snap_position=1; // even an adjacent teleport snaps
    sageSnapshot.effect_count=2;
    sageSnapshot.effects[0]={1,GUI_EFFECT_TELEPORT_DEPART,8,8,0,-1,GUI_NO_DIRECTION};
    sageSnapshot.effects[1]={2,GUI_EFFECT_TELEPORT_ARRIVE,9,8,0,-1,GUI_NO_DIRECTION};
    sageSnapshot.effects[0].skill_action_id=sageSnapshot.effects[1].skill_action_id=100;
    assert(ValidSnapshot(sageSnapshot));
    testTime=2001; sageView.SetState(FrameFromSnapshot(sageSnapshot).game);
    assert(sageView.GetSkillCooldownSeconds()==19); // transfer retains the placement deadline
    assert(!sageView.GetPortalFrame() && sageView.GetRenderedPosition(0)->x==9);
    assert(!sageView.GetMinimapPortalPosition());
    assert(sageView.GetState().players[0].position->x==9);
    assert(sageView.GetTeleportFrame(0,false)==0 && sageView.GetTeleportFrame(0,true)==2);
    testTime=2001.11; sageView.SetState(FrameFromSnapshot(sageSnapshot).game); // replay IDs do not restart FX
    assert(sageView.GetTeleportFrame(0,false)==1 && sageView.GetTeleportFrame(0,true)==1);
    testTime=2001.25; assert(sageView.GetTeleportFrame(0,false)==2 && sageView.GetTeleportFrame(0,true)==0);
    testTime=2001.31; assert(!sageView.GetTeleportFrame(0,false) && !sageView.GetTeleportFrame(0,true));
    sageView.SetState(FrameFromSnapshot(sageSnapshot).game); assert(!sageView.GetTeleportFrame(0,true));
    auto badSage=sageSnapshot; badSage.effects[0].skill_action_id=0; assert(!ValidSnapshot(badSage));
    badSage=sageSnapshot; badSage.effects[1].source_slot=-1; assert(!ValidSnapshot(badSage));
    badSage=sageSnapshot; badSage.portal={1,ROOM_MAX_PLAYERS,8,8}; assert(!ValidSnapshot(badSage));
    badSage=sageSnapshot; badSage.portal={1,0,mapLength,8}; assert(!ValidSnapshot(badSage));
    sageSnapshot.effect_count=0; sageSnapshot.players[0].x=10;
    sageView.SetState(FrameFromSnapshot(sageSnapshot).game); assert(!sageView.GetTeleportFrame(0,true)); // no inference from MOVE
    testTime=2020.1;
    sageView.SetState(FrameFromSnapshot(sageSnapshot).game);
    assert(sageView.GetSkillCooldownSeconds()==0 && sageView.IsSkillShaded());
    sageSnapshot.stage_id++; sageSnapshot.effect_count=2;
    sageView.SetState(FrameFromSnapshot(sageSnapshot).game); assert(sageView.GetTeleportFrame(0,true));
    sageView.Reset(); assert(!sageView.GetTeleportFrame(0,true) && !sageView.GetPortalFrame());
    auto chaosSnapshot=Snapshot(1100);
    chaosSnapshot.players[0].chaos_affected=1;
    auto chaosState=FrameFromSnapshot(chaosSnapshot).game;
    GameView chaosView(font,sprites); testTime=2100; chaosView.SetState(chaosState);
    const auto firstChaos=chaosView.GetChaosFrame(0);
    assert(firstChaos && *firstChaos>=0 && *firstChaos<3);
    testTime+=0.13; assert(chaosView.GetChaosFrame(0)!=firstChaos);
    const auto runningChaos=chaosView.GetChaosFrame(0);
    chaosState.players[0].dizzy=true; chaosView.SetState(chaosState);
    assert(chaosView.GetChaosFrame(0)==runningChaos); // repeat snapshots / dizzy do not reset or suppress chaos
    chaosState.localSlot=1; chaosState.players[0].isInvisible=true;
    chaosView.SetState(chaosState); assert(!chaosView.GetChaosFrame(0));
    chaosState.localSlot=0; chaosView.SetState(chaosState);
    assert(chaosView.GetChaosFrame(0) && chaosView.GetPlayerOpacity(0)==128);
    chaosState.players[0].dead=true; chaosView.SetState(chaosState); assert(!chaosView.GetChaosFrame(0));
    chaosState.players[0].dead=false; chaosState.players[0].chaosAffected=false;
    chaosView.SetState(chaosState); assert(!chaosView.GetChaosFrame(0));
    assert(!chaosView.GetChaosFrame(-1) && !chaosView.GetChaosFrame(ROOM_MAX_PLAYERS));
    std::cout << "PASS: snapshot ABI/combat/source-aware flames, results/ranks/ties/countdown/pending actions, reveal personalization/read-only/transitions, animation/FX/portal/teleport/chaos, popups, skill input/sidebar cooldown, clock and spectators\n";
}
