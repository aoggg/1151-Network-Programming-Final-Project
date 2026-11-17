#ifndef CLIENT_STATE_H
#define CLIENT_STATE_H

#include <stdbool.h>

#define MAX_PLAYER 4

typedef enum {
    CLIENT_CONNECTED,
    CLIENT_LOBBY,
    CLIENT_CHARACTER_SELECT,
    CLIENT_GAME_START
} GameState;

typedef struct {
    GameState state;
    int room_id, player_id;
    int room_members;
    bool is_ready[MAX_PLAYER];
    bool present[MAX_PLAYER];
} ClientState;

void init_client(ClientState *client);

#endif