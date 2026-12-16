#ifndef SKILL_PROTOCOL_H
#define SKILL_PROTOCOL_H

#include "client_state.h"

void handle_skill_end(ClientState *client);

void handle_skill_cd_end(ClientState *client);

void handle_player_skill_use(const char *msg, ClientState *client);

void handle_player_skill_end(const char *msg, ClientState *client);

void handle_skill_affected(const char *msg, ClientState *client);

void handle_skill_affected_end(const char *msg, ClientState *client);

void handle_passive_skill_use(ClientState *client);

void handle_portal_put_at(const char *msg, ClientState *client);

#endif