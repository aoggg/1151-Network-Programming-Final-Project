#include "unp.h"
#include "client_state.h"
#include "protocol.h"
#include "output.h"
#include "game_protocol.h"
#include "skill_protocol.h"

void handle_ok(const char *msg, ClientState *client) {
    char type[32];

    if (sscanf(msg, "OK %31s", type) != 1) {
        output_error("OK: invalid format");
        return;
    }
    
    if (strcmp(type, "ROOM_CREATE") == 0) {
        if (sscanf(msg, "OK ROOM_CREATE %d %d",
            &(client->room_id), &(client->player_id)) != 2) {
                output_error("ROOM_CREATE: invalid format");
                return;
        }
    }

    else if (strcmp(type, "ROOM_JOIN") == 0) {
        if (sscanf(msg, "OK ROOM_JOIN %d %d",
            &(client->room_id), &(client->player_id)) != 2) {
                output_error("ROOM_JOIN: invalid format");
                return;
            }
    }

    else if (strcmp(type, "ROOM_LEAVE") == 0) {
        int room_id;
        if (sscanf(msg, "OK ROOM_LEAVE %d", &room_id) != 1) {
            output_error("ROOM_LEAVE: invalid format");
            return;
        }
        if (room_id != client->room_id) {
            output_error("ROOM_LEAVE: not in this room");
            return;
        }
        init_client(client);
    }

    else if (strcmp(type, "READY") == 0) {
        client->is_ready |= (1 << client->player_id);
    }

    else if (strcmp(type, "SELECT") == 0) return;

    else if (strcmp(type, "MOVE") == 0) return;

    else if (strcmp(type, "PUT_BOMB") == 0) {
        int bomb_id;
        if (sscanf(msg, "OK PUT_BOMB %d", &bomb_id) != 1) {
            output_error("PUT_BOMB: wrong message format");
            return;
        }
        if (!valid_bomb(bomb_id, client)) return;
        if (client->mybomb[bomb_id]) {
            output_error("put two bombs with same id");
            return;
        }
        client->mybomb[bomb_id] = 1;
        client->bombcnt++;
        return;
    }

    else if (strcmp(type, "RETURN") == 0) {
        int room_id = client->room_id;
        int player_id = client->player_id;
        init_client(client);
        client->room_id = room_id;
        client->player_id = player_id;
    }

    else if (strcmp(type, "SKILL") == 0) {
        int player_id = client->player_id;
        int character = client->character_id[player_id];

        client->skill_available = 0;
        client->skill_using = 1;
        
        if (character == invisible)
            client->visible_player &= ~(1 << player_id);
        
        if (character == teleport && client->portal_put) {
            client->teleport_waiting = 1;
            client->teleport_to = client->portal;
            client->skill_using = 0;
            client->portal_put = 0;
        }
    }

}

void handle_error(const char *msg, ClientState *client) {
    char type[32], detail[32];

    if (sscanf(msg, "ERROR %31s %31s", type, detail) != 2) {
        output_error("ERROR: invalid format");
        return;
    }
    
    if (strcmp(type, "ROOM_JOIN") == 0) {
        if (strcmp(detail, "ROOM_NOT_FOUND") == 0) {
            client->menu_error = CLIENT_MENU_ROOM_NOT_FOUND;
            ++client->menu_error_revision;
            output_error("ROOM: room not existed");
        }
        else if (strcmp(detail, "ROOM_FULL") == 0)
            output_error("ROOM: room full");
        else
            output_error("ROOM: unknown error");
    }

    else if (strcmp(type, "ROOM_CREATE") == 0 && strcmp(detail, "NO_ROOM_SLOT") == 0) {
        client->menu_error = CLIENT_MENU_ROOM_LIMIT;
        ++client->menu_error_revision;
        output_error("ROOM: room limit reached");
    }

    else if (strcmp(type, "READY") == 0) {
        if (strcmp(detail, "ALREADY_READY") == 0)
            output_error("READY: cannot ready again");
        else
            output_error("READY: unknown error");
    }
    
    else if (strcmp(type, "COMMAND") == 0) {
        if (strcmp(detail, "ARGUMENT_COUNT") == 0)
            output_error("CMD: sent wrong command");
        else
            output_error("CMD: unknown error");
    }

    else if (strcmp(type, "SKILL") == 0) {
        if (strcmp(detail, "SKILL_NOT_ENABLE") == 0)
            output_error("SKILL: portal cannot use");
        else
            output_error("SKILL: unknown error");
    }

    else
        output_error("OTHER: unknown error");
}

void handle_room_members(const char *msg, ClientState *client) {
    int room_id, count, offset;
    int present = 0;

    if (sscanf(msg, "ROOM_MEMBERS %d %d%n", &room_id, &count,
        &offset) != 2 || count < 0 || count > ROOM_MAX_PLAYERS) {
            output_error("ROOM_MEMBERS: invalid format");
            return;
    }

    if (room_id != client->room_id) {
        output_error("ROOM_MEMBERS: not info of the room");
        return;
    }

    const char *cursor = msg + offset;
    
    for (int i = 0; i < count; i++) {
        int id, consumed;
        if (sscanf(cursor, " %d %n", &id, &consumed) != 1) {
            output_error("ROOM_MEMBERS: invalid format");
            return;
        }
        if (id < 0 || id >= ROOM_MAX_PLAYERS) {
            output_error("ROOM_MEMBERS: invalid member id");
            return;
        }
        if (present & (1 << id)) {
            output_error("ROOM_MEMBERS: repeat member id");
            return;
        }

        present |= 1 << id;
        cursor += consumed;
    }

    client->present = present;
    client->is_ready = client->is_ready & present;
}

void handle_state_change(const char *msg, ClientState *client) {
    int state;

    if (sscanf(msg, "STATE_CHANGE_TO %d", &state) != 1 ||
        state < Wait_For_Join || state > Game_End) {
        output_error("STATE_CHANGE: invalid format");
        return;
    }
    
    if (state == Wait_For_Join &&
        (client->state == Select_Character ||
         client->state == Select_Character_Countdown)) {
        client->is_ready = 0;
        for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
            client->character_id[i] = -1;
        }
    }

    if (state == Select_Character_Countdown) {
        int player_id = client->player_id;
        int character = client->character_id[player_id];
        if (character == extra_life) {
            client->extra_life = 1;
        }
    }

    if (state == Game_Start_Countdown) {
        client->map_id = 0;
        client->map_valid = 0;
    }

    if (state == Select_Character && client->state != Select_Character)
        ++client->round_revision;

    client->state = (State)state;
}

void handle_player_selected(const char *msg, ClientState *client) {
    int player_id, character_id, locked;
    
    if (sscanf(msg, "PLAYER_SELECTED %d %d %d", 
        &player_id, &character_id, &locked) != 3) {
            output_error("PLAYER_SELECTED: invalid format");
            return;
    }
    

    
    if (character_id < 0 || character_id >= ROOM_CHARACTER_COUNT) {
        output_error("PLAYER_SELECTED: invalid character id");
        return;
    }

    if (!valid_id(player_id, client)) return;

    client->character_id[player_id] = locked ? character_id : -1;
}

void handle_player_ready(const char *msg, ClientState *client) {
    int player_id, ready;

    if (sscanf(msg, "PLAYER_READY %d %d", &player_id, &ready) != 2) {
        output_error("PLAYER_READY: invalid format");
        return;
    }

    if (!valid_id(player_id, client)) return;

    if (ready)
        client->is_ready |= 1 << player_id;
    else 
        client->is_ready &= ~(1 << player_id);
}

void handle_ranking(const char *msg, ClientState *client) {
    int ranks[ROOM_MAX_PLAYERS];

    for (int i = 0; i < ROOM_MAX_PLAYERS; ++i) {
        int id, rank, consumed;

        if (sscanf(msg, " PLAYER %d RANK %d%n", &id, &rank, &consumed) != 2 ||
            id != i || rank < 0 || rank > ROOM_MAX_PLAYERS) {
            output_error("RANKING: invalid format");
            return;
        }

        ranks[id] = rank;
        msg += consumed;
    }

    if (*msg != '\0') {
        output_error("RANKING: extra data");
        return;
    }

    memcpy(client->rank, ranks, sizeof ranks);
    client->rank_received = 1;
}

void handle_return_member(const char *msg, ClientState *client) {
    int member_cnt;
    int consumed;
    int present = 0;
    
    if (sscanf(msg, " %d%n", &member_cnt, &consumed) != 1 ||
        member_cnt < 0 || member_cnt > ROOM_MAX_PLAYERS) {
        output_error("RETURN_MEMBERS: invalid format");
        return;
    }
    msg += consumed;

    for (int i = 0; i < member_cnt; i++) {
        int id;
        if (sscanf(msg, " %d%n", &id, &consumed) != 1) {
            output_error("RETURN_MEMBERS: invalid format");
            return;
        }
        if (id < 0 || id >= ROOM_MAX_PLAYERS) {
            output_error("RETURN_MEMBERS: invalid member id");
            return;
        }
        if (present & (1 << id)) {
            output_error("RETURN_MEMBERS: repeat member id");
            return;
        }
        present |= 1 << id;
        msg += consumed;
    }

    if (*msg != '\0') {
        output_error("RETURN_MEMBERS: extra data");
        return;
    }
    
    client->present = present;
}

void handle_server_message(const char *msg, ClientState *client) {
    output_server_msg(msg);

    char type[32];
    int type_len;

    if (sscanf(msg, "%31s%n", type, &type_len) != 1)
        err_quit("server message error");

    if (strcmp(type, "OK") == 0) {
        handle_ok(msg, client);
    }
    else if (strcmp(type, "ERROR") == 0) {
        handle_error(msg, client);
    }
    else if (strcmp(type, "ROOM_MEMBERS") == 0) {
        handle_room_members(msg, client);
    }
    else if (strcmp(type, "STATE_CHANGE_TO") == 0) {
        handle_state_change(msg, client);
    }
    else if (strcmp(type, "PLAYER_SELECTED") == 0) {
        handle_player_selected(msg, client);
    }
    else if (strcmp(type, "PLAYER_READY") == 0) {
        handle_player_ready(msg, client);
    }
    else if (strcmp(type, "PLAYER") == 0) {
        handle_player_event(msg, client);
    }

    else if (strcmp(type, "BOMB") == 0) {
        handle_bomb_event(msg, client);
    }

    else if (strcmp(type, "WALL_BREAK_AT") == 0) {
        handle_wall_break(msg, client);
    }

    else if (strcmp(type, "EXPLODES_AT") == 0) {
        handle_explosion(msg, client);
    }

    else if (strcmp(type, "RANKING") == 0) {
       handle_ranking(msg + type_len, client);
    }

    else if (strcmp(type, "KICK") == 0) {
        init_client(client);
    }

    else if (strcmp(type, "RETURN_MEMBERS") == 0) {
        handle_return_member(msg + type_len, client);
    }

    else if (strcmp(type, "SKILL_END") == 0) {
        handle_skill_end(client);
    }

    else if (strcmp(type, "SKILL_CD_END") == 0) {
        handle_skill_cd_end(client);
    }

    else if (strcmp(type, "PLAYER_SKILL_USE") == 0) {
        handle_player_skill_use(msg, client);
    }
    
    else if (strcmp(type, "PLAYER_SKILL_END") == 0) {
        handle_player_skill_end(msg, client);
    }
    
    else if (strcmp(type, "SKILL_AFFECTED") == 0) {
        handle_skill_affected(msg, client);
    }

    else if (strcmp(type, "SKILL_AFFECTED_END") == 0) {
        handle_skill_affected_end(msg, client);
    }

    else if (strcmp(type, "PASSIVE_SKILL_USE") == 0) {
        handle_passive_skill_use(client);
    }

    else if (strcmp(type, "MAP") == 0) {
        int map_id;
        char extra;
        if (sscanf(msg, "MAP %d %c", &map_id, &extra) != 1) {
            output_error("MAP: invalid format");
            return;
        }
        client->map_id = map_id;
        if (init_map(client) < 0) {
            exit(1);
        }
    }
    else if (strcmp(type, "PORTAL_PUT_AT") == 0) {
        handle_portal_put_at(msg, client);
    }
}
