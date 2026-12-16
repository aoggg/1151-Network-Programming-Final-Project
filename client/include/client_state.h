#ifndef CLIENT_STATE_H
#define CLIENT_STATE_H

#include "common.h"

typedef struct {
    XY pos;
    int player_id;
} CollisionEvent;

typedef enum {
    CLIENT_MENU_ERROR_NONE,
    CLIENT_MENU_ROOM_NOT_FOUND,
    CLIENT_MENU_ROOM_LIMIT
} ClientMenuError;

typedef struct {
    State state;
    unsigned int round_revision;
    ClientMenuError menu_error;
    unsigned int menu_error_revision;
    int room_id, player_id;
    int is_ready, present;
    int character_id[ROOM_MAX_PLAYERS];
    GamePlayer players[ROOM_MAX_PLAYERS];
    TileType map[mapLength][mapLength];
    int map_id, map_valid;
    XY bomb[maxbomb];
    int exploding_bomb_id;
    int explosion_finished;
    XY explosion_origin;
    int effect_cursor;
    XY effect_pos[mapLength * mapLength];
    int wall_break[mapLength * mapLength];
    int effect_count;
    int last_move_player_id;
    XY last_move_pos;
    CollisionEvent collision_pos[ROOM_MAX_PLAYERS];  
    int collision_count;
    int rank[ROOM_MAX_PLAYERS];
    int rank_received;
    int visible_player;
    int chaos_key;
    int skill_available;
    int skill_using;
    int extra_life;
    int portal_put;
    XY portal;
    int teleport_waiting;
    int teleport_finished;
    XY teleport_from, teleport_to;
    int mybomb[maxbomb];
    int bombcnt;
} ClientState;

void init_client(ClientState *client);

int init_map(ClientState *client);

int valid_character(int id, const ClientState *client);

int valid_id(int id, ClientState *client);

int valid_address(int x, int y);

int valid_player_address(int x, int y, ClientState *client);

int valid_bomb(int id, ClientState *client);

int valid_bomb_address(int x, int y, ClientState *client);

#endif
