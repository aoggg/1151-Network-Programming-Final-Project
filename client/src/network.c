#include "unp.h"
#include "network.h"
#include "protocol.h"
#include "output.h"

int connect_to_server(const char *ip) {
    struct sockaddr_in servaddr;

    int sockfd = Socket(AF_INET, SOCK_STREAM, 0);
    bzero(&servaddr, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_port = htons(GAME_SERV_PORT);
    Inet_pton(AF_INET, ip, &servaddr.sin_addr);

    Connect(sockfd, (SA *) &servaddr, sizeof(servaddr));

    return sockfd;
}

int network_receive(int sockfd, NetworkReceiveBuffer *recv, ClientState *client) {
    int n;
    size_t available = sizeof(recv->buffer) - 1 - recv->used;

    if (available == 0) {
        output_error("too many server msg!");
        return -1;
    }

    if ( (n = Read(sockfd, recv->buffer + recv->used, available)) == 0) {
        output_error("server disconnected");
        return n;
    }

    recv->used += n;

    char *newline;
    while ( (newline = memchr(recv->buffer, '\n',
            recv->used)) != NULL) {
        size_t len = (size_t) (newline - recv->buffer);
        recv->buffer[len] = '\0';
        
        handle_server_message(recv->buffer, client);

        size_t consumed = len + 1;
        recv->used -= consumed;
        memmove(recv->buffer, recv->buffer + consumed, recv->used);
    }

    return n;
}

int network_sent(int sockfd, const char *command) {
    if (writen(sockfd, command, strlen(command)) == -1) {
        output_error("send command failed");
        return -1;
    }

    output_sent_msg(command);
    return 0;
}

void xchg_msg(FILE *fp, int sockfd, ClientState *client) {
    int maxfdp1;
    fd_set rset;
    char sendline[MAXLINE];
    NetworkReceiveBuffer recv = {0};
    int n;

    FD_ZERO(&rset);

    for (;;) {
        FD_SET(fileno(fp), &rset);
        FD_SET(sockfd, &rset);
        maxfdp1 = max(fileno(fp), sockfd) + 1;
        Select(maxfdp1, &rset, NULL, NULL, NULL);

        if (FD_ISSET(sockfd, &rset)) {
            if ( (n = network_receive(sockfd, &recv, client)) <= 0) return;
        }
        
        if (FD_ISSET(fileno(fp), &rset)) {
            if (Fgets(sendline, MAXLINE, fp) == NULL)
                return;
            if (network_sent(sockfd, sendline) < 0) return;
        }
    }
}