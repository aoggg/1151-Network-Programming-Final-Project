#ifndef PROTOCOL_H
#define PROTOCOL_H

#include "client_state.h"

void handle_server_message(const char *msg, ClientState *client);

#endif
