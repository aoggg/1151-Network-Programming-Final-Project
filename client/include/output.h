#ifndef OUTPUT_H
#define OUTPUT_H

#include "client_state.h"

void output_error(const char *msg);

void output_server_msg(const char *msg);

void output_sent_msg(const char *msg);

void output_client_state(ClientState *client);

#endif