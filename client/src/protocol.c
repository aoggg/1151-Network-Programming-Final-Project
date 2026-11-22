#include "unp.h"
#include "client_state.h"
#include "protocol.h"
#include "output.h"

void handle_ok(const char *msg, ClientState *client) {
    char type[32];

    if (sscanf(msg, "OK %31s", type) != 1) {
        output_error("OK: invalid format");
        return;
    }
    
    if (strcmp(type, "ROOM_CREATE") == 0) {
        if (sscanf(msg, "OK ROOM_CREATE %d %d",
            &(client->room_id), &(client->player_id)) != 2) {
                output_error("ROOM_CREATE: invalid format");
                return;
            }
        
        client->state = CLIENT_LOBBY;
    }

    else if (strcmp(type, "ROOM_JOIN") == 0) {
        if (sscanf(msg, "OK ROOM_JOIN %d %d",
            &(client->room_id), &(client->player_id)) != 2) {
                output_error("ROOM_JOIN: invalid format");
                return;
            }
        
        client->state = CLIENT_LOBBY;
    }

    else if (strcmp(type, "READY") == 0) {
        client->is_ready |= (1 << client->player_id);
    }
}

void handle_error(const char *msg) {
    char type[32], detail[32];

    if (sscanf(msg, "ERROR %31s %31s", type, detail) != 2) {
        output_error("ERROR: invalid format");
        return;
    }
    
    if (strcmp(type, "ROOM_JOIN") == 0) {
        if (strcmp(detail, "ROOM_NOT_FOUND") == 0)
            output_error("ROOM: room not existed");
        else if (strcmp(detail, "ROOM_FULL") == 0)
            output_error("ROOM: room full");
        else
            output_error("ROOM: unknown error");
    }

    else if (strcmp(type, "READY") == 0) {
        if (strcmp(detail, "ALREADY_READY") == 0)
            output_error("READY: cannot ready again");
        else
            output_error("READY: unknown error");
    }
    
    else if (strcmp(type, "COMMAND") == 0) {
        if (strcmp(detail, "ARGUMENT_COUNT") == 0)
            output_error("CMD: sent wrong command");
        else
            output_error("CMD: unknown error");
    }

    else
        output_error("OTHER: unknown error");
}

void handle_room_members(const char *msg, ClientState *client) {
    int room_id, count, offset;
    int present = 0;

    if (sscanf(msg, "ROOM_MEMBERS %d %d%n", &room_id, &count,
        &offset) != 2 || count < 0 || count > MAX_PLAYER) {
            output_error("ROOM_MEMBERS: invalid format");
            return;
    }

    if (room_id != client->room_id) {
        output_error("ROOM_MEMBERS: not info of the room");
        return;
    }

    const char *cursor = msg + offset;
    
    for (int i = 0; i < count; i++) {
        int id, consumed;
        if (sscanf(cursor, " %d %n", &id, &consumed) != 1) {
            output_error("ROOM_MEMBERS: invalid format");
            return;
        }
        if (id < 0 || id >= MAX_PLAYER) {
            output_error("ROOM_MEMBERS: invalid member id");
            return;
        }
        if (present & (1 << id)) {
            output_error("ROOM_MEMBERS: repeat member id");
            return;
        }

        present |= 1 << id;
        cursor += consumed;
    }

    client->present = present;
    client->is_ready = client->is_ready & present;
    client->room_members = count;
}

void handle_state_change(const char *msg, ClientState *client) {
    int state;

    if (sscanf(msg, "STATE_CHANGE_TO %d", &state) != 1 ||
        state < CLIENT_LOBBY || state > CLIENT_GAME_END) {
        output_error("STATE_CHANGE: invalid format");
        return;
    }
    
    client->state = state;
}

void handle_player_selected(const char *msg, ClientState *client) {
    int player_id, character_id, locked;
    
    if (sscanf(msg, "PLAYER_SELECTED %d %d %d", 
        &player_id, &character_id, &locked) != 3) {
            output_error("PLAYER_SELECTED: invalid format");
            return;
    }
    
    if (character_id < 0 || character_id >= MAX_CHARACTER) {
        output_error("PLAYER_SELECTED: invalid character id");
        return;
    }

    if (player_id < 0 || player_id >= MAX_PLAYER) {
        output_error("PLAYER_SELECTED: invalid player id");
        return;
    }

    if (!(client->present & (1 << player_id))) {
        output_error("PLAYER_SELECTED: player not exist");
        return;
    }

    if (locked) {
        client->character_id[player_id] = character_id;
        client->locked_character |= (1 << character_id);
    }
    else {
        client->character_id[player_id] = -1;
        client->locked_character &= ~(1 << character_id);
    }
}

void handle_player_ready(const char *msg, ClientState *client) {
    int player_id, ready;

    if (sscanf(msg, "PLAYER_READY %d %d", &player_id, &ready) != 2) {
        output_error("PLAYER_READY: invalid format");
        return;
    }

    if (player_id < 0 || player_id >= MAX_PLAYER) {
        output_error("PLAYER_READY: invalid player_id");
        return;
    }
    if (! (client->present & (1 << player_id))) {
        output_error("PLAYER_READY: player not exist");
        return;
    }
    if (ready)
        client->is_ready |= 1 << player_id;
    else 
        client->is_ready &= ~(1 << player_id);
}

void handle_server_message(const char *msg, ClientState *client) {
    output_server_msg(msg);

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
        handle_state_change(msg, client);
    }
    else if (strcmp(type, "PLAYER_SELECTED") == 0) {
        handle_player_selected(msg, client);
    }
    else if (strcmp(type, "PLAYER_READY") == 0) {
        handle_player_ready(msg, client);
    }

    output_client_state(client);
}