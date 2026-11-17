#include "unp.h"
#include "client_state.h"

void init_client(ClientState *client) {
    client->state = CLIENT_CONNECTED;
    client->room_id = -1;
    client->is_ready = false;
    client->
}