#include "client_gui.h"
#include "gui_entry.h"
#include "network.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    int fd;
    NetworkReceiveBuffer buffer;
    ClientState client;
    uint64_t sequence;
    uint64_t stage_id;
    uint64_t next_move_ms;
    uint64_t next_effect_id;
    uint64_t next_skill_action_id;
    uint64_t next_explosion_id;
    int presentation_dirty;
} ClientGuiContext;

static int can_ready(const ClientState *client) {
    int id = client->player_id;
    if (client->room_id < 0 || client->state != Wait_For_Join ||
        id < 0 || id >= ROOM_MAX_PLAYERS)
        return 0;

    unsigned int mask = 1u << id;
    return (client->present & mask) != 0 && (client->is_ready & mask) == 0;
}

static int can_unready(const ClientState *client) {
    int id = client->player_id;
    if (client->room_id < 0 || client->state != Wait_For_Join ||
        id < 0 || id >= ROOM_MAX_PLAYERS)
        return 0;
    
    unsigned int mask = 1u << id;
    return (client->present & mask) && (client->is_ready & mask);
}

static void handle_game_intent(ClientGuiContext *ctx, const GuiIntent *intent) {
    const ClientState *client = &ctx->client;
    int player_id = client->player_id;
    if (client->state != Game_Start || player_id < 0 ||
        player_id >= ROOM_MAX_PLAYERS ||
        client->players[player_id].state != normal)
        return;

    int character = client->character_id[player_id];

    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
        return;
    uint64_t now_ms = (uint64_t)now.tv_sec * 1000
                    + (uint64_t)now.tv_nsec / 1000000;

    if (intent->type == GUI_INTENT_MOVE_INPUT) {
        int dir = intent->direction;
        if (dir < up || dir > right) {
            ctx->next_move_ms = 0;
            return;
        }

        uint32_t mask = 1u << dir;
        int pressed = (intent->pressed_directions & mask) != 0;
        int held = (intent->held_directions & mask) != 0;
        if (!pressed && !held) {
            ctx->next_move_ms = 0;
            return;
        }

        if (pressed || now_ms >= ctx->next_move_ms) {
            action_fn(ctx->fd, GUI_INTENT_MOVE_INPUT, dir);
            ctx->next_move_ms = now_ms + 180;
        }
    }

    if (intent->type == GUI_INTENT_PUT_BOMB) {
        action_fn(ctx->fd, GUI_INTENT_PUT_BOMB, 0);
        return;
    }

    if (intent->type == GUI_INTENT_USE_SKILL) {
        if ((character == change_direction || character == invisible) && ctx->client.skill_available) {
            action_fn(ctx->fd, GUI_INTENT_USE_SKILL, 0);
        }
        if (character == teleport) {
            if (ctx->client.portal_put) {
                action_fn(ctx->fd, GUI_INTENT_USE_SKILL, 0);
            }
            else if (ctx->client.skill_available) {
                action_fn(ctx->fd, GUI_INTENT_USE_SKILL, 0);
            }
        }
    }
}

static void on_intent(void *context, const GuiIntent *intent) {
    ClientGuiContext *ctx = context;

    if (intent->type == GUI_INTENT_CREATE_ROOM && ctx->client.room_id < 0) {
        ctx->client.menu_error = CLIENT_MENU_ERROR_NONE;
        ctx->presentation_dirty = 1;
        action_fn(ctx->fd, GUI_INTENT_CREATE_ROOM, 0);
        return;
    }
    if (intent->type == GUI_INTENT_JOIN_ROOM && ctx->client.room_id < 0) {
        ctx->client.menu_error = CLIENT_MENU_ERROR_NONE;
        ctx->presentation_dirty = 1;
        action_fn(ctx->fd, GUI_INTENT_JOIN_ROOM, intent->room_id);
        return;
    }
    if (intent->type == GUI_INTENT_LEAVE_ROOM && ctx->client.room_id >= 0) {
        action_fn(ctx->fd, GUI_INTENT_LEAVE_ROOM, 0);
        return;
    }
    if (intent->type == GUI_INTENT_READY && can_ready(&ctx->client)) {
        action_fn(ctx->fd, GUI_INTENT_READY, 0);
        return;
    }
    if (intent->type == GUI_INTENT_UNREADY && can_unready(&ctx->client)) {
        action_fn(ctx->fd, GUI_INTENT_UNREADY, 0);
        return;
    }

    if (intent->type == GUI_INTENT_CONFIRM_CHARACTER &&
        valid_character(intent->character_id, &(ctx->client))) {
        action_fn(ctx->fd, GUI_INTENT_CONFIRM_CHARACTER, intent->character_id);
        return;
    }
    if (intent->type == GUI_INTENT_CANCEL_CHARACTER &&
        ctx->client.character_id[ctx->client.player_id] != -1) {
        action_fn(ctx->fd, GUI_INTENT_CANCEL_CHARACTER, 0);
        return;
    }
    if (intent->type == GUI_INTENT_MOVE_INPUT ||
        intent->type == GUI_INTENT_PUT_BOMB ||
        intent->type == GUI_INTENT_USE_SKILL) {
        handle_game_intent(ctx, intent);
        return;
    }
    if (intent->type == GUI_INTENT_BACK_TO_ROOM) {
        action_fn(ctx->fd, GUI_INTENT_BACK_TO_ROOM, 0);
        return;
    }
}

static void add_effect(ClientGuiContext *ctx, GuiSnapshot *out,
                       GuiEffectType type, XY pos) {
    if (out->effect_count >= GUI_MAX_EFFECT_EVENTS) return;

    out->effects[out->effect_count++] = (GuiEffectEvent){
        .event_id = ++ctx->next_effect_id,
        .type = type,
        .x = pos.x,
        .y = pos.y,
        .source_slot = -1,
        .target_slot = -1,
        .direction = GUI_NO_DIRECTION,
    };
}

static void add_pending_collisions(ClientGuiContext *ctx, GuiSnapshot *out)
{
    ClientState *client = &ctx->client;

    for (int i = 0; i < client->collision_count; ++i) {
        add_effect(ctx, out, GUI_EFFECT_COLLISION_SPARK,
                   client->collision_pos[i].pos);
    }

    client->collision_count = 0;
}

static void fill_lobby_snapshot(const ClientState *client, GuiSnapshot *out) {
    out->screen = GUI_LOBBY;
    out->allowed.ready = can_ready(client) || can_unready(client);
    out->allowed.leave_room = 1;

    for (int i = 0; i < ROOM_MAX_PLAYERS; ++i) {
        GuiPlayerSnapshot *player = &out->players[i];
        player->present = (client->present & (1 << i)) != 0;
        player->ready = (client->is_ready & (1 << i)) != 0;

        if (player->present)
            snprintf(player->name, sizeof(player->name), "PLAYER %d", i);
    }
}

static void fill_selection_snapshot(const ClientState *client, GuiSnapshot *out) {
    out->screen = GUI_SELECTION;
    out->selection_open = 1;
    out->allowed.preview_character = 1;
    out->allowed.confirmable_characters = (1u << ROOM_CHARACTER_COUNT) - 1u;

    for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
        GuiPlayerSnapshot *player = &out->players[i];
        player->present = (client->present & (1u << i)) != 0;
        player->character_id = client->character_id[i];

        int id = player->character_id;
        if (player->present && id >= 0 && id < ROOM_CHARACTER_COUNT)
            out->allowed.confirmable_characters &= ~(1u << id);
    }
    if (client->character_id[client->player_id] == -1)
        out->allowed.confirm_character = 1;
    else {
        out->allowed.confirm_character = 0;
        out->allowed.cancel_character = 1;
    }
}

static void fill_reveal_snapshot(const ClientState *client, GuiSnapshot *out) {
    out->screen = GUI_REVEAL;
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
        GuiPlayerSnapshot *player = &out->players[i];
        player->present = (client->present & (1u << i)) != 0;
        player->character_id = client->character_id[i];
    }
}

static void fill_game_snapshot(const ClientState *client, GuiSnapshot *out) {
    out->screen = GUI_GAME;
    memcpy(out->map, client->map, sizeof out->map);
    out->map_valid = client->map_valid;
    out->local_hud.bomb_available = maxbomb4player - client->bombcnt;
    out->local_hud.bomb_capacity = maxbomb4player;
    out->local_hud.bomb_count_known = 1;

    for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
        GuiPlayerSnapshot *player = &out->players[i];
        player->present = (client->present & (1u << i)) != 0;
        player->character_id = client->character_id[i];
        player->x = client->players[i].pos.x;
        player->y = client->players[i].pos.y;
        player->position_known =
            player->present && client->players[i].state != not_exist;
        player->dead = client->players[i].state == dead;
        player->dizzy = client->players[i].state == dizzy;
        player->is_invisible = (client->visible_player & (1 << i)) == 0;
        if (i == client->player_id &&
            (player->character_id == invisible ||
             player->character_id == change_direction)) {
            if (client->skill_available) {
                player->combat.skill_status = GUI_SKILL_READY;
                if (client->players[i].state == normal) {
                    player->combat.skill_usable = 1;
                }
            }
            else if (client->skill_using)
                player->combat.skill_status = GUI_SKILL_ACTIVE;
            else player->combat.skill_status = GUI_SKILL_COOLDOWN;
        }
        if (i == client->player_id &&
            player->character_id == teleport) {
            if (client->portal_put) {
                player->combat.skill_status = GUI_SKILL_PORTAL_SET;
                if (client->players[i].state == normal) {
                    player->combat.skill_usable = 1;
                }
            }
            else if (client->skill_available) {
                player->combat.skill_status = GUI_SKILL_READY;
                if (client->players[i].state == normal) {
                    player->combat.skill_usable = 1;
                }
            }
            else
                player->combat.skill_status = GUI_SKILL_COOLDOWN;
        }
        if (i == client->player_id &&
            player->character_id == extra_life) {
            if (client->extra_life)
                player->combat.skill_status = GUI_SKILL_PASSIVE;
            else 
                player->combat.skill_status = GUI_SKILL_UNAVAILABLE;
        }
        if (i == client->player_id &&
            player->character_id != change_direction) {
            player->chaos_affected = !player->dead && 
                                     client->chaos_key;
        }
        if (!player->dead)
            player->can_spectate = 1;
    }
        
    for (int i = 0; i < maxbomb; i++) {
        if (client->bomb[i].x != -1 && client->bomb[i].y != -1) {
            out->bombs[i].active = 1;
        }
        out->bombs[i].x = client->bomb[i].x;
        out->bombs[i].y = client->bomb[i].y;
    }

    if (client->player_id < 0 || client->player_id >= ROOM_MAX_PLAYERS) return;
    if (client->character_id[client->player_id] == teleport) {
        if (client->portal_put) {
            out->portal.active = 1;
            out->portal.owner_slot = client->player_id;
            out->portal.x = client->portal.x;
            out->portal.y = client->portal.y;
        }
    }
}

static void fill_result_snapshot(const ClientState *client, GuiSnapshot *out) {
    out->screen = GUI_RESULTS;
    out->results.complete = 1;
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
        if (client->rank[i] != 0) {
            GuiRankingEntry *player = &out->results.players[out->results.count];
            player->player_id = i;
            player->character_id = client->character_id[i];
            player->rank = client->rank[i];
            out->results.count++;
        }
    }
    out->allowed.back_to_room = 1;
    out->allowed.leave_room = 1;
}

static void build_snapshot(const ClientGuiContext *ctx, GuiSnapshot *out) {
    const ClientState *client = &ctx->client;
    *out = (GuiSnapshot){
        .sequence = ctx->sequence,
        .stage_id = ctx->stage_id,
        .phase = client->state,
        .room_id = client->room_id,
        .local_slot = client->player_id,
    };

    for (int i = 0; i < ROOM_MAX_PLAYERS; ++i)
        out->players[i].character_id = -1;

    if (client->room_id >= 0) {
        if (client->state == Wait_For_Join && client->rank_received)
            fill_result_snapshot(client, out);
        else if (client->state == Wait_For_Join)
            fill_lobby_snapshot(client, out);
        else if (client->state == Select_Character)
            fill_selection_snapshot(client, out);
        else if (client->state == Select_Character_Countdown || 
                 client->state == Game_Start_Countdown)
            fill_reveal_snapshot(client, out);
        else if (client->state == Game_Start ||
                 client->state == Game_End_Countdown)
            fill_game_snapshot(client, out);
    }
    else {
        out->screen = GUI_MENU;
        out->allowed.create_room = 1;
        out->allowed.join_room = 1;
        if (client->menu_error == CLIENT_MENU_ROOM_NOT_FOUND) {
            out->status_kind = GUI_STATUS_ERROR;
            out->join_error = 1;
            snprintf(out->status, sizeof out->status, "Room not found. Check the room number.");
        }
        else if (client->menu_error == CLIENT_MENU_ROOM_LIMIT) {
            out->status_kind = GUI_STATUS_ERROR;
            snprintf(out->status, sizeof out->status, "Room limit reached. Please try again later.");
        }
    }
}

static int publish_explosion_snapshot(ClientGuiContext *ctx, GuiSnapshot *out) {
    ClientState *client = &ctx->client;
    unsigned char affected[mapLength][mapLength] = {0};
    const int dx[] = {0, 0, -1, 1};
    const int dy[] = {-1, 1, 0, 0};

    for (int i = 0; i < client->effect_count; ++i) {
        XY pos = client->effect_pos[i];
        affected[pos.x][pos.y] = 1;
    }
    if (client->effect_cursor == 0)
        ++ctx->next_explosion_id;

    ++ctx->sequence;
    build_snapshot(ctx, out);
    add_pending_collisions(ctx, out);
    while (client->effect_cursor < client->effect_count) {
        int i = client->effect_cursor;
        int needed = 1 + (client->wall_break[i] != 0);
        if (out->effect_count + needed > GUI_MAX_EFFECT_EVENTS)
            break;

        XY pos = client->effect_pos[i];
        uint32_t connections = 0;
        for (int dir = up; dir <= right; ++dir) {
            int x = pos.x + dx[dir];
            int y = pos.y + dy[dir];
            if (x >= 0 && x < mapLength && y >= 0 && y < mapLength && affected[x][y])
                connections |= 1u << dir;
        }
        add_effect(ctx, out, GUI_EFFECT_EXPLOSION_TILE, pos);
        out->effects[out->effect_count - 1].explosion = (GuiExplosionTile){
            .explosion_id = ctx->next_explosion_id,
            .origin_x = client->explosion_origin.x,
            .origin_y = client->explosion_origin.y,
            .connections = connections,
            .is_center = pos.x == client->explosion_origin.x && pos.y == client->explosion_origin.y,
            .complete = 1,
        };
        if (client->wall_break[i])
            add_effect(ctx, out, GUI_EFFECT_CRATE_BREAK, pos);
        ++client->effect_cursor;
    }
    if (client->effect_cursor == client->effect_count) {
        client->explosion_finished = 0;
        client->effect_count = 0;
        client->effect_cursor = 0;
    }
    return GUI_NEXT_SNAPSHOT;
}

static int next_snapshot(void *context, GuiSnapshot *out) {
    ClientGuiContext *ctx = context;
    ClientState *client = &ctx->client;

    if (client->explosion_finished)
        return publish_explosion_snapshot(ctx, out);

    int old_room_id = client->room_id;
    int old_player_id = client->player_id;
    int old_present = client->present;
    int old_ready = client->is_ready;
    int old_character_id[ROOM_MAX_PLAYERS];
    memcpy(old_character_id, client->character_id, sizeof old_character_id);
    State old_state = client->state;
    XY old_pos[ROOM_MAX_PLAYERS];
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
        old_pos[i] = client->players[i].pos;
    }
    XY old_bomb[maxbomb];
    memcpy(old_bomb, client->bomb, sizeof old_bomb);
    int old_player_state[ROOM_MAX_PLAYERS];
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
        old_player_state[i] = client->players[i].state;
    }
    int old_rank_received = client->rank_received;
    int old_visible_player = client->visible_player;
    int old_skill_available = client->skill_available;
    int old_skill_using = client->skill_using;
    int old_portal_put = client->portal_put;
    int old_chaos_key = client->chaos_key;
    int old_extra_life = client->extra_life;
    int old_bombcnt = client->bombcnt;
    int old_map_id = client->map_id;
    int old_map_valid = client->map_valid;
    unsigned int old_round_revision = client->round_revision;
    unsigned int old_menu_error_revision = client->menu_error_revision;

    int result = network_poll(ctx->fd, &ctx->buffer, client);
    if (result < 0)
        return GUI_NEXT_ERROR;
    if (result == 0)
        return GUI_NEXT_STOP;

    int first_snapshot = ctx->sequence == 0;
    int room_changed = client->room_id != old_room_id;
    int round_started = client->round_revision > old_round_revision;
    if (first_snapshot || room_changed || round_started) {
        ++ctx->stage_id;
        ctx->next_move_ms = 0;
    }

    int pos_change = 0;
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
        if (client->players[i].pos.x != old_pos[i].x ||
            client->players[i].pos.y != old_pos[i].y) {
            pos_change = 1;
            break;
        }
    }

    int player_state_change = 0;
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
        if (client->players[i].state != old_player_state[i]) {
            player_state_change = 1;
            break;
        }
    }

    if (client->explosion_finished)
        return publish_explosion_snapshot(ctx, out);

    if (client->exploding_bomb_id >= 0) {
        return GUI_NEXT_IDLE;
    }

    if (client->teleport_finished) {
        int id = client->player_id;
        uint64_t action_id = ++ctx->next_skill_action_id;
        ++ctx->sequence;
        build_snapshot(ctx, out);
        out->players[id].snap_position = 1;
        add_effect(ctx, out, GUI_EFFECT_TELEPORT_DEPART, client->teleport_from);
        add_effect(ctx, out, GUI_EFFECT_TELEPORT_ARRIVE, client->teleport_to);
        for (int i = 0; i < out->effect_count; ++i) {
            out->effects[i].source_slot = id;
            out->effects[i].skill_action_id = action_id;
        }
        add_pending_collisions(ctx, out);
        client->teleport_finished = 0;
        return GUI_NEXT_SNAPSHOT;
    }

    if (!first_snapshot && !room_changed && !round_started && !ctx->presentation_dirty &&
        client->state == old_state &&
        client->player_id == old_player_id &&
        client->present == old_present &&
        client->is_ready == old_ready &&
        memcmp(old_character_id, client->character_id, sizeof old_character_id) == 0 &&
        !pos_change &&
        memcmp(old_bomb, client->bomb, sizeof old_bomb) == 0 &&
        client->collision_count == 0 &&
        !player_state_change &&
        client->rank_received == old_rank_received &&
        client->visible_player == old_visible_player &&
        client->skill_available == old_skill_available &&
        client->skill_using == old_skill_using &&
        client->portal_put == old_portal_put &&
        client->chaos_key == old_chaos_key &&
        client->extra_life == old_extra_life &&
        client->bombcnt == old_bombcnt &&
        client->map_id == old_map_id &&
        client->map_valid == old_map_valid &&
        client->menu_error_revision == old_menu_error_revision) {
        return GUI_NEXT_IDLE;
    }

    ctx->presentation_dirty = 0;
    ++ctx->sequence;
    build_snapshot(ctx, out);
    add_pending_collisions(ctx, out);
    return GUI_NEXT_SNAPSHOT;
}

int run_client_gui(int sockfd) {
    ClientGuiContext ctx = {.fd = sockfd};
    init_client(&ctx.client);

    GuiHost host = {
        .abi_version = GUI_ABI_VERSION,
        .context = &ctx,
        .next_snapshot = next_snapshot,
        .on_intent = on_intent
    };

    return gui_run(&host);
}
