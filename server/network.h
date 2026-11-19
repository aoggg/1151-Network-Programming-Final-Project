#ifndef NETWORK_H
#define NETWORK_H

#include "unp.h"
#include "common.h"

#define MaxClinet 4
#define BufferSize 1000
typedef struct
{
    char recv_buffer[BufferSize];
    size_t recvlen;
}ClientMessage;

typedef struct
{
    int listen_fd;
    struct pollfd clients[MaxClinet + 1];
    ClientMessage cli_recv[MaxClinet + 1];
}Network;

int network_init(Network *net, int port);

int network_poll(Network *net, int timeout);

int network_close(Network *net);

#endif