#ifndef NETWORK_H
#define NETWORK_H

#include <stdio.h>
#include "client_state.h"

#define GAME_SERV_PORT 8888
#define NETWORK_RECV_CAPACITY 4096

typedef struct {
    char buffer[NETWORK_RECV_CAPACITY];
    size_t used;
} NetworkReceiveBuffer;

int connect_to_server(const char *ip);

int network_receive(int sockfd, NetworkReceiveBuffer *recv, ClientState *client);

int network_sent(int sockfd, const char *command);

void xchg_msg(FILE *fp, int sockfd, ClientState *client);

#endif