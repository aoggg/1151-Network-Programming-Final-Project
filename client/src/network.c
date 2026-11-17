#include "unp.h"
#include "network.h"
#include "protocol.h"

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

void xchg_msg(FILE *fp, int sockfd, ClientState *client) {
    int maxfdp1;
    fd_set rset;
    char sendline[MAXLINE], recvline[MAXLINE];
    int n;

    FD_ZERO(&rset);

    for (;;) {
        FD_SET(fileno(fp), &rset);
        FD_SET(sockfd, &rset);
        maxfdp1 = max(fileno(fp), sockfd) + 1;
        Select(maxfdp1, &rset, NULL, NULL, NULL);

        if (FD_ISSET(sockfd, &rset)) {
            if ( (n = Read(sockfd, recvline, MAXLINE)) == 0) {
                err_quit("str_cli: server terminated prematurely");
            }

            Write(fileno(stdout), recvline, n);
        }
        
        if (FD_ISSET(fileno(fp), &rset)) {
            if (Fgets(sendline, MAXLINE, fp) == NULL)
                return;
            Writen(sockfd, sendline, strlen(sendline));
        }
    }
}