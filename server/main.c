#include <network.h>

int main(){
    Network net;

    network_init(&net, 8888);
    
    while(network_poll(&net, 60) >= 0){
        
    }
    network_close(&net);

    return 0;
}