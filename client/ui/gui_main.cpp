#include "gui_frontend.hpp"

#include <cstring>
#include <functional>
#include <algorithm>
#include <iterator>

namespace {
bool ValidSnapshot(const GuiSnapshot& s) {
    switch (s.phase) {
        case Wait_For_Join: case Select_Character: case Select_Character_Countdown:
        case Game_Start_Countdown: case Game_Start: case Game_End_Countdown: case Game_End: break;
        default: return false;
    }
    if (s.screen < GUI_MENU || s.screen > GUI_RESULTS ||
        s.local_slot < -1 || s.local_slot >= ROOM_MAX_PLAYERS ||
        (s.selection_time_known && s.selection_remaining_ms < 0) ||
        (s.allowed.confirmable_characters & ~((1u << ROOM_CHARACTER_COUNT) - 1)) ||
        s.status_kind < GUI_STATUS_INFO || s.status_kind > GUI_STATUS_ERROR ||
        !std::memchr(s.status, '\0', sizeof s.status) ||
        s.effect_count < 0 || s.effect_count > GUI_MAX_EFFECT_EVENTS ||
        (s.effect_count && s.screen != GUI_GAME)) return false;
    if(s.results.count<0 || s.results.count>ROOM_MAX_PLAYERS) return false;
    unsigned rankedIds=0;
    for(int i=0;i<s.results.count;++i) {
        const auto& r=s.results.players[i];
        if(r.player_id<0 || r.player_id>=ROOM_MAX_PLAYERS || r.character_id< -1 || r.character_id>=ROOM_CHARACTER_COUNT ||
           r.rank<1 || r.rank>ROOM_MAX_PLAYERS || (rankedIds&(1u<<r.player_id))) return false;
        rankedIds|=1u<<r.player_id;
    }
    if (s.error.active && (!s.error.error_id ||
        s.error.severity < GUI_ERROR_NOTICE || s.error.severity > GUI_ERROR_DISCONNECTED ||
        !std::memchr(s.error.title, '\0', sizeof s.error.title) ||
        !std::memchr(s.error.message, '\0', sizeof s.error.message))) return false;
    for (const auto& p : s.players) {
        if (p.character_id < -1 || p.character_id >= ROOM_CHARACTER_COUNT ||
            !std::memchr(p.name, '\0', sizeof p.name)) return false;
        if (p.position_known && (p.x < 0 || p.y < 0 || p.x >= mapLength || p.y >= mapLength)) return false;
        const auto& c=p.combat;
        if (c.skill_status<GUI_SKILL_UNKNOWN || c.skill_status>GUI_SKILL_UNAVAILABLE ||
            (c.skill_usable && (c.skill_status==GUI_SKILL_UNKNOWN || c.skill_status==GUI_SKILL_COOLDOWN ||
                               c.skill_status==GUI_SKILL_PASSIVE || c.skill_status==GUI_SKILL_UNAVAILABLE))) return false;
    }
    const auto& hud = s.local_hud;
    if (hud.bomb_count_known &&
        (hud.bomb_capacity < 0 || hud.bomb_available < 0 || hud.bomb_available > hud.bomb_capacity))
        return false;
    if (s.map_valid)
        for (const auto& column : s.map) for (const auto cell : column)
            if (cell < road || cell > bomb) return false;
    for (const auto& b : s.bombs)
        if (b.active && (b.x < 0 || b.y < 0 || b.x >= mapLength || b.y >= mapLength)) return false;
    if(const auto& p=s.portal; p.active) {
        if(p.owner_slot<0 || p.owner_slot>=ROOM_MAX_PLAYERS || p.x<0 || p.y<0 || p.x>=mapLength || p.y>=mapLength) return false;
    }
    for (int i = 0; i < s.effect_count; ++i) {
        const auto& e = s.effects[i];
        if (!e.event_id || e.type < GUI_EFFECT_CRATE_BREAK || e.type > GUI_EFFECT_PASSIVE_TRIGGER ||
            e.x < 0 || e.y < 0 || e.x >= mapLength || e.y >= mapLength ||
            e.source_slot < -1 || e.source_slot >= ROOM_MAX_PLAYERS ||
            e.target_slot < -1 || e.target_slot >= ROOM_MAX_PLAYERS ||
            e.direction < GUI_NO_DIRECTION || e.direction > right ||
            (i && e.event_id < s.effects[i-1].event_id)) return false;
        if(e.type==GUI_EFFECT_TELEPORT_DEPART || e.type==GUI_EFFECT_TELEPORT_ARRIVE) {
            if(!e.skill_action_id || e.source_slot<0) return false;
        }
        if(e.type==GUI_EFFECT_PASSIVE_TRIGGER && e.source_slot<0) return false;
        const auto& g=e.explosion;
        if(g.explosion_id) {
            constexpr unsigned all=(1u<<up)|(1u<<down)|(1u<<left)|(1u<<right);
            if(e.type!=GUI_EFFECT_EXPLOSION_TILE || g.complete!=1 ||
               g.origin_x<0 || g.origin_y<0 || g.origin_x>=mapLength || g.origin_y>=mapLength ||
               (g.connections&~all) || (g.is_center!=0 && g.is_center!=1) ||
               bool(g.is_center)!=(e.x==g.origin_x && e.y==g.origin_y)) return false;
            // A deduplicated blast can leave an arm tile with no reported neighbours.
            if(e.x!=g.origin_x && e.y!=g.origin_y) return false;
            if((e.x==0 && (g.connections&(1u<<left))) || (e.x==mapLength-1 && (g.connections&(1u<<right))) ||
               (e.y==0 && (g.connections&(1u<<up))) || (e.y==mapLength-1 && (g.connections&(1u<<down)))) return false;
        }
    }
    return true;
}

GuiFrame FrameFromSnapshot(const GuiSnapshot& s) {
    GuiFrame frame;
    frame.screen = static_cast<GuiScreenId>(s.screen);
    frame.status = s.status;
    frame.statusColor = s.status_kind == GUI_STATUS_ERROR ? UIColors::Error : UIColors::SecondaryText;
    frame.joinError = s.join_error != 0;
    frame.error = s.error;
    frame.allowed = s.allowed;
    frame.results.roundId=s.stage_id; frame.results.roomId=s.room_id;
    frame.results.complete=s.results.complete!=0;
    frame.results.actionRevision=s.results.action_revision;
    frame.results.actionPending=s.results.action_pending!=0;
    frame.results.leaveAllowed=s.allowed.leave_room!=0;
    frame.results.returnAllowed=s.allowed.back_to_room!=0;
    if(s.results.complete) for(int i=0;i<s.results.count;++i) {
        const auto& r=s.results.players[i];
        frame.results.players.push_back({r.player_id,r.character_id,r.rank,r.player_id==s.local_slot});
    }
    frame.lobby.roomId = std::to_string(s.room_id);
    frame.lobby.readyAllowed = s.allowed.ready != 0;
    frame.lobby.leaveAllowed = s.allowed.leave_room != 0;
    frame.selection.localSlot = s.local_slot;
    frame.selection.selectionOpen = s.selection_open != 0;
    frame.selection.previewAllowed = s.allowed.preview_character != 0;
    frame.selection.confirmAllowed = s.allowed.confirm_character != 0;
    frame.selection.cancelAllowed = s.allowed.cancel_character != 0;
    frame.selection.confirmableMask = s.allowed.confirmable_characters;
    if (s.selection_time_known)
        frame.selectionDeadline = GetTime() + s.selection_remaining_ms / 1000.0;
    frame.game.phase = s.phase;
    frame.game.stageId = s.stage_id;
    frame.game.localSlot = s.local_slot;
    frame.game.localHud = s.local_hud;
    for (int p = 0; p < ROOM_MAX_PLAYERS; ++p) {
        const auto& source = s.players[p];
        frame.lobby.players[p] = {source.name, source.present != 0, p == s.local_slot, source.ready != 0};
        frame.selection.players[p].occupied = source.present != 0;
        if (source.present && source.character_id >= 0)
            frame.selection.players[p].confirmed = static_cast<CharacterId>(source.character_id);
        auto& player = frame.game.players[p];
        player.occupied = source.present && !source.dead;
        player.characterId = source.character_id;
        player.dead = source.present && source.dead;
        player.dizzy = source.present && source.dizzy;
        player.isInvisible = source.present && source.is_invisible;
        player.combat = source.combat;
        player.chaosAffected = source.chaos_affected != 0;
        player.canSpectate = source.can_spectate != 0;
        player.snapToPosition = source.snap_position != 0;
        if (source.present && source.position_known && !source.dead) player.position = XY{source.x, source.y};
    }
    if (s.map_valid) {
        frame.game.map.emplace();
        for (int x = 0; x < mapLength; ++x) for (int y = 0; y < mapLength; ++y)
            (*frame.game.map)[x][y] = s.map[x][y];
    }
    for (const auto& b : s.bombs) if (b.active) frame.game.bombs.push_back({b.x, b.y});
    frame.game.effectEvents.assign(s.effects, s.effects + s.effect_count);
    frame.game.portal=s.portal;
    return frame;
}

struct SnapshotCursor {
    bool received = false;
    uint64_t sequence = 0, stage = 0;
};
// Bound work per frame without coalescing or reordering. Unconsumed items remain
// in the C queue for the next frame. No socket or protocol types enter this path.
int DrainSnapshots(const GuiHost& host, SnapshotCursor& cursor,
                   const std::function<void(const GuiSnapshot&, bool)>& apply) {
    for (int i = 0; i < 256; ++i) {
        GuiSnapshot snapshot{};
        const int result = host.next_snapshot(host.context, &snapshot);
        if (result == GUI_NEXT_IDLE) return 0;
        if (result == GUI_NEXT_STOP) return GUI_RUN_HOST_STOP;
        if (result != GUI_NEXT_SNAPSHOT) return GUI_RUN_HOST_ERROR;
        if (!ValidSnapshot(snapshot) || (cursor.received && snapshot.sequence <= cursor.sequence))
            return GUI_RUN_BAD_SNAPSHOT;
        const bool newStage = !cursor.received || cursor.stage != snapshot.stage_id;
        apply(snapshot, newStage);
        cursor.received = true; cursor.sequence = snapshot.sequence; cursor.stage = snapshot.stage_id;
    }
    return 0;
}
}

extern "C" int gui_run(const GuiHost* host) {
    if (!host || host->abi_version != GUI_ABI_VERSION || !host->next_snapshot || !host->on_intent)
        return GUI_RUN_SETUP_ERROR;
    const GuiHost owner = *host;
    InitWindow(960, 720, "Bomberman - C Client GUI");
    SetTargetFPS(60);
    UiAssets assets;
    if (!assets.Load()) { assets.Unload(); CloseWindow(); return GUI_RUN_SETUP_ERROR; }
    GuiFrontend gui(assets);
    if (!gui.Load()) { gui.Unload(); assets.Unload(); CloseWindow(); return GUI_RUN_SETUP_ERROR; }
    gui.ApplyFrame(GuiFrame{}, true);
    SnapshotCursor cursor;
    int result = GUI_RUN_CLOSED;
    while (!WindowShouldClose()) {
        result = DrainSnapshots(owner, cursor, [&](const GuiSnapshot& snapshot, bool newStage) {
            gui.ApplyFrame(FrameFromSnapshot(snapshot), newStage);
        });
        if (result != 0) break;
        // GameView already activated tile animations while applying each snapshot.
        // Drain delivery receipts after the whole batch, without cancelling FX.
        (void)gui.TakePendingEffects();
        for (const auto& intent : gui.Update()) owner.on_intent(owner.context, &intent);
        BeginDrawing(); gui.Draw(); EndDrawing();
    }
    if (result == GUI_RUN_CLOSED) {
        GuiIntent closed{}; closed.type = GUI_INTENT_WINDOW_CLOSED;
        owner.on_intent(owner.context, &closed);
    }
    gui.Unload(); assets.Unload(); CloseWindow();
    return result; // C owns all network cleanup/reconnect decisions.
}
