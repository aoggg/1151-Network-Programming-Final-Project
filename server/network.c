#include "unp.h"
#include "network.h"
#include <string.h>
int network_init(Network *net, int port)
{
	struct sockaddr_in servaddr;

    memset(net, 0, sizeof(*net));

    net->listen_fd = -1;

    for (int i = 0; i <= MaxClinet + Max_room; i++) {
        net->clients[i].fd = -1;
    }
	net -> listen_fd = Socket(AF_INET, SOCK_STREAM, 0);
    net->clients[0].fd = net->listen_fd;
    net->clients[0].events = POLLRDNORM;	bzero(&servaddr, sizeof(servaddr));
	servaddr.sin_family      = AF_INET;
	servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
	servaddr.sin_port        = htons(port);

    int opt = 1;
    if (setsockopt(net -> listen_fd , SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt(SO_REUSEADDR) failed");
        close(net -> listen_fd);
        exit(1);
    }

	Bind(net -> listen_fd , (SA *) &servaddr, sizeof(servaddr));

	Listen(net -> listen_fd , LISTENQ);
    
    net->client_num = 0;
    return 1;
}

int network_client_accept(Network *net){
    int					connfd;
	socklen_t			clilen;
	struct sockaddr_in	cliaddr;

    clilen = sizeof(cliaddr);
	connfd = Accept(net->listen_fd, (SA *) &cliaddr, &clilen);

    if(net->client_num == MaxClinet){
        printf("server full\n");
        char sendline[MAXLINE] = "SERVER_FULL\n";
        writen(connfd, sendline, strlen(sendline));
        Close(connfd);
        return -1;
    }    

    for(int i = 1; i <= MaxClinet; i++){
        if(net->clients[i].fd == -1){
            printf("client %d join\n", i);
            net->clients[i].fd = connfd;
            net->clients[i].events = POLLRDNORM;
            net->clients[i].revents = 0;
            net->cli_recv[i].recvlen = 0;
            net->client_num +=1;
            return 0;
        }
    }

    printf("unexpect error\n");
    char sendline[MAXLINE] = "SERVER_ERROR\n";
    writen(connfd, sendline, strlen(sendline));
    Close(connfd);
    return -1;
    return -1;
}


static int network_client_close(Network *net, int connfd)
{
    if (connfd < 0)
        return -1;

    for (int i = 1; i <= MaxClinet; i++) {
        if (net->clients[i].fd == connfd) {
            if (close(connfd) < 0)
                err_ret("close client %d error", i);

            net->clients[i].fd = -1;
            net->clients[i].events = 0;
            net->clients[i].revents = 0;
            net->cli_recv[i].recvlen = 0;
            net->cli_recv[i].recv_buffer[0] = '\0';
            net->client_num-=1;
            printf("client %d disconnected\n", i);
            return 0;
        }
    }

    return -1;
}


int network_clild_close(Network *net, int fd){
    if (fd < 0)
        return -1;

    for (int i = MaxClinet + 1; i <= MaxClinet + Max_room; i++) {
        if (net->clients[i].fd == fd) {
            if (close(fd) < 0)
                err_ret("child close %d error", i);

            net->clients[i].fd = -1;
            net->clients[i].events = 0;
            net->clients[i].revents = 0;
            net->cli_recv[i].recvlen = 0;
            net->cli_recv[i].recv_buffer[0] = '\0';

            printf("child %d closed\n", i);
            return 0;
        }
    }

    return -1;
}

int client_to_other_process(Network *net, int connfd){
    if (connfd < 0)
        return -1;

    for (int i = 1; i <= MaxClinet; i++) {
        if (net->clients[i].fd == connfd) {
            if (close(connfd) < 0)
                err_ret("close client %d error", i);

            net->clients[i].fd = -1;
            net->clients[i].events = 0;
            net->clients[i].revents = 0;
            net->cli_recv[i].recvlen = 0;
            net->cli_recv[i].recv_buffer[0] = '\0';

            printf("client %d disconnected\n", i);
            return 0;
        }
    }

    return -1;
}

int client_to_this_process(Network *net, int connfd){
    if (connfd < 0)
        return -1;

    for(int i = 1; i <= MaxClinet; i++){
        if(net->clients[i].fd == -1){
            printf("client %d join\n", i);
            net->clients[i].fd = connfd;
            net->clients[i].events = POLLRDNORM;
            net->clients[i].revents = 0;
            net->cli_recv[i].recvlen = 0;
            net->cli_recv[i].recv_buffer[0] = '\0';

            return i;
        }
    }

    return -1;
}

int sp_to_this_process(Network *net, int connfd, int idx){
    if (connfd < 0)
        return -1;
    int i = MaxClinet + 1 + idx;

    net->clients[i].fd = connfd;
    net->clients[i].events = POLLRDNORM;
    net->clients[i].revents = 0;
    net->cli_recv[i].recvlen = 0;
    return 0;

}

void child_reset(Network *net){
    for (int i = 0; i <= MaxClinet + Max_room; i++) {
        if (net->clients[i].fd >= 0)
            close(net->clients[i].fd);
        net->clients[i].fd = -1;
        net->clients[i].events = 0;
        net->clients[i].revents = 0;
        net->cli_recv[i].recvlen = 0;
        net->cli_recv[i].recv_buffer[0] = '\0';
    }
    net->listen_fd = -1;
    net->client_num = 0;
}



int network_poll(Network *net, int timeout){
    
    int nready = poll(net -> clients, MaxClinet+Max_room+1, timeout);
    
    if (nready < 0) {
        if (errno == EINTR)
            return 0;

        err_ret("poll error");
        return -1;
    }

    if (nready == 0)
        return 1;
        
    if ((net -> clients[0].fd >= 0) &&(net -> clients[0].revents & POLLRDNORM)) {	/* new client connection */
        if(network_client_accept(net) < 0){
            
        }

        if (--nready <= 0)
            return 1;				/* no more readable descriptors */
    }

    int sockfd;
    char				buf[MAXLINE];
    ssize_t				n;
    for (int i = 1; i <= MaxClinet; i++) {	/* check all clients for data */
        if ((sockfd = net -> clients[i].fd)  < 0)
            continue;
        
        if(net -> clients[i].revents & (POLLNVAL)){
                
            net->clients[i].fd = -1;
            net->clients[i].events = 0;
            net->clients[i].revents = 0;
            net->cli_recv[i].recvlen = 0;
            net->cli_recv[i].recv_buffer[0] = '\0';

            printf("client %d disconnected\n", i);
            
        }
        else if(net -> clients[i].revents & (POLLERR)){
            network_client_close(net, sockfd);
        }
        else if (net -> clients[i].revents & (POLLRDNORM | POLLHUP)) {
            do {
                n = read(sockfd, buf, sizeof(buf) - 1);
            } while (n < 0 && errno == EINTR);

            if (n < 0) {
                if (errno != EAGAIN && errno != EWOULDBLOCK) {
                    err_ret("read client %d error", i);
                    network_client_close(net, sockfd);
                }
            } else if (n == 0) {
                network_client_close(net, sockfd);
            } else {
                buf[n] = '\0';
                
                printf("client %d sent: %s\n", i, buf);
                if(net->cli_recv[i].recvlen + n + 1 > BufferSize){
                    printf("buffer overflow");
                }
                else{
                    strcat(net->cli_recv[i].recv_buffer, buf);
                    
                    net->cli_recv[i].recvlen = strlen(net->cli_recv[i].recv_buffer);
                }
                
            }
			/* no more readable descriptors */
        }
        else{
            nready++;
        }
        if (--nready <= 0)
            break;	
        
    }
    for (int i = MaxClinet + 1; i <= MaxClinet + Max_room; i++) {	/* check all clients for data */
        if ((sockfd = net -> clients[i].fd)  < 0)
            continue;
        
        if(net -> clients[i].revents & (POLLNVAL)){
                
            net->clients[i].fd = -1;
            net->clients[i].events = 0;
            net->clients[i].revents = 0;
            net->cli_recv[i].recvlen = 0;
            net->cli_recv[i].recv_buffer[0] = '\0';

            printf("child %d disconnected\n", i);
            
        }
        else if(net -> clients[i].revents & (POLLERR)){
            network_clild_close(net, sockfd);
        }
        else if (net -> clients[i].revents & (POLLRDNORM | POLLHUP)) {
            n = read_fd(sockfd, buf, sizeof(buf) - 1, &net->cli_recv[i].fd);

            if (n < 0) {
                if (errno != EAGAIN && errno != EWOULDBLOCK) {
                    err_ret("read client %d error", i);
                    network_clild_close(net, sockfd);
                }
            } else if (n == 0) {
                network_clild_close(net, sockfd);
            } else {
                buf[n] = '\0';
                
                printf("sent: %s\n", buf);
                if(n + 1 > BufferSize){
                    printf("buffer overflow");
                }
                else{
                    strcpy(net->cli_recv[i].recv_buffer, buf);
                    
                    net->cli_recv[i].recvlen = n;
                }
                
            }
			/* no more readable descriptors */
        }
        else{
            nready++;
        }
        if (--nready <= 0)
            break;	
        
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
