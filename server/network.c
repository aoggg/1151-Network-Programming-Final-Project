#include "unp.h"
#include "network.h"
#include <string.h>
int network_init(Network *net, int port)
{
	
	struct sockaddr_in servaddr;

    net->listen_fd = -1;

    for(int i = 1; i <= MaxClinet; i++){
        net -> clients[i].fd = -1;
        net -> cli_recv[i].recvlen = 0;
    }

	net -> listen_fd = Socket(AF_INET, SOCK_STREAM, 0);
    net->clients[0].fd = net->listen_fd;
    net->clients[0].events = POLLRDNORM;	bzero(&servaddr, sizeof(servaddr));
	servaddr.sin_family      = AF_INET;
	servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
	servaddr.sin_port        = htons(port);

	Bind(net -> listen_fd , (SA *) &servaddr, sizeof(servaddr));

	Listen(net -> listen_fd , LISTENQ);
    
    return 1;
}

int network_client_accept(Network *net){
    int					connfd;
	socklen_t			clilen;
	struct sockaddr_in	cliaddr;

    clilen = sizeof(cliaddr);
	connfd = Accept(net->listen_fd, (SA *) &cliaddr, &clilen);

    for(int i = 1; i <= MaxClinet; i++){
        if(net->clients[i].fd == -1){
            printf("client %d join\n", i);
            net->clients[i].fd = connfd;
            net->cli_recv[i].recvlen = 0;
            net -> clients[i].events = POLLRDNORM;
            return 0;
        }
    }

    printf("server full\n");
    Close(connfd);
    return -1;
}


int network_client_close(Network *net, int connfd){
    
	for(int i = 1; i <= MaxClinet; i++){
        if(net->clients[i].fd == connfd){
            const char *msg = "CLINET_CLOSE\n";
            send(connfd, msg, strlen(msg), MSG_NOSIGNAL);
            Close(connfd);
            net->clients[i].fd = -1;
            net->cli_recv[i].recvlen = 0;
            return 0;
        }
    }
    return -1;
}

int network_poll(Network *net, int timeout){
    
    int nready = Poll(net -> clients, MaxClinet+1, timeout);
    if(!nready) return 0;
    if (net -> clients[0].revents & POLLRDNORM) {	/* new client connection */
        if(network_client_accept(net) < 0){
            
        }

        if (--nready <= 0)
            return 0;				/* no more readable descriptors */
    }

    int sockfd;
    char				buf[MAXLINE];
    ssize_t				n;
    for (int i = 1; i <= MaxClinet; i++) {	/* check all clients for data */
        if ((sockfd = net -> clients[i].fd)  < 0)
            continue;
        if (net -> clients[i].revents & (POLLRDNORM | POLLERR)) {
            if ( (n = read(sockfd, buf, MAXLINE)) < 0) {
                if (errno == ECONNRESET) {
                        /*4connection reset by client */

                    Close(sockfd);
                    net -> clients[i].fd = -1;
                } else
                    err_sys("read error");
            } else if (n == 0) {
                    /*4connection closed by client */
                network_client_close(net, sockfd);
            } else{
                Writen(sockfd, buf, n);
                printf("client %d sent: %.*s\n", i, (int)n, buf);
            }
            if (--nready <= 0)
                break;				/* no more readable descriptors */
        }
    }
    return 1;
}

int network_close(Network *net){
    for(int i = 1; i <= MaxClinet; i++){
        if(net->clients[i].fd!=-1){
            close(net->clients[i].fd);
            net->clients[i].fd = -1;
        }
    }
    printf("server closed\n");
    close(net->listen_fd);
    net->listen_fd = -1;
    return 1;
}
