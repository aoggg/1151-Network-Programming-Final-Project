#ifndef NETWORK_H
#define NETWORK_H

#include <stdio.h>
#include "client_state.h"

#define GAME_SERV_PORT 8888

int connect_to_server(const char *ip);

void xchg_msg(FILE *fp, int sockfd, ClientState *client);

#endif