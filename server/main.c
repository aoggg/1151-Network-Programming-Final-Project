#include "network.h"
#include "server.h"
#include <stdlib.h>

static void sig_chld(int signo)
{
    (void)signo;
    int saved = errno;                       
    while (waitpid(-1, NULL, WNOHANG) > 0);
    errno = saved;
}

int main(){
    Network net;

    Signal(SIGPIPE, SIG_IGN);
    Signal(SIGCHLD, sig_chld);

    network_init(&net, 8888);

    srand((unsigned int)time(NULL));
    server_main(&net);

    network_close(&net);

    return 0;
}