#ifndef PROTOCAL_H
#define PROTOCAL_H

#include "client_state.h"

void handle_server_message(const char *msg, ClientState *client);

#endif
