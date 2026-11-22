#include "unp.h"
#include "network.h"
#include "client_state.h"

int main(int argc, char **argv) {
    
    if (argc != 2)
        err_quit("usage: tcpcli <IPaddress>");

    int sockfd = connect_to_server(argv[1]);

    ClientState client;
    
    init_client(&client);
    
    xchg_msg(stdin, sockfd, &client);
    
    Close(sockfd);
    return 0;
}
