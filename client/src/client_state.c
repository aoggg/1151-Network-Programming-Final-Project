#include "unp.h"
#include "client_state.h"
#include "output.h"

#ifndef MAP_DIR
#define MAP_DIR "maps"
#endif
#ifndef MAP_COUNT
#define MAP_COUNT 10
#endif

void init_client(ClientState *client) {
    client->state = Wait_For_Join; 
    client->round_revision = 0;
    client->menu_error = CLIENT_MENU_ERROR_NONE;
    client->menu_error_revision = 0;
    client->room_id = -1;
    client->player_id = -1;
    client->is_ready = 0;
    client->present = 0;
    client->map_id = 0;
    client->map_valid = 0;
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
        client->character_id[i] = -1;
        client->players[i] = (GamePlayer){
            .pos.x = 0,
            .pos.y = 0,
            .bomb_used = 0,
            .skill_using = 0,
            .look = down,
            .state = not_exist
        };
    }
    for (int i = 0; i < maxbomb; i++) {
        client->bomb[i] = (XY){
            .x = -1,
            .y = -1
        };
    }
    client->exploding_bomb_id = -1;
    client->explosion_finished = 0;
    client->explosion_origin = (XY){-1, -1};
    client->effect_cursor = 0;
    client->effect_count = 0;
    client->last_move_player_id = -1;
    client->collision_count = 0;
    client->rank_received = 0;
    client->visible_player = (1 << ROOM_MAX_PLAYERS) - 1;
    client->chaos_key = 0;
    client->skill_available = 1;
    client->skill_using = 0;
    client->extra_life = 0;
    client->portal_put = 0;
    client->teleport_waiting = 0;
    client->teleport_finished = 0;
    client->teleport_from = (XY){0, 0};
    client->teleport_to = (XY){0, 0};
    for (int i = 0; i < maxbomb; i++) {
        client->mybomb[i] = 0;
    }
    client->bombcnt = 0;
}

int init_map(ClientState *client) {
    const TileType tile_types[] = {road, wall, weakwall};
    TileType tiles[mapLength][mapLength];
    char path[1024];
    if (client->map_id < 1 || client->map_id > MAP_COUNT) {
        output_error("MAP: invalid map id");
        return -1;
    }
    int length = snprintf(path, sizeof path, "%s/map%d.txt", MAP_DIR, client->map_id);
    if (length < 0 || (size_t)length >= sizeof path) {
        output_error("MAP: path too long");
        return -1;
    }

    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        output_error("cannot open file");
        return -1;
    }

    char line[mapLength + 3];
    int y = 0;
    while (fgets(line, sizeof(line), fp) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (y >= mapLength || strlen(line) != mapLength) {
            output_error("wrong format");
            fclose(fp);
            return -1;
        }
        for (int x = 0; x < mapLength; x++) {
            if (line[x] > '2' || line[x] < '0') {
                output_error("wrong format");
                fclose(fp);
                return -1;
            }
            tiles[x][y] = tile_types[line[x] - '0'];
        }
        y++;
    }
    if (y != mapLength) {
        output_error("wrong format");
        fclose(fp);
        return -1;
    }
    fclose(fp);
    memcpy(client->map, tiles, sizeof tiles);
    client->map_valid = 1;
    return 0;
}

int valid_character(int id, const ClientState *client) {
    if (id < 0 || id >= ROOM_CHARACTER_COUNT) {
        output_error("invalid character id");
        return 0;
    }
    if (client->player_id == -1) {
        output_error("not in room");
        return 0;
    }
    if (client->character_id[client->player_id] != -1) {
        output_error("already selected");
        return 0;
    }
    int locked = 0;
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
        if (client->character_id[i] == id) {
            locked = 1;
            break;
        }
    }
    if (locked) {
        output_error("character already locked");
        return 0;
    }
    return 1;
}


int valid_id(int id, ClientState *client) {
    if (id < 0 || id >= ROOM_MAX_PLAYERS) {
        output_error("invalid player id");
        return 0;
    }
    if (client->present & (1 << id)) return 1;
    output_error("playe not exist");
    return 0;
}

int valid_address(int x, int y) {
    if (x < 0 || x >= mapLength || y < 0 || y >= mapLength) {
        output_error("invalid address");
        return 0;
    }
    return 1;
}

int valid_player_address(int x, int y, ClientState *client) {
    if (!valid_address(x, y)) return 0;

    int id = client->player_id;

    if (client->map[x][y] == wall ||
        client->map[x][y] == weakwall) {
        output_error("obstacle");
        return 0;
    }

    if (client->map[x][y] == bomb) {
        return bomb;
    }

    return 1;
}

int valid_bomb(int id, ClientState *client) {
    if (id < 0 || id >= maxbomb) {
        output_error("invalid bomb id");
        return 0;
    }
    if (client->bomb[id].x == -1 && client->bomb[id].y == -1) 
        return 1;
    output_error("bomb already exist");
    return 0;
}

int valid_bomb_address(int x, int y, ClientState *client) {
    if (!valid_address(x, y)) return 0;
    if (client->map[x][y] == road) return 1;
    output_error("cannot put there: obstacle");
    return 0;
}
