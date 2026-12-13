#ifndef CLIENT_STATE_H
#define CLIENT_STATE_H

#include "common.h"

typedef struct {
    XY pos;
    int player_id;
} CollisionEvent;

typedef struct {
    State state;
    int room_id, player_id;
    int is_ready, present;
    int character_id[ROOM_MAX_PLAYERS];
    GamePlayer players[ROOM_MAX_PLAYERS];
    TileType map[mapLength][mapLength];
    XY bomb[maxbomb];
    int exploding_bomb_id;
    int explosion_finished;
    XY effect_pos[mapLength * mapLength];
    int wall_break[mapLength * mapLength];
    int effect_count;
    int last_move_player_id;
    XY last_move_pos;
    CollisionEvent collision_pos[ROOM_MAX_PLAYERS];  
    int collision_count;
    int rank[ROOM_MAX_PLAYERS];
    int rank_received;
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
