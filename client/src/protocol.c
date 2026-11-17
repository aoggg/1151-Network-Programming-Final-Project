#include "unp.h"
#include "client_state.h"
#include "protocol.h"

void handle_ok(const char *msg, ClientState *client) {
    char type[32];

    if (sscanf(msg, "OK %31s", type) != 1) {
        fprintf(stderr, "server message format error\n");
        return;
    }
    
    if (strcmp(type, "ROOM_CREATE") == 0) {
        if (sscanf(msg, "OK ROOM_CREATE %d %d",
            &(client->room_id), &(client->player_id)) != 2) {
                fprintf(stderr, "server message format error\n");
                return;
            }
        
        client->state = CLIENT_LOBBY;
    }

    else if (strcmp(type, "ROOM_JOIN") == 0) {
        if (sscanf(msg, "OK ROOM_JOIN %d %d",
            &(client->room_id), &(client->player_id)) != 2) {
                fprintf(stderr, "server message format error\n");
                return;
            }
        
        client->state = CLIENT_LOBBY;
    }

    else if (strcmp(type, "READY") == 0) {
        client->is_ready[client->player_id] = true;
    }
}

void handle_error(const char *msg) {
    char type[32], detail[32];

    if (sscanf(msg, "ERROR %31s %31s", type, detail) != 2) {
        fprintf(stderr, "server message format error\n");
        return;
    }
    
    if (strcmp(type, "ROOM_JOIN") == 0) {
        if (strcmp(detail, "ROOM_NOT_FOUND") == 0)
            fprintf(stderr, "ROOM: room not existed\n");
        else if (strcmp(detail, "ROOM_FULL") == 0)
            fprintf(stderr, "ROOM: room full\n");
        else
            fprintf(stderr, "ROOM: unknown error\n");
    }

    else if (strcmp(type, "READY") == 0) {
        if (strcmp(detail, "ALREADY_READY") == 0)
            fprintf(stderr, "READY: cannot ready again\n");
        else
            fprintf(stderr, "READY: unknown error\n");
    }
    
    else if (strcmp(type, "COMMAND") == 0) {
        if (strcmp(detail, "ARGUMENT_COUNT") == 0)
            fprintf(stderr, "CMD: sent wrong command\n");
        else
            fprintf(stderr, "CMD: unknown error\n");
    }

    else
        fprintf(stderr, "OTHER: unknown error\n");
}

void handle_room_members(const char *msg, ClientState *client) {

}

void handle_state_change(const char *msg, ClientState *client) {
    int room_id, count, offset;
    bool present[MAX_PLAYER] = {false}

    // if (sscanf(msg, "ROOM_MEMBERS %d %d%n", &room_id, &count, &offset) != 2 || coumt < 
}

void handle_server_message(const char *msg, ClientState *client) {
    char type[32];

    if (sscanf(msg, "%31s", type) != 1)
        err_quit("server message error");

    if (strcmp(type, "OK") == 0) {
        handle_ok(msg, client);
    }
    else if (strcmp(type, "ERROR") == 0) {
        handle_error(msg);
    }
    else if (strcmp(type, "ROOM_MEMBERS") == 0) {
        handle_room_members(msg, client);
    }
    else if (strcmp(type, "STATE_CHANGE_TO") == 0) {

    }
}