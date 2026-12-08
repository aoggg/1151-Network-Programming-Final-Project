#include "unp.h"
#include "output.h"
#include "common.h"

void output_error(const char *msg) {
    fprintf(stderr, "[ERROR] %s\n", msg);
}

void output_server_msg(const char *msg) {
    printf("[RECV] %s\n", msg);
}

void output_sent_msg(const char *msg) {
    printf("[SEND] %s\n", msg);
}

void output_client_state(ClientState *client) {
    printf("===============\n");
    printf("[state] %d\n", client->state);
    printf("[room]  %d\n", client->room_id);
    printf("[id]    %d\n", client->player_id);
    printf("[player status begin]\n");
    for (int id = 0; id < ROOM_MAX_PLAYERS; id++) {
        if (client->present & (1 << id)) {
            if (client->is_ready & (1 << id))   
                printf("player %d ready, select %d\n", 
                        id, client->character_id[id]);
            else
                printf("player %d, not ready\n", id);
        }
    }
    printf("[player status end]\n");
    printf("===============\n");
}
