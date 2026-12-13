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
} ClientGuiContext;

static int can_ready(const ClientState *client) {
    int id = client->player_id;
    if (client->room_id < 0 || client->state != Wait_For_Join ||
        id < 0 || id >= ROOM_MAX_PLAYERS)
        return 0;

    unsigned int mask = 1u << id;
    return (client->present & mask) != 0 && (client->is_ready & mask) == 0;
}

static void handle_game_intent(ClientGuiContext *ctx, const GuiIntent *intent) {
    const ClientState *client = &ctx->client;
    int player_id = client->player_id;
    if (client->state != Game_Start || player_id < 0 ||
        player_id >= ROOM_MAX_PLAYERS ||
        client->players[player_id].state != normal)
        return;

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

        struct timespec now;
        if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
            return;

        uint64_t now_ms = (uint64_t)now.tv_sec * 1000
                        + (uint64_t)now.tv_nsec / 1000000;
        if (pressed || now_ms >= ctx->next_move_ms) {
            action_fn(ctx->fd, GUI_INTENT_MOVE_INPUT, dir);
            ctx->next_move_ms = now_ms + 180;
        }
    }

    if (intent->type == GUI_INTENT_PUT_BOMB) {
        action_fn(ctx->fd, GUI_INTENT_PUT_BOMB, 0);
        return;
    }
}

static void on_intent(void *context, const GuiIntent *intent) {
    ClientGuiContext *ctx = context;

    if (intent->type == GUI_INTENT_CREATE_ROOM && ctx->client.room_id < 0) {
        action_fn(ctx->fd, GUI_INTENT_CREATE_ROOM, 0);
        return;
    }
    if (intent->type == GUI_INTENT_JOIN_ROOM && ctx->client.room_id < 0) {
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
    if (intent->type == GUI_INTENT_CONFIRM_CHARACTER &&
        valid_character(intent->character_id, &(ctx->client))) {
        action_fn(ctx->fd, GUI_INTENT_CONFIRM_CHARACTER, intent->character_id);
        return;
    }
    if (intent->type == GUI_INTENT_MOVE_INPUT ||
        intent->type == GUI_INTENT_PUT_BOMB) {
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
    out->allowed.ready = can_ready(client);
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
    else out->allowed.confirm_character = 0;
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
    out->map_valid = 1;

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
    }
        
    for (int i = 0; i < maxbomb; i++) {
        if (client->bomb[i].x != -1 && client->bomb[i].y != -1) {
            out->bombs[i].active = 1;
        }
        out->bombs[i].x = client->bomb[i].x;
        out->bombs[i].y = client->bomb[i].y;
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
    }
}

static int next_snapshot(void *context, GuiSnapshot *out) {
    ClientGuiContext *ctx = context;
    ClientState *client = &ctx->client;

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

    int result = network_poll(ctx->fd, &ctx->buffer, client);
    if (result < 0)
        return GUI_NEXT_ERROR;
    if (result == 0)
        return GUI_NEXT_STOP;

    int first_snapshot = ctx->sequence == 0;
    int room_changed = client->room_id != old_room_id;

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


    if (client->explosion_finished) {
        client->explosion_finished = 0;
        ++ctx->sequence;
        build_snapshot(ctx, out);
        add_pending_collisions(ctx, out);
        for (int i = 0; i < client->effect_count; i++) {
            XY pos = client->effect_pos[i];
            add_effect(ctx, out, GUI_EFFECT_EXPLOSION_TILE, pos);

            if (client->wall_break[i])
                add_effect(ctx, out, GUI_EFFECT_CRATE_BREAK, pos);
        }
        client->effect_count = 0;
        return GUI_NEXT_SNAPSHOT;
    }

    if (client->exploding_bomb_id >= 0) {
        return GUI_NEXT_IDLE;
    }

    if (!first_snapshot && !room_changed &&
        client->state == old_state &&
        client->player_id == old_player_id &&
        client->present == old_present &&
        client->is_ready == old_ready &&
        memcmp(old_character_id, client->character_id, sizeof old_character_id) == 0 &&
        !pos_change &&
        memcmp(old_bomb, client->bomb, sizeof old_bomb) == 0 &&
        client->collision_count == 0 &&
        !player_state_change &&
        client->rank_received == old_rank_received) {
        return GUI_NEXT_IDLE;
    }

    if (first_snapshot || room_changed)
        ++ctx->stage_id;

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
