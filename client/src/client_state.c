#include "unp.h"
#include "client_state.h"

void init_client(ClientState *client) {
    client->state = CLIENT_CONNECTED;
    client->room_id = -1;
    client->player_id = -1;
    client->room_members = 0;
    client->is_ready = 0;
    client->present = 0;
    client->locked_character = 0;
    for (int i = 0; i < MAX_PLAYER; i++) 
        client->character_id[i] = -1;
}