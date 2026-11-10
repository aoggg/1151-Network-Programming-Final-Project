#include "network.h"
#include "server.h"

int main(){
    Network net;
    Signal(SIGPIPE, SIG_IGN);
    network_init(&net, 8888);

    server_main(&net);

    network_close(&net);

    return 0;
}