#ifndef GAME_PROTOCOL_H
#define GAME_PROTOCOL_H

#include "client_state.h"

void handle_player_event(const char *msg, ClientState *client);

void handle_bomb_event(const char *msg, ClientState *client);

void handle_wall_break(const char *msg, ClientState *client);

void handle_explosion(const char *msg, ClientState *client);

#endif