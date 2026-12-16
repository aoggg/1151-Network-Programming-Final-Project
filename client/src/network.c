#include "unp.h"
#include "network.h"
#include "protocol.h"
#include "output.h"
#include "gui_entry.h"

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

static int process_buffer_lines(NetworkReceiveBuffer *recv, ClientState *client) {
    int processed = 0;
    char *newline;

    while ( (newline = memchr(recv->buffer, '\n', recv->used)) != NULL) {
        size_t len = (size_t)(newline - recv->buffer);
        recv->buffer[len] = '\0';
        handle_server_message(recv->buffer, client);

        size_t consumed = len + 1;
        recv->used -= consumed;
        memmove(recv->buffer, recv->buffer + consumed, recv->used);
        processed = 1;

        if (client->explosion_finished || client->teleport_finished) break;
    }
    
    return processed;
}

static int network_receive(int sockfd, NetworkReceiveBuffer *recv, ClientState *client) {
    int n;
    size_t available = sizeof(recv->buffer) - 1 - recv->used;

    if (available == 0) {
        output_error("too many server msg!");
        return -1;
    }

    do {
        n = read(sockfd, recv->buffer + recv->used, available);
    } while (n < 0 && errno == EINTR);

    if (n < 0) {
        output_error(strerror(errno));
        return -1;
    }

    if (n == 0) {
        output_error("server disconnected");
        return n;
    }

    recv->used += n;

    process_buffer_lines(recv, client); 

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

void action_fn(int sockfd, int action, int value) {
    char command[MAXLINE];
    if (action == GUI_INTENT_CREATE_ROOM)
        sprintf(command, "ROOM_CREATE\n");
    else if (action == GUI_INTENT_JOIN_ROOM)
        sprintf(command, "ROOM_JOIN %d\n", value);
    else if (action == GUI_INTENT_LEAVE_ROOM)
        sprintf(command, "ROOM_LEAVE\n");
    else if (action == GUI_INTENT_READY)
        sprintf(command, "READY\n");
    else if (action == GUI_INTENT_UNREADY)
        sprintf(command, "UNREADY\n");
    else if (action == GUI_INTENT_CONFIRM_CHARACTER)
        sprintf(command, "SELECT %d\n", value);
    else if (action == GUI_INTENT_CANCEL_CHARACTER)
        sprintf(command, "UNSELECT\n");
    else if (action == GUI_INTENT_MOVE_INPUT)
        sprintf(command, "MOVE %d\n", value);
    else if (action == GUI_INTENT_PUT_BOMB)
        sprintf(command, "PUT_BOMB\n");
    else if (action == GUI_INTENT_BACK_TO_ROOM)
        sprintf(command, "RETURN\n");
    else if (action == GUI_INTENT_USE_SKILL)
        sprintf(command, "SKILL\n");
    else return;

    network_sent(sockfd, command);
}

int network_poll(int sockfd, NetworkReceiveBuffer *recv,
                 ClientState *client) {

    if (process_buffer_lines(recv, client)) return 1;
    
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(sockfd, &readfds);

    struct timeval timeout = {0, 0};
    int ready = select(sockfd + 1, &readfds, NULL, NULL, &timeout);

    if (ready < 0) return errno == EINTR ? 1 : -1;
    if (ready == 0) return 1;

    int n = network_receive(sockfd, recv, client);
    if (n <= 0) return n;

    return 1;
}
