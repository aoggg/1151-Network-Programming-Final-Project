#ifndef CLIENT_STATE_H
#define CLIENT_STATE_H

#include "common.h"

typedef struct {
    State state;
    int room_id, player_id;
    int room_members;
    int is_ready, present;
    int locked_character;
    int character_id[ROOM_MAX_PLAYERS];
    GamePlayer players[ROOM_MAX_PLAYERS];
    TileType map[mapLength][mapLength];
    XY bomb[maxbomb];
} ClientState;

void init_client(ClientState *client);

int init_map(ClientState *client);

int valid_id(int id, ClientState *client);

int valid_address(int x, int y);

int valid_player_address(int id, int x, int y, ClientState *client);

int valid_bomb(int id, ClientState *client);

int valid_bomb_address(int x, int y, ClientState *client);

#endif