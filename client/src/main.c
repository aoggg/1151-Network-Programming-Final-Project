#include "unp.h"
#include "network.h"
#include "client_gui.h"

int main(int argc, char **argv) {
    if (argc != 2)
        err_quit("usage: %s <IPaddress>", argv[0]);

    int sockfd = connect_to_server(argv[1]);
    int result = run_client_gui(sockfd);
    Close(sockfd);
    return result;
}
