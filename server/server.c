#include "server.h"

#include "protocol.h"
#include "room.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    int fd;
    int room_id;
} ClientSession;

static const char *command_name(ProtocolCommandType type)
{
    switch (type) {
    case PROTOCOL_COMMAND_ROOM_CREATE: return "ROOM_CREATE";
    case PROTOCOL_COMMAND_ROOM_JOIN: return "ROOM_JOIN";
    case PROTOCOL_COMMAND_ROOM_LEAVE: return "ROOM_LEAVE";
    case PROTOCOL_COMMAND_READY: return "READY";
    case PROTOCOL_COMMAND_SELECT: return "SELECT";
    }
    return "UNKNOWN";
}

static int send_message(int fd, const char *message, size_t length)
{
    if (fd < 0 || message == NULL)
        return -1;
    if (writen(fd, message, length) < 0) {
        err_ret("send to client fd %d failed", fd);
        return -1;
    }
    return 0;
}

static int client_id_from_fd(const ClientSession *sessions, int fd)
{
    for (int i = 1; i <= MaxClinet; i++)
        if (sessions[i].fd == fd)
            return i;
    return -1;
}

static void broadcast_room_members(int room_id, const ClientSession *sessions)
{
    int fds[PROTOCOL_MAX_MEMBERS];
    int member_ids[PROTOCOL_MAX_MEMBERS];
    char message[BufferSize];
    int member_count = room_get_clients(room_id, fds);
    int length;

    if (member_count < 0)
        return;
    for (int i = 0; i < member_count; i++)
        member_ids[i] = client_id_from_fd(sessions, fds[i]);
    length = protocol_format_room_members(message, sizeof(message), room_id,
                                          member_ids, (size_t)member_count);
    if (length < 0) {
        fprintf(stderr, "failed to format room %d member snapshot\n", room_id);
        return;
    }
    for (int i = 0; i < member_count; i++)
        send_message(fds[i], message, (size_t)length);
}

static void send_error(int fd, const char *request, const char *error_code)
{
    char message[BufferSize];
    int length = protocol_format_error(message, sizeof(message), request, error_code);
    if (length >= 0)
        send_message(fd, message, (size_t)length);
}

static void send_ok(int fd, const char *request, int include_value, int value)
{
    char message[BufferSize];
    int length = protocol_format_ok(message, sizeof(message), request,
                                    include_value, value);
    if (length >= 0)
        send_message(fd, message, (size_t)length);
}

static const char *room_join_error(int result)
{
    switch (result) {
    case -3: return "INVALID_ROOM_ID";
    case -2: return "ROOM_NOT_JOINABLE";
    case -1: return "ROOM_NOT_FOUND";
    case -10: return "ROOM_FULL";
    default: return "ROOM_ERROR";
    }
}

static void handle_command(ClientSession *sessions, int client_id,
                           const ProtocolCommand *command)
{
    ClientSession *session = &sessions[client_id];
    int result;
    int room_id;

    switch (command->type) {
    case PROTOCOL_COMMAND_ROOM_CREATE:
        if (session->room_id >= 0) {
            send_error(session->fd, "ROOM_CREATE", "ALREADY_IN_ROOM");
            return;
        }
        room_id = room_init(session->fd);
        if (room_id < 0) {
            send_error(session->fd, "ROOM_CREATE", "NO_ROOM_SLOT");
            return;
        }
        session->room_id = room_id;
        send_ok(session->fd, "ROOM_CREATE", 1, room_id);
        broadcast_room_members(room_id, sessions);
        return;
    case PROTOCOL_COMMAND_ROOM_JOIN:
        if (session->room_id >= 0) {
            send_error(session->fd, "ROOM_JOIN", "ALREADY_IN_ROOM");
            return;
        }
        result = room_join(command->room_id, session->fd);
        if (result < 0) {
            send_error(session->fd, "ROOM_JOIN", room_join_error(result));
            return;
        }
        session->room_id = command->room_id;
        send_ok(session->fd, "ROOM_JOIN", 1, command->room_id);
        broadcast_room_members(command->room_id, sessions);
        return;
    case PROTOCOL_COMMAND_ROOM_LEAVE:
        if (session->room_id < 0) {
            send_error(session->fd, "ROOM_LEAVE", "NOT_IN_ROOM");
            return;
        }
        room_id = session->room_id;
        result = room_leave(room_id, session->fd);
        if (result < 0) {
            send_error(session->fd, "ROOM_LEAVE", "ROOM_ERROR");
            return;
        }
        session->room_id = -1;
        send_ok(session->fd, "ROOM_LEAVE", 1, room_id);
        broadcast_room_members(room_id, sessions);
        return;
    case PROTOCOL_COMMAND_READY:
    case PROTOCOL_COMMAND_SELECT:
        send_error(session->fd, command_name(command->type), "NOT_IMPLEMENTED");
        return;
    }
}

static void remove_disconnected_session(ClientSession *sessions, int client_id)
{
    ClientSession *session = &sessions[client_id];
    int room_id;

    if (session->fd < 0)
        return;
    room_id = session->room_id;
    if (room_id >= 0)
        room_leave(room_id, session->fd);
    session->fd = -1;
    session->room_id = -1;
    if (room_id >= 0)
        broadcast_room_members(room_id, sessions);
}

static void synchronize_sessions(Network *net, ClientSession *sessions)
{
    for (int i = 1; i <= MaxClinet; i++) {
        int current_fd = net->clients[i].fd;
        if (sessions[i].fd == current_fd)
            continue;
        remove_disconnected_session(sessions, i);
        if (current_fd >= 0) {
            sessions[i].fd = current_fd;
            sessions[i].room_id = -1;
            printf("client slot %d mapped to fd %d\n", i, current_fd);
        }
    }
}

int server_main(Network *net)
{
    ClientSession sessions[MaxClinet + 1];

    for (int i = 0; i <= MaxClinet; i++) {
        sessions[i].fd = -1;
        sessions[i].room_id = -1;
    }
    while (network_poll(net, 60) >= 0) {
        synchronize_sessions(net, sessions);
        for (int i = 1; i <= MaxClinet; i++) {
            if (net->clients[i].fd < 0)
                continue;
            while (1) {
                char *newline;
                char message[BufferSize];
                size_t length;
                size_t remaining;
                ProtocolCommand command;
                ProtocolParseResult parse_result;

                newline = memchr(net->cli_recv[i].recv_buffer, '\n',
                                 net->cli_recv[i].recvlen);
                if (newline == NULL)
                    break;
                length = (size_t)(newline - net->cli_recv[i].recv_buffer);
                memcpy(message, net->cli_recv[i].recv_buffer, length);
                message[length] = '\0';
                remaining = net->cli_recv[i].recvlen - (length + 1);
                memmove(net->cli_recv[i].recv_buffer, newline + 1, remaining);
                net->cli_recv[i].recv_buffer[remaining] = '\0';
                net->cli_recv[i].recvlen = remaining;

                parse_result = protocol_parse(message, length, &command);
                if (parse_result != PROTOCOL_PARSE_OK) {
                    printf("invalid command from client %d: %s\n", i,
                           protocol_parse_result_name(parse_result));
                    send_error(sessions[i].fd, "COMMAND",
                               protocol_parse_result_name(parse_result));
                    continue;
                }
                printf("client %d command: %s\n", i, command_name(command.type));
                handle_command(sessions, i, &command);
            }
        }
    }
    for (int i = 1; i <= MaxClinet; i++)
        remove_disconnected_session(sessions, i);
    return 0;
}
