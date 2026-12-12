#include "output.h"
#include <stdio.h>

void output_error(const char *msg) {
    fprintf(stderr, "[ERROR] %s\n", msg);
}

void output_server_msg(const char *msg) {
    printf("[RECV] %s\n", msg);
}

void output_sent_msg(const char *msg) {
    printf("[SEND] %s\n", msg);
}
