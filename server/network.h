#ifndef NETWORK_H
#define NETWORK_H

#include "unp.h"
#include "common.h"

#define MaxClinet 100
#define BufferSize 1000
typedef struct
{
    char recv_buffer[BufferSize];
    size_t recvlen;
    int fd;
}ClientMessage;

typedef struct
{
    int listen_fd, client_num;
    struct pollfd clients[MaxClinet + Max_room + 1];
    ClientMessage cli_recv[MaxClinet + Max_room + 1];
}Network;

int network_init(Network *net, int port);
void child_reset(Network *net);

int client_to_other_process(Network *net, int connfd);

int client_to_this_process(Network *net, int connfd);

int network_poll(Network *net, int timeout);

int network_close(Network *net);

int network_clild_close(Network *net, int fd);

int sp_to_this_process(Network *net, int connfd, int idx);
#endif