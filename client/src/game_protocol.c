#include "unp.h"
#include "game_protocol.h"
#include "output.h"

void handle_player_event(const char *msg, ClientState *client) {
    int player_id, x, y;
    char action[32];

    if (sscanf(msg, "PLAYER %d MOVE_TO %d %d", &player_id, 
        &x, &y) == 3) {
        if (!valid_id(player_id, client)) return;
        if (!valid_player_address(player_id, x, y, client))
            return;
        if (client->players[player_id].state == not_exist)
            client->players[player_id].state = normal;
        client->players[player_id].pos.x = x;
        client->players[player_id].pos.y = y;
    }

    else if (sscanf(msg, "PLAYER %d HIT_AND_MOVE_TO %d %d",
             &player_id, &x, &y) == 3) {
        if (!valid_id(player_id, client)) return;
        if (!valid_player_address(player_id, x, y, client))
            return;
        client->players[player_id].pos.x = x;
        client->players[player_id].pos.y = y;
        client->players[player_id].state = dizzy;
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

    else if (sscanf(msg, "BOMB %d EXPLODES_AT %d %d",
             &bomb_id, &x, &y) == 3) {
        if (bomb_id < 0 || bomb_id >= maxbomb) {
            output_error("invalid bomb id");
            return;
        }
        if (client->bomb[bomb_id].x == -1 || 
            client->bomb[bomb_id].y == -1) {
            output_error("bomb not exist");
            return;
        }
        client->bomb[bomb_id] = (XY){
            .x = -1,
            .y = -1
        };
        client->map[x][y] = road;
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
        client->map[x][y] = road;
        return;
    }
}