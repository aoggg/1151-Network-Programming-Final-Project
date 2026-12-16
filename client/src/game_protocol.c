#include "unp.h"
#include "game_protocol.h"
#include "output.h"

void handle_player_event(const char *msg, ClientState *client) {
    int player_id, x, y;
    char action[32];

    if (sscanf(msg, "PLAYER %d MOVE_TO %d %d", &player_id, 
        &x, &y) == 3) {
        if (!valid_id(player_id, client)) return;
        int bomb_or_road = valid_player_address(x, y, client);
        
        if (!bomb_or_road) return;
        if (bomb_or_road == bomb) {
            if (client->visible_player & (1 << player_id)) {
                output_error("bomb");
            }
        }

        if (player_id == client->player_id && client->teleport_waiting &&
            x == client->teleport_to.x && y == client->teleport_to.y) {
            client->teleport_from = client->players[player_id].pos;
            client->teleport_waiting = 0;
            client->teleport_finished = 1;
        }

        if (client->players[player_id].state == not_exist)
            client->players[player_id].state = normal;
        client->players[player_id].pos.x = x;
        client->players[player_id].pos.y = y;
        if (client->state == Game_Start) {
            client->last_move_player_id = player_id;
            client->last_move_pos = (XY){
                .x = x,
                .y = y
            };
        }
    }

    else if (sscanf(msg, "PLAYER %d HIT_AND_MOVE_TO %d %d",
             &player_id, &x, &y) == 3) {
        if (!valid_id(player_id, client)) return;
        if (!valid_player_address(x, y, client))
            return;
        client->players[player_id].pos.x = x;
        client->players[player_id].pos.y = y;
        client->players[player_id].state = dizzy;

        if (client->state == Game_Start && player_id == client->last_move_player_id) {
            if (client->collision_count < ROOM_MAX_PLAYERS) {
                client->collision_pos[client->collision_count] = 
                    (CollisionEvent){
                        .pos = client->last_move_pos,
                        .player_id = client->last_move_player_id
                    };
                client->collision_count++;
            }
            client->last_move_player_id = -1;
        }
    }

    else if (sscanf(msg, "PLAYER %d %31s", &player_id, action)
             == 2) {
        if (strcmp(action, "DIZZY_RECOVER") == 0) {
            if (!valid_id(player_id, client)) return;
            client->players[player_id].state = normal;
        }
        else if (strcmp(action, "DIE") == 0) {
            if (!valid_id(player_id, client)) return;
            client->players[player_id].state = dead;
        }
        else {
            output_error("PLAYER: wrong format");
            return;
        }
    }

    else {
        output_error("PLAYER: wrong format");
        return;
    }
}

void handle_bomb_event(const char *msg, ClientState *client) {
    int bomb_id, x, y;
    char event[32];

    if (sscanf(msg, "BOMB %d PUT_AT %d %d", &bomb_id, &x, &y)
        == 3) {
        if (!valid_bomb(bomb_id, client)) return;
        if (!valid_bomb_address(x, y, client)) return;
        client->bomb[bomb_id] = (XY){
            .x = x,
            .y = y
        };
        client->map[x][y] = bomb;
    }

    else if (sscanf(msg, "BOMB %d %31s", &bomb_id, event) == 2) {
        if (strcmp(event, "EXPLODES") == 0) {
            if (bomb_id < 0 || bomb_id >= maxbomb) {
                output_error("invalid bomb id");
                return;
            }
            if (client->bomb[bomb_id].x == -1 ||
                client->bomb[bomb_id].y == -1) {
                output_error("bomb not exist");
                return;
            }
            client->effect_count = 0;
            client->effect_cursor = 0;
            client->exploding_bomb_id = bomb_id;
            x = client->bomb[bomb_id].x;
            y = client->bomb[bomb_id].y;
            client->explosion_origin = (XY){x, y};
            client->bomb[bomb_id] = (XY){
                .x = -1,
                .y = -1
            };
            client->map[x][y] = road;
            if (client->mybomb[bomb_id]) {
                client->mybomb[bomb_id] = 0;
                client->bombcnt--;
            }
        }
        else if (strcmp(event, "EXPLODES_END") == 0) {
            if (bomb_id < 0 || bomb_id >= maxbomb) {
                output_error("invalid bomb id");
                return;
            }
            if (bomb_id != client->exploding_bomb_id) {
                output_error("wrong bomb id");
                return;
            }
            client->explosion_finished = 1; 
            client->exploding_bomb_id = -1;
        }
    }
}

void handle_wall_break(const char *msg, ClientState *client) {
    int x, y;
    if (sscanf(msg, "WALL_BREAK_AT %d %d", &x, &y) == 2) {
        if (!valid_address(x, y)) return;
        if (client->map[x][y] != weakwall) {
            output_error("weakwall not exist");
            return;
        }
        if (client->effect_count >= mapLength * mapLength) {
            output_error("weird, too many effected cell");
            return;
        }
        if (client->exploding_bomb_id == -1) {
            output_error("nothing exploded");
            return;
        }
        client->effect_pos[client->effect_count] = (XY){
            .x = x,
            .y = y
        };
        client->map[x][y] = road;
        client->wall_break[client->effect_count] = 1;
        client->effect_count++;
        return;
    }
    output_error("wrong message format");
    return;
}

void handle_explosion(const char *msg, ClientState *client) {
    int x, y;
    if (sscanf(msg, "EXPLODES_AT %d %d", &x, &y) == 2) {
        if (!valid_address(x, y)) return;
        if (client->map[x][y] != road && client->map[x][y] != bomb) {
            output_error("not a road");
            return;
        }
        if (client->effect_count >= mapLength * mapLength) {
            output_error("weird, too many effected cell");
            return;
        }
        if (client->exploding_bomb_id == -1) {
            output_error("nothing exploded");
            return;
        }
        client->effect_pos[client->effect_count] = (XY){
            .x = x,
            .y = y
        };
        client->wall_break[client->effect_count] = 0;
        client->effect_count++;
        return;
    }
    output_error("wrong message format");
}
