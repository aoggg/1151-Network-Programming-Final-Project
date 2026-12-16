#include "client/include/gui_entry.h"
#include "offline_arena.hpp"
#include "raylib.h"

#include <cstdio>
// Standalone harness: an OFFLINE fake host using the same snapshot/intent API.
#include <algorithm>
#include <string_view>
namespace {
struct OfflineHost {
    GuiSnapshot snapshot{};
    bool dirty = true;
    double deadline = 0, nextMove = 0;
    bool screenshot = false;
    int renderedPolls = 0;
    unsigned shortcutMask = 0;
    OfflineHost(bool game, bool memoryMap = false) {
        snapshot.sequence = 1; snapshot.stage_id = 1;
        snapshot.screen = game ? GUI_GAME : GUI_MENU;
        snapshot.phase = game ? Game_Start : Wait_For_Join;
        snapshot.room_id = game ? 1234 : -1; snapshot.local_slot = 0;
        for (auto& player : snapshot.players) player.character_id = -1;
        for (int p = 0; p < 2; ++p) {
            auto& player = snapshot.players[p]; player.present = 1;
            std::snprintf(player.name, sizeof player.name, "PLAYER %d", p);
            player.position_known = 1; player.x = p == 0 ? 3 : 15; player.y = p == 0 ? 4 : 6;
            player.can_spectate = 1;
        }
        snapshot.players[0].character_id = game ? 0 : -1;
        snapshot.players[1].character_id = 1;
        if (memoryMap) {
            snapshot.map_valid = 1;
            snapshot.map[5][4] = weakwall; snapshot.map[7][4] = wall;
        } else if (const auto map = LoadOfflineArena("maps/arena.txt")) {
            snapshot.map_valid = 1;
            for (int x = 0; x < mapLength; ++x)
                std::copy((*map)[x].begin(), (*map)[x].end(), snapshot.map[x]);
        }
        RefreshPermissions();
    }
    void Reveal(int character, int count, int local) {
        snapshot.screen=GUI_REVEAL; snapshot.phase=Select_Character_Countdown;
        snapshot.room_id=1234; snapshot.local_slot=local;
        snapshot.selection_open=0; snapshot.selection_time_known=0;
        for (int p=0;p<ROOM_MAX_PLAYERS;++p) {
            auto& player=snapshot.players[p];
            player.present=p<count;
            player.character_id=p<count ? (character+p-local+ROOM_CHARACTER_COUNT)%ROOM_CHARACTER_COUNT : -1;
            std::snprintf(player.name,sizeof player.name,"PLAYER %d",p);
        }
        RefreshPermissions(); dirty=true;
    }
    void Results(int count,int local,std::string_view ranking) {
        snapshot.screen=GUI_RESULTS; snapshot.phase=Game_End;
        snapshot.room_id=1234; snapshot.local_slot=local;
        snapshot.selection_open=0; snapshot.selection_time_known=0;
        snapshot.results={}; snapshot.results.complete=1; snapshot.results.count=count;
        for(int p=0;p<ROOM_MAX_PLAYERS;++p) {
            snapshot.players[p].present=p<count; snapshot.players[p].character_id=p<count?p:-1;
            if(p<count) {
                int rank=p+1;
                if(ranking=="tie-first" && p<2) rank=1;
                if(ranking=="tie-second" && (p==1 || p==2)) rank=2;
                if(ranking=="tie-third" && p>=2) rank=3;
                snapshot.results.players[p]={p,p,rank};
            }
        }
        RefreshPermissions(); dirty=true;
    }
    void RefreshPermissions() {
        auto& a = snapshot.allowed; a = {};
        a.create_room = a.join_room = snapshot.screen == GUI_MENU;
        a.ready = snapshot.screen == GUI_LOBBY;
        a.leave_room = snapshot.screen == GUI_LOBBY || snapshot.screen == GUI_RESULTS;
        a.back_to_room = snapshot.screen == GUI_RESULTS;
        a.preview_character = a.confirm_character = a.cancel_character = snapshot.selection_open;
        a.confirmable_characters = ((1u << ROOM_CHARACTER_COUNT) - 1) & ~(1u << 1);
        a.move = a.put_bomb = snapshot.screen == GUI_GAME && !snapshot.players[0].dead;
        std::snprintf(snapshot.status, sizeof snapshot.status, "OFFLINE MOCK HOST - F1 MENU / F2 LOBBY / F3 SELECT / F4 GAME / F5 REVEAL / F6 RESULTS");
    }
    void ChangeScreen(int screen) {
        snapshot.screen = screen; snapshot.stage_id++;
        snapshot.phase = screen == GUI_GAME ? Game_Start : screen == GUI_REVEAL ? Select_Character_Countdown : screen == GUI_SELECTION ? Select_Character : Wait_For_Join;
        snapshot.selection_open = screen == GUI_SELECTION;
        snapshot.selection_time_known = snapshot.selection_open;
        deadline = GetTime() + 10;
        snapshot.players[0].character_id = screen == GUI_GAME ? 0 : -1;
        if (screen != GUI_MENU) snapshot.room_id = 1234;
        if (screen == GUI_LOBBY && snapshot.local_slot >= 0)
            snapshot.players[snapshot.local_slot].ready = 0;
        RefreshPermissions(); dirty = true;
    }
    static int Next(void* context, GuiSnapshot* out) {
        auto& h = *static_cast<OfflineHost*>(context);
        if (!h.dirty) {
            if (h.screenshot && ++h.renderedPolls == 4) {
                TakeScreenshot("/tmp/np-gui-snapshot-host.png"); return GUI_NEXT_STOP;
            }
            unsigned mask = 0;
            for (int i = 0; i < 6; ++i) if (IsKeyPressed(KEY_F1 + i)) mask |= 1u << i;
            const unsigned fresh = mask & ~h.shortcutMask;
            h.shortcutMask = mask;
            for (int i = 0; i < 6; ++i) if (fresh & (1u << i)) {
                if (i==4) h.Reveal(2,4,0); else if(i==5) h.Results(4,0,"normal"); else h.ChangeScreen(i); break;
            }
            if (h.snapshot.selection_open && GetTime() >= h.deadline) {
                h.snapshot.selection_open = 0; h.RefreshPermissions(); h.dirty = true;
            }
        }
        if (!h.dirty) return GUI_NEXT_IDLE;
        if (h.snapshot.selection_time_known)
            h.snapshot.selection_remaining_ms = static_cast<int>(std::max(0.0, h.deadline - GetTime()) * 1000);
        *out = h.snapshot; h.snapshot.sequence++; h.dirty = false;
        return GUI_NEXT_SNAPSHOT;
    }
    static void Intent(void* context, const GuiIntent* intent) {
        auto& h = *static_cast<OfflineHost*>(context);
        auto& s = h.snapshot;
        switch (intent->type) {
            case GUI_INTENT_CREATE_ROOM: h.ChangeScreen(GUI_LOBBY); break;
            case GUI_INTENT_JOIN_ROOM:
                h.ChangeScreen(GUI_LOBBY); s.room_id = intent->room_id; break;
            case GUI_INTENT_LEAVE_ROOM: h.ChangeScreen(GUI_MENU); break;
            case GUI_INTENT_READY:
            case GUI_INTENT_UNREADY:
                if (s.allowed.ready && s.local_slot >= 0 && s.players[s.local_slot].present) {
                    s.players[s.local_slot].ready = intent->type == GUI_INTENT_READY;
                    h.dirty = true;
                }
                break;
            case GUI_INTENT_BACK_TO_ROOM: {
                const int room=s.room_id;
                h.ChangeScreen(GUI_LOBBY); s.room_id=room;
                for(auto& p:s.players) {p.ready=0;p.character_id=-1;}
                break;
            }
            case GUI_INTENT_CONFIRM_CHARACTER:
                if (s.allowed.confirm_character && intent->character_id >= 0 &&
                    (s.allowed.confirmable_characters & (1u << intent->character_id))) {
                    s.players[0].character_id = intent->character_id; h.dirty = true;
                }
                break;
            case GUI_INTENT_CANCEL_CHARACTER:
                if (s.allowed.cancel_character) { s.players[0].character_id = -1; h.dirty = true; }
                break;
            case GUI_INTENT_MOVE_INPUT:
                if (s.allowed.move && intent->direction >= 0 && GetTime() >= h.nextMove) {
                    h.nextMove = GetTime() + 0.18; // Offline host's own rule, independent of animation.
                    int x = s.players[0].x, y = s.players[0].y;
                    if (intent->direction == up) --y; if (intent->direction == down) ++y;
                    if (intent->direction == left) --x; if (intent->direction == right) ++x;
                    if (x >= 0 && y >= 0 && x < mapLength && y < mapLength && s.map[x][y] == road) {
                        s.players[0].x = x; s.players[0].y = y; h.dirty = true;
                    }
                }
                break;
            case GUI_INTENT_PUT_BOMB:
                if (s.allowed.put_bomb) for (auto& b : s.bombs) if (!b.active) {
                    const int x = s.players[0].x, y = s.players[0].y;
                    if (s.map[x][y] == road) { b = {1,x,y}; s.map[x][y] = bomb; h.dirty = true; }
                    break;
                }
                break;
            case GUI_INTENT_DISMISS_ERROR:
                if (s.error.active && s.error.error_id == intent->error_id) {
                    s.error.active = 0; h.dirty = true;
                }
                break;
        }
    }
};
}
int main(int argc, char** argv) {
    const std::string_view option = argc > 1 ? argv[1] : "";
    const bool popupDemo = option == "--error-demo" || option == "--error-screenshot";
    const bool revealDemo=option=="--reveal" || option=="--reveal-screenshot";
    const bool resultsDemo=option=="--results" || option=="--results-screenshot";
    std::string_view ranking="normal";
    int character=2, count=4, local=0;
    for (int i=2;i<argc;++i) {
        const std::string_view key=argv[i];
        if(key=="--ranking" && i+1<argc) {
            ranking=argv[++i];
            if(ranking!="normal" && ranking!="tie-first" && ranking!="tie-second" && ranking!="tie-third") return 1;
        } else if ((key=="--character" || key=="--players" || key=="--local-slot") && i+1<argc) {
            const std::string_view value=argv[++i];
            if (key=="--character") {
                constexpr const char* names[]={"coral","honey","sage","mist"};
                character=-1;
                for(int c=0;c<ROOM_CHARACTER_COUNT;++c) if(value==names[c]) character=c;
                if(character<0) return 1;
            } else {
                if(value.size()!=1 || value[0]<'0' || value[0]>'4') return 1;
                if(key=="--players") count=value[0]-'0'; else local=value[0]-'0';
            }
        } else return 1;
    }
    if(count<2 || count>ROOM_MAX_PLAYERS || local<0 || local>=count) return 1;
    const bool memoryMap = option == "--snapshot-demo" || popupDemo || revealDemo || resultsDemo;
    const bool game = memoryMap || option == "--game" || option == "--screenshot";
    OfflineHost mock(game, memoryMap);
    mock.screenshot = option == "--snapshot-demo" || option == "--screenshot" || option == "--error-screenshot" || option == "--reveal-screenshot" || option == "--results-screenshot";
    if (revealDemo) mock.Reveal(character,count,local);
    if (resultsDemo) mock.Results(count,local,ranking);
    if (popupDemo) {
        mock.snapshot.error.active = 1; mock.snapshot.error.error_id = 1;
        mock.snapshot.error.severity = GUI_ERROR_FAILURE; mock.snapshot.error.blocking = 1;
        std::snprintf(mock.snapshot.error.title, GUI_ERROR_TITLE_CAPACITY, "操作失敗");
        std::snprintf(mock.snapshot.error.message, GUI_ERROR_MESSAGE_CAPACITY,
            "房間已滿，請選擇其他房間。\n這是離線錯誤彈窗示範，不會重新連線或重送操作。");
    }
    GuiHost host{GUI_ABI_VERSION, &mock, OfflineHost::Next, OfflineHost::Intent};
    const int result = gui_run(&host);
    return result < 0 ? 1 : 0;
}
