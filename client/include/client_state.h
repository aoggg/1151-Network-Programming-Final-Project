#ifndef CLIENT_STATE_H
#define CLIENT_STATE_H

#include <stdbool.h>

#define MAX_PLAYER 4
#define MAX_CHARACTER 4

typedef enum {
    CLIENT_CONNECTED = -1,
    CLIENT_LOBBY,
    CLIENT_CHARACTER_SELECT,
    CLIENT_GAME_START,
    CLIENT_GAME_END
} GameState;

typedef struct {
    GameState state;
    int room_id, player_id;
    int room_members;
    int is_ready, present;
    int locked_character;
    int character_id[MAX_PLAYER];
} ClientState;

void init_client(ClientState *client);

#endif