#include "server.h"

#include <stdio.h>
#include <string.h>

int socket_pair[Max_room][2], room_mapping[Max_room];
int room_num = 0, client_num = 0;
typedef struct {
    int fd;
    int room_id;
} ClientSession;

typedef struct {
    int fd[4];
    int room_id, socket_pair_idx, room_created;
    pid_t parent_pid;
} ChildInfo;

typedef enum {
    ROOM_BROADCAST_MEMBERS,
    ROOM_BROADCAST_READY,
    ROOM_BROADCAST_SELECTED, 
    ROOM_BROADCAST_STATE_CHANGE, 
    ROOM_BROADCAST_RETURN_MEMBERS, 
    ROOM_BROADCAST_MAP
} RoomBroadcastType;

int is_main = 1;
int pending_room[MaxClinet + 1];
int waiting_create[MaxClinet + 1];
typedef enum {
    GAME_BROADCAST_MOVE,
    GAME_BROADCAST_USESKILL,
    GAME_BROADCAST_SKILL_END,
    GAME_BROADCAST_BOMBPUT, 
    GAME_BROADCAST_PLAYER_HIT,
    GAME_BROADCAST_DIZZY_RECOVER, 
    GAME_BROADCAST_WALL_BREAK,
    GAME_BROADCAST_PLAYER_DIE, 
    GAME_BROADCAST_BOMB_EXPLODE, 
    GAME_BROADCAST_BOMB_EXPLODE_END,
    GAME_BROADCAST_BOMB_EXPLODE_AT,
    GAME_BROADCAST_PLAYER_WIN, 
    GAME_BROADCAST_DRAW, 
    GAME_BROADCAST_RANK, 
    GAME_BROADCAST_SKILL_AFFECTED,
    GAME_BROADCAST_SKILL_AFFECTED_END

} GameBroadcastType;

static const char *command_name(ProtocolCommandType type)
{
    switch (type) {
    case PROTOCOL_COMMAND_ROOM_CREATE: return "ROOM_CREATE";
    case PROTOCOL_COMMAND_ROOM_JOIN: return "ROOM_JOIN";
    case PROTOCOL_COMMAND_ROOM_LEAVE: return "ROOM_LEAVE";
    case PROTOCOL_COMMAND_READY: return "READY";
    case PROTOCOL_COMMAND_SELECT: return "SELECT";
    case PROTOCOL_COMMAND_SKILL: return "SKILL";
    case PROTOCOL_COMMAND_PUT_BOMB: return "PUTBOMB";
    case PROTOCOL_COMMAND_MOVE: return "MOVE";
    case PROTOCOL_COMMAND_UNREADY: return "UNREADY";
    case PROTOCOL_COMMAND_UNSELECT: return "UNSELECT";
    case PROTOCOL_COMMAND_RETURN: return "RETURN";

    }
    return "UNKNOWN";
}

static int send_message(int fd, const char *message, size_t length)
{
    if (fd < 0 || fd == robot_fd || message == NULL)
        return -1;
    if (writen(fd, message, length) < 0) {
        err_ret("send to client fd %d failed", fd);
        return -1;
    }
    return 0;
}

static void share_roomate_status(int room_id, int type, int actor_fd, int value){
    int fds[PROTOCOL_MAX_MEMBERS];
    int member_ids[PROTOCOL_MAX_MEMBERS];
    char message[BufferSize];
    int member_count = room_get_clients(fds);
    int actor_id = -1;
    int length = -1;    
    (void)type;
    if (member_count < 0)
        return;
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++){
        member_ids[i] = room_get_member_id(fds[i]);
    }
    if (actor_fd >= 0)
        actor_id = room_get_member_id(actor_fd);

    for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(member_ids[i] < 0) continue;
        if(member_ids[i] != actor_id){
            int ready = room_get_player_ready(fds[i]);

            
            if(ready == 1) {
                length = protocol_format_player_ready(message, sizeof(message),
                                                  member_ids[i], value);
                send_message(actor_fd, message, (size_t)length);
            }
        }
    }

    return;
}

static void broadcast_room_event(int room_id,
                                 RoomBroadcastType type,
                                 int actor_fd, int value, int extra_value)
{
    int fds[PROTOCOL_MAX_MEMBERS];
    int member_ids[PROTOCOL_MAX_MEMBERS];
    char message[BufferSize];
    int member_count = room_get_clients(fds);
    int actor_id = -1;
    int length = -1;

    if (member_count < 0)
        return;
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(type == ROOM_BROADCAST_STATE_CHANGE) member_ids[i] = room_get_member_id(fds[i]);
        else member_ids[i] = room_get_return_member_id(fds[i]);
    }
    if (actor_fd >= 0)
        actor_id = room_get_member_id(actor_fd);

    switch (type) {
    case ROOM_BROADCAST_MEMBERS:
        length = protocol_format_room_members(message, sizeof(message), room_id,
                                              member_ids);
        break;
    case ROOM_BROADCAST_READY:
        if (actor_id >= 0)
            length = protocol_format_player_ready(message, sizeof(message),
                                                  actor_id, value);
        break;
    case ROOM_BROADCAST_SELECTED:
        if (actor_id >= 0)
            length = protocol_format_player_selected(message, sizeof(message),
                                                     actor_id, value,
                                                     extra_value);
        break;
    case ROOM_BROADCAST_STATE_CHANGE:
        length = protocol_format_player_change_state(message, sizeof(message), value);
        break;
    case ROOM_BROADCAST_RETURN_MEMBERS:
        length = protocol_format_room_return_members(message, sizeof(message), member_ids);
        break;
    case ROOM_BROADCAST_MAP:
        length = protocol_format_map_id(message, sizeof(message), value);
        break;
    }

    if (length < 0) {
        fprintf(stderr, "failed to format room %d broadcast type %d\n",
                room_id, type);
        return;
    }

    for (int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(member_ids[i] < 0) continue;
        send_message(fds[i], message, (size_t)length);
    }
}

static void broadcast_game_event(int room_id,
                                 GameBroadcastType type,
                                 int actor_id, int value, int extra_value, int *extra_arr)
{
    int fds[PROTOCOL_MAX_MEMBERS];
    // int member_ids[PROTOCOL_MAX_MEMBERS];
    char message[BufferSize];
    int member_count = room_get_clients(fds);
    // int actor_id = -1;
    int length = -1;
    int no_actor = 0;
    if (member_count < 0)
        return;
    // for (int i = 0; i < member_count; i++)
    //     member_ids[i] = room_get_member_id(room_id, fds[i]);
    // if (actor_fd >= 0)
    //     actor_id = room_get_member_id(room_id, actor_fd);

    switch (type) {
    case GAME_BROADCAST_MOVE:
        length = protocol_format_player_move(message, sizeof(message),
                                              actor_id, value, extra_value);
        break;
    case GAME_BROADCAST_PLAYER_HIT:
        length = protocol_format_player_hit(message, sizeof(message),
                                              actor_id, value, extra_value);
        break;
    case GAME_BROADCAST_DIZZY_RECOVER:
        length = protocol_format_dizzy_recover(message, sizeof(message),
                                              actor_id);
        break;
    case GAME_BROADCAST_BOMBPUT:
        length = protocol_format_bomb_put(message, sizeof(message),
                                              actor_id, value, extra_value);
        break;
    case GAME_BROADCAST_WALL_BREAK:
        length = protocol_format_wall_break(message, sizeof(message),
                                              value, extra_value);
        break;
    case GAME_BROADCAST_PLAYER_DIE:
        length = protocol_format_player_die(message, sizeof(message),
                                              actor_id);
        break;
    case GAME_BROADCAST_BOMB_EXPLODE:
        length = protocol_format_bomb_explode(message, sizeof(message),
                                              actor_id);
        break;
    case GAME_BROADCAST_BOMB_EXPLODE_END:
        length = protocol_format_bomb_explode_end(message, sizeof(message),
                                              actor_id);
        break;
    case GAME_BROADCAST_BOMB_EXPLODE_AT:
        length = protocol_format_bomb_explode_at(message, sizeof(message),
                                              value, extra_value);
        break;
    case GAME_BROADCAST_PLAYER_WIN:
        length = protocol_format_player_win(message, sizeof(message),
                                              value);
        break;
    case GAME_BROADCAST_DRAW:
        length = protocol_format_player_draw(message, sizeof(message),
                                              value, extra_arr);
        break;
    case GAME_BROADCAST_RANK:
        length = protocol_format_rank(message, sizeof(message), extra_arr);
        break;
    case GAME_BROADCAST_SKILL_AFFECTED:
        length = protocol_format_skill_affected(message, sizeof(message), value);
        no_actor = 1;
        break;
    case GAME_BROADCAST_SKILL_AFFECTED_END:
        length = protocol_format_skill_affected_end(message, sizeof(message), value);
        no_actor = 1;
        break;
    case GAME_BROADCAST_USESKILL:
        length = protocol_format_other_player_skill_use(message, sizeof(message), actor_id, value);
        no_actor = 1;
        break;
     case GAME_BROADCAST_SKILL_END:
        length = protocol_format_other_player_skill_end(message, sizeof(message), actor_id, value);
        no_actor = 1;
        break;
    }

    if (length < 0) {
        fprintf(stderr, "failed to format game %d broadcast type %d\n",
                room_id, type);
        return;
    }

    for (int i = 0; i < ROOM_MAX_PLAYERS; i++)
        if(!(no_actor && i == actor_id))send_message(fds[i], message, (size_t)length);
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

static void send_room_entered(int fd, int room_id, int member_id, const char *command)
{
    char message[BufferSize];
    int length = protocol_format_room_entered(message, sizeof(message),
                                              room_id, member_id, command);
    if (length >= 0)
        send_message(fd, message, (size_t)length);
}

// static int send_member_return(int fd, int room_id, int member_id, const char *command){

// }

static int require_room_membership(ClientSession *session,
                                   const char *request, int must_be_in_room)
{
    if (must_be_in_room && session->room_id < 0) {
        send_error(session->fd, request, "NOT_IN_ROOM");
        return 0;
    }
    if (!must_be_in_room && session->room_id >= 0) {
        send_error(session->fd, request, "ALREADY_IN_ROOM");
        return 0;
    }
    return 1;
}

static const char *room_error(int result, const char *request)
{
    switch (result) {
    case ROOM_ERROR_INVALID_ID: return "INVALID_ROOM_ID";
    case ROOM_ERROR_INVALID_STATE:
        if (strcmp(request, "ROOM_JOIN") == 0)
            return "ROOM_NOT_JOINABLE";
        return "INVALID_ROOM_STATE";
    case ROOM_ERROR_NOT_FOUND: return "ROOM_NOT_FOUND";
    case ROOM_ERROR_FULL: return "ROOM_FULL";
    case ROOM_ERROR_ALREADY_MEMBER: return "ALREADY_IN_ROOM";
    case ROOM_ERROR_INVALID_ARGUMENT: return "INVALID_ARGUMENT";
    case ROOM_ERROR_ALREADY_READY: return "ALREADY_READY";
    case ROOM_ERROR_ALREADY_LOCKED: return "ALREADY_LOCKED";
    case ROOM_ERROR_INVALID_CHARACTER: return "INVALID_CHARACTER_ID";
    case ROOM_ERROR_CHARACTER_TAKEN: return "CHARACTER_UNAVAILABLE";
    case ROOM_ERROR_NOT_MEMBER: return "NOT_IN_ROOM";
    case ROOM_ERROR_ALREADY_UNREADY: return "ALREADY_UNREADY";
    case ROOM_ERROR_ALREADY_UNLOCKED: return "ALREADY_UNLOCKED";
    default: return "ROOM_ERROR";
    }
}

static const char *game_error(int result)
{
    switch (result) {
    case Game_ERROR_NO_MORE_BOMB: return "NO_MORE_BOMB";
    case Game_ERROR_NO_PLAYER: return "NO_PLAYER";
    case Game_ERROR_MAP_CREATE_ERROR: return "MAP_CREATE_ERROR";
    case Game_ERROR_INVAILD_PLAYER: return "INVAILD_PLAYER";
    case Game_ERROR_INVAILD_STATE: return "INVAILD_STATE";
    case Game_ERROR_INVAILD_MOVE: return "INVAILD_MOVE";
    case Game_ERROR_HIT: return "HIT";
    case Game_ERROR_MAX_BOMB_FOR_PLAYER: return "MAX_BOMB_FOR_PLAYER";
    case Game_ERROR_CLOCK: return "CLOCK_ERROR";
    case Game_ERROR_MAX_BOMB: return "MAX_BOMB";
    case Game_ERROR_INVAILD_BOMB: return "INVAILD_BOMB";
    case Game_ERROR_BOMB_EXIST: return "BOMB_EXISTS_HERE";
    case Game_ERROR_SKILL_NOT_ENABLE: return "SKILL_NOT_ENABLE";
    case Game_ERROR_SKILL_USING: return "SKILL_USING";
    case Game_ERROR_NOT_PASSIVE_SKILL: return "NOT_PASSIVE_SKILL";
    case Game_ERROR_INVALID_SKILL: return "INVALID_SKILL";
    case Game_ERROR_NOT_ACTIVE_SKILL: return "NOT_ACTIVE_SKILL";
    case Game_ERROR_PASSIVE_USED: return "PASSIVE_USED";
    case Game_ERROR_TIMEOUT_NONEED: return "TIMEOUT_NONEED";
    default: return "Game_ERROR";
    }

}

static int get_free_child_slot(){
    for (int i = 0; i < Max_room; i++) {
        if (socket_pair[i][0] == -1) {
            return i;
        }
    }
    return -1;
}

static int create_child(pid_t *pid, ChildInfo *info, int connfd, Network *net, int slot){
    int idx = get_free_child_slot();
    if(idx == -1) return -1;
    if(socketpair(AF_UNIX, SOCK_DGRAM, 0, socket_pair[idx]) < 0){
        socket_pair[idx][0] = socket_pair[idx][1] = -1;
        return -1;
    }
    pid_t ppid = getpid();
    pid_t p = fork();
    if(p < 0){
        close(socket_pair[idx][0]);
        close(socket_pair[idx][1]);
        socket_pair[idx][0] = socket_pair[idx][1] = -1;
        return -1;
    }
    if(p == 0){
        *pid = 0;
        info->parent_pid = ppid;
        srand((unsigned)time(NULL) ^ (unsigned)getpid());

        child_reset(net);
        for(int k = 0; k < Max_room; k++){
            if(k == idx) continue;
            socket_pair[k][0] = socket_pair[k][1] = -1;
        }
        close(socket_pair[idx][0]);
        sp_to_this_process(net, socket_pair[idx][1], idx);
        info->room_id = idx;
        info->room_created = 0;
        return 0;
    }
    close(socket_pair[idx][1]);
    char message[MAXLINE];
    int l = protocol_format_room_create_for_server(message, sizeof(message), idx, slot);
    if(write_fd(socket_pair[idx][0], message, l, connfd) < 0){
        close(socket_pair[idx][0]);
        socket_pair[idx][0] = socket_pair[idx][1] = -1;
        return -1;
    }
    sp_to_this_process(net, socket_pair[idx][0], idx);
    net->clients[slot].events = 0;
    pending_room[slot] = idx;
    waiting_create[slot] = 1;
    return 0;
}

static void child_exit(int roomid){
    char message[MAXLINE];
    int l = protocol_format_room_closed_for_server(message, sizeof(message));
    write(socket_pair[roomid][1], message, l);
    exit(0);
}

static void child_return_fd(Network *net, ClientSession *sessions, int slot, int rid)
{
    char message[MAXLINE];
    int l = protocol_format_room_leave_for_server(message, sizeof(message), slot);
    write_fd(socket_pair[rid][1], message, l, net->clients[slot].fd);
    net->clients[slot].events = 0;
    sessions[slot].room_id = -1;
}

static void main_handle_command(ClientSession *sessions, int client_id,
                           const ProtocolCommand *command, int *need_action)
{
    ClientSession *session = &sessions[client_id];
    int room_id = command->room_id;

    if(client_id > MaxClinet){
        switch (command->type) {
            case PROTOCOL_COMMAND_ROOM_CREATE_ACK:{
                *need_action = 4;
                return;
            }
            case PROTOCOL_COMMAND_ROOM_JOIN_ACK:{
                *need_action = 4;
                return;
            }
            case PROTOCOL_COMMAND_ROOM_LEAVE:{
                *need_action = 2;
                return;
            }    
            case PROTOCOL_COMMAND_ROOM_LEAVE_FAIL:{
                *need_action = 3;
                return;
            }    
            case PROTOCOL_COMMAND_ROOM_CREATE_FAIL:{
                *need_action = 6;
                return;
            }
            case PROTOCOL_COMMAND_ROOM_JOIN_FAIL:{
                *need_action = 6;
                return;
            }
            case PROTOCOL_COMMAND_CLIENT_DISCONNECT:{
                *need_action = 10;
                return;
            }
            case PROTOCOL_COMMAND_ROOM_CLOSED:{
                *need_action = 11;
                return;
            }
        }
    }
    else{
        switch (command->type) {
            case PROTOCOL_COMMAND_ROOM_CREATE:{
                *need_action = 1;
                return;
            }    
            case PROTOCOL_COMMAND_ROOM_JOIN:{
                if(room_id < 0 || room_id >= Max_room){
                    send_error(session->fd, "ROOM_JOIN", "INVALID_ROOM_ID");
                    return;
                }
                if(socket_pair[room_id][0] == -1){
                    send_error(session->fd, "ROOM_JOIN", "ROOM_NOT_FOUND");
                    return;
                }
                char message[MAXLINE];
                int l = protocol_format_room_join_for_server(message, sizeof(message), room_id, client_id);
                if(write_fd(socket_pair[room_id][0], message, l, session->fd) < 0){
                    send_error(session->fd, "ROOM_JOIN", "ROOM_NOT_FOUND");
                    return;
                }
                *need_action = 5;
                return;
            }
            default:{
                send_error(session->fd, command_name(command->type), "NOT_IN_ROOM");
                return;
            }
        }        
    }
}
// if new protocal come here
static void handle_command(ClientSession *sessions, int client_id,
                           const ProtocolCommand *command, ChildInfo *info, int *need_action)
{
    ClientSession *session = &sessions[client_id];
    int result;
    int member_id;
    int room_id;
    if(client_id > MaxClinet){
        switch (command->type){
            case PROTOCOL_COMMAND_ROOM_CREATE:{
                room_id = room_init(command->fd, info->room_id);
                if (room_id != info->room_id) {
                    send_error(command->fd, "ROOM_CREATE", "NO_ROOM_SLOT");
                    char message[MAXLINE];
                    int l = protocol_format_room_create_fail_for_server(message, sizeof(message), command->slot);
                    write(socket_pair[info->room_id][1], message, l);
                    child_exit(info->room_id);
                }
                char message[MAXLINE];
                int l = protocol_format_room_create_ack_for_server(message, sizeof(message), command->slot);
                write(socket_pair[room_id][1], message, l);
                member_id = room_get_member_id(command->fd);
                send_room_entered(command->fd, info->room_id, member_id, "ROOM_CREATE");
                broadcast_room_event(room_id,
                                    ROOM_BROADCAST_MEMBERS, -1, 0, 0);
                *need_action = 2;
                info->room_created = 1;
                return;
            }    
            case PROTOCOL_COMMAND_ROOM_JOIN:{
                result = room_join(command->fd);
                if (result < 0) {
                    send_error(command->fd, "ROOM_JOIN", room_error(result, "ROOM_JOIN"));
                    char message[MAXLINE];
                    int l = protocol_format_room_join_fail_for_server(message, sizeof(message), command->slot);
                    write(socket_pair[info->room_id][1], message, l);
                    close(command->fd);
                    return;
                }
                char message[MAXLINE];
                int l = protocol_format_room_join_ack_for_server(message, sizeof(message), command->slot);
                write(socket_pair[info->room_id][1], message, l);
                member_id = room_get_member_id(command->fd);
                send_room_entered(command->fd, info->room_id, member_id, "ROOM_JOIN");
                broadcast_room_event(info->room_id, ROOM_BROADCAST_MEMBERS, -1, 0, 0);
                share_roomate_status(info->room_id, 1, command->fd, 1);
                *need_action = 2;
                return;
            }
            case PROTOCOL_COMMAND_ROOM_LEAVE_ACK:{
                *need_action = 8;
                return;
            }
        }
    }
    switch (command->type) {     
        case PROTOCOL_COMMAND_ROOM_LEAVE:{
            if (!require_room_membership(session, "ROOM_LEAVE", 1))
                return;
            result = room_leave(session->fd);
            if (result < 0) {
                send_error(session->fd, "ROOM_LEAVE", "ROOM_ERROR");
                return;
            }
            send_ok(session->fd, "ROOM_LEAVE", 1, info->room_id);
            broadcast_room_event(info->room_id, ROOM_BROADCAST_MEMBERS, -1, 0, 0);
            *need_action = 7;
            return;
        }
        case PROTOCOL_COMMAND_READY:{
            if (!require_room_membership(session, "READY", 1))
                return;
            result = player_ready(session->fd);
            if (result < 0) {
                send_error(session->fd, "READY", room_error(result, "READY"));
                return;
            }
            
            send_ok(session->fd, "READY", 0, 0);
            broadcast_room_event(session->room_id,
                                ROOM_BROADCAST_READY, session->fd, 1, 0);
            if (room_add_robot() > 0) {
                broadcast_room_event(session->room_id, ROOM_BROADCAST_MEMBERS, -1, 0, 0);
                broadcast_room_event(session->room_id, ROOM_BROADCAST_READY, robot_fd, 1, 0);
            }            
            result = room_all_ready();
            if(result == ROOM_ALL_READY){
                int state_result = room_change_state();
                    if (state_result < 0){
                        fprintf(stderr, "room %d state change failed: %d\n",
                                session->room_id, state_result);
                        return;
                    }
                broadcast_room_event(session->room_id,
                                    ROOM_BROADCAST_STATE_CHANGE, session->fd, Select_Character, 0);
            }
            else if (result < 0) {
                fprintf(stderr, "room %d state error\n",
                                session->room_id);
                return;
            }

            return;
        }
        case PROTOCOL_COMMAND_UNREADY:{
            if (!require_room_membership(session, "UNREADY", 1))
                return;
            result = player_unready(session->fd);
            if (result < 0) {
                send_error(session->fd, "UNREADY", room_error(result, "UNREADY"));
                return;
            }
            
            send_ok(session->fd, "UNREADY", 0, 0);
            broadcast_room_event(session->room_id,
                                ROOM_BROADCAST_READY, session->fd, 0, 0);

            return;
        }     
        case PROTOCOL_COMMAND_SELECT:{
            if (!require_room_membership(session, "SELECT", 1))
                return;
            result = select_character(session->fd,
                                    command->character_id);
            if (result < 0) {
                send_error(session->fd, "SELECT", room_error(result, "SELECT"));
                return;
            }
            send_ok(session->fd, "SELECT", 0, 0);
            broadcast_room_event(session->room_id,
                                ROOM_BROADCAST_SELECTED, session->fd, command->character_id, 1);
            if(result != ROOM_ALL_SELECT && room_has_robot() > 0){
                int ch = random_charactor(robot_fd);
                if (ch >= 0)
                    broadcast_room_event(session->room_id, ROOM_BROADCAST_SELECTED, robot_fd, ch, 1);
                result = ROOM_ALL_SELECT;               
            }
            if(result == ROOM_ALL_SELECT){
                int state_result = room_change_state();
                    if (state_result < 0){
                        fprintf(stderr, "room %d state change failed: %d\n",
                                session->room_id, state_result);
                        return;
                    }
                
                broadcast_room_event(session->room_id,
                                    ROOM_BROADCAST_STATE_CHANGE, session->fd, Select_Character_Countdown, 0);
            }
            
            
            return;
        }   
        case PROTOCOL_COMMAND_UNSELECT:{
            if (!require_room_membership(session, "UNSELECT", 1))
                return;
            result = unselect_character(session->fd);
            if (result < 0) {
                send_error(session->fd, "UNSELECT", room_error(result, "UNSELECT"));
                return;
            }
            send_ok(session->fd, "UNSELECT", 0, 0);
            broadcast_room_event(session->room_id,
                                ROOM_BROADCAST_SELECTED, session->fd, result, 0);
            return;
        }  
        case PROTOCOL_COMMAND_MOVE:{
            if (!require_room_membership(session, "MOVE", 1))
                return;
            MoveResult res;
            res.mover_id = session->fd;
            result = game_movement(session->fd, "MOVE", command->direction, &res);
            if (result < 0) {
                if(result == Game_ERROR_HIT){
                    send_ok(session->fd, "MOVE", 0, 0);
                    broadcast_game_event(session->room_id,
                                GAME_BROADCAST_MOVE, res.mover_id, res.direction_pos.x, res.direction_pos.y, NULL);
                    broadcast_game_event(session->room_id, GAME_BROADCAST_PLAYER_HIT, res.mover_id, res.mover_pos.x, res.mover_pos.y, NULL);
                    for(int i  = 0; i < res.affect_num; i++)broadcast_game_event(session->room_id, GAME_BROADCAST_PLAYER_HIT, res.other_id[i], res.other_pos[i].x, res.other_pos[i].y, NULL);
                    return;
                }
                else{
                    if(result < -30)
                        send_error(session->fd, "MOVE", game_error(result));
                    else 
                        send_error(session->fd, "MOVE", room_error(result, "MOVE"));
                    return;
                }
            }
            
            send_ok(session->fd, "MOVE", 0, 0);
            broadcast_game_event(session->room_id,
                                GAME_BROADCAST_MOVE, res.mover_id, res.mover_pos.x, res.mover_pos.y, NULL);
            
            return;
        }
        case PROTOCOL_COMMAND_PUT_BOMB:{
            MoveResult res;
            res.mover_id = session->fd;
            if (!require_room_membership(session, "PUT_BOMB", 1))
                return;
            result = game_movement(session->fd, "PUT_BOMB", command->direction, &res);
            if (result < 0){
                if(result < -30)
                    send_error(session->fd, "PUT_BOMB", game_error(result));
                else 
                    send_error(session->fd, "PUT_BOMB", room_error(result, "PUT_BOMB"));
                return;
            }
            send_ok(session->fd, "PUT_BOMB", 1, res.bomb_id);
            broadcast_game_event(session->room_id,
                                GAME_BROADCAST_BOMBPUT, res.mover_id, res.mover_pos.x, res.mover_pos.y, NULL);
            return;
        }    
        case PROTOCOL_COMMAND_RETURN:{
            if (!require_room_membership(session, "RETURN", 1))
                return;
            result = player_return(session->fd);
            if (result < 0) {
                send_error(session->fd, "RETURN", room_error(result, "RETURN"));
                return;
            }
            
            send_ok(session->fd, "RETURN", 0, 0);
            // broadcast_room_event(session->room_id,
            //                     ROOM_BROADCAST_READY, session->fd, 1, 0);
            broadcast_room_event(session->room_id, ROOM_BROADCAST_RETURN_MEMBERS, -1, 0, 0);
            share_roomate_status(session->room_id, 1, session->fd, 1);

            return;
        }     
        case PROTOCOL_COMMAND_SKILL:{
            MoveResult res;
            memset(&res, 0, sizeof(res));
            res.mover_id = session->fd;
            if (!require_room_membership(session, "SKILL", 1))
                return;
            result = game_movement(session->fd, "SKILL", command->direction, &res);
            if (result < 0){
                if(result < -30)
                    send_error(session->fd, "SKILL", game_error(result));
                else 
                    send_error(session->fd, "SKILL", room_error(result, "SKILL"));
                return;
            }
            send_ok(session->fd, "SKILL", 0, 0);
            if(res.skill_result.type == invisible)
                broadcast_game_event(session->room_id, GAME_BROADCAST_USESKILL, res.mover_id, invisible, 0, NULL);
            else if(res.skill_result.type == change_direction)
                broadcast_game_event(session->room_id, GAME_BROADCAST_SKILL_AFFECTED, res.mover_id, change_direction, 0, NULL);
            else if(res.skill_result.type == teleport){
                if(res.skill_result.need_teleport == 1){
                    broadcast_game_event(session->room_id, GAME_BROADCAST_MOVE, res.mover_id, res.skill_result.portal_pos.x, res.skill_result.portal_pos.y, NULL);
                }
                else{
                    char message[BufferSize];
                    int length = protocol_format_portal_put(message, sizeof(message), res.skill_result.portal_pos.x, res.skill_result.portal_pos.y);
                    if (length >= 0)
                        send_message(session->fd, message, (size_t)length);
                }
            }
            return;
        }               
    }
}

static int remove_disconnected_session(ClientSession *sessions, int client_id)
{
    ClientSession *session = &sessions[client_id];
    int room_id;

    if (session->fd < 0)
        return 0;
    room_id = session->room_id;
    if (room_id >= 0)
        room_disconnect(session->fd);
    session->fd = -1;
    session->room_id = -1;
    if (room_id >= 0)
        broadcast_room_event(room_id,
                             ROOM_BROADCAST_MEMBERS, -1, 0, 0);
    if(room_rollback_state() == 1)
        broadcast_room_event(room_id,
                             ROOM_BROADCAST_STATE_CHANGE, 0, Wait_For_Join, 0);
    return room_id >= 0;
}

static int synchronize_sessions(Network *net, ClientSession *sessions)
{
    int cnt = 0;
    for (int i = 1; i <= MaxClinet; i++) {
        int current_fd = net->clients[i].fd;
        if (sessions[i].fd == current_fd)
            continue;
        if(sessions[i].fd == -2){
            client_to_other_process(net, current_fd);
        }
        else {
            cnt += remove_disconnected_session(sessions, i);
            if (current_fd >= 0) {
                sessions[i].fd = current_fd;
                sessions[i].room_id = -1;
                printf("client slot %d mapped to fd %d\n", i, current_fd);
            }
        }
    }
    return cnt;
}

static void check_room_close(Network *net){
    for(int i = 0; i < Max_room; i++){
        if(socket_pair[i][0] == -1) continue;
        if (net->clients[MaxClinet + 1 + i].fd >= 0) continue;
        socket_pair[i][0] = -1;
        socket_pair[i][1] = -1;
        for(int j = 1; j <= MaxClinet; j++){
            if(pending_room[j] != i) continue;
            pending_room[j] = -1;
            if(net->clients[j].fd < 0) continue;
            net->clients[j].events = POLLRDNORM;
            if (waiting_create[j])
                send_error(net->clients[j].fd, "ROOM_CREATE", "NO_ROOM_SLOT");
            else
                send_error(net->clients[j].fd, "ROOM_JOIN", "ROOM_NOT_FOUND");
        }
        
    }
}
static struct timespec next = {0,0};
static void robot_timeout(ChildInfo *info){
    struct timespec now;
    if(room_has_robot() <= 0) return;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (now.tv_sec < next.tv_sec || (now.tv_sec == next.tv_sec && now.tv_nsec < next.tv_nsec)) return;
    next = now;
    next.tv_nsec += 250 * 1000000L;
    if(next.tv_nsec >= 1000000000L){
        next.tv_nsec -= 1000000000L;
        next.tv_sec++;
    }    
    int dir = 0;
    int act = room_robot_movement(&dir);
    if(act <= 0) return;
    ProtocolCommand command;
    memset(&command, 0, sizeof(ProtocolCommand));
    command.type = (act == ROBOT_MOVE) ? PROTOCOL_COMMAND_MOVE : PROTOCOL_COMMAND_PUT_BOMB;
    command.direction = dir;
    ClientSession session;
    session.fd = robot_fd;
    session.room_id = info->room_id;
    int action = 0;
    handle_command(&session, 0, &command, info, &action);
}

static void timeout_check(ClientSession *sessions, ChildInfo *info, Network *net){
    
        int i = info->room_id;
        GameTimeoutResult res; 
        memset(&res, 0, sizeof(res));
        res.is_dizzy_recover = 0;

        int timeout_result = room_timeout(&res);

        if (timeout_result == ROOM_TIMEOUT_EXPIRED) {
            int state = room_get_state();
            if(state < 0) return;
            switch (state)
            {
            case Wait_For_Join:{
                int fds[PROTOCOL_MAX_MEMBERS];
                int member_count = room_get_clients(fds);
                int flag = 0;
                for(int j = ROOM_MAX_PLAYERS - 1; j >= 0; j--){
                    if(fds[j] == -1) continue;
                    int result = kick_player(fds[j]);
                    if (result < 0 && result != ROOM_ERROR_ALREADY_RETURN) {
                        fprintf(stderr, "player kick failed: %d\n",
                                result);
                        flag = 1;
                        continue;
                    }
                    else if(result == ROOM_ERROR_ALREADY_RETURN) continue;
                    for(int k = 1; k <= MaxClinet; k++){
                        if(sessions[k].fd == fds[j]){
                            char message[BufferSize];
                            int length = protocol_format_kick(message, sizeof(message));
                            send_message(fds[j], message, (size_t)length);
                            child_return_fd(net, sessions, k, info->room_id);
                            break;
                        }
                    }
                    // char message[BufferSize];
                    // int length = protocol_format_kick(message, sizeof(message));
                    // send_message(fds[j], message, (size_t)length);
                }
                if(flag == 0){
                    room_return_end();
                    broadcast_room_event(i, ROOM_BROADCAST_MEMBERS, -1, 0, 0);
                    if(room_all_ready() == ROOM_ALL_READY){
                        int state_result = room_change_state();
                        if (state_result < 0){
                            fprintf(stderr, "room %d state change failed: %d\n",
                                    i, state_result);
                            return;
                        }
                        broadcast_room_event(i, ROOM_BROADCAST_STATE_CHANGE, -1, Select_Character, 0);

                    }
                }
                break;
            }
            case Select_Character:{
                int fds[PROTOCOL_MAX_MEMBERS];
                int member_count = room_get_clients(fds);
                int flag = 0;
                for(int j = 0; j < ROOM_MAX_PLAYERS; j++){
                    if(fds[j] < 0) continue;
                    int result = random_charactor(fds[j]);
                    if (result < 0 && result != ROOM_ERROR_ALREADY_LOCKED) {
                        fprintf(stderr, "character select failed: %d\n",
                                result);
                        flag = 1;
                        break;
                    }
                    else if(result == ROOM_ERROR_ALREADY_LOCKED) continue;
                    broadcast_room_event(i,
                                        ROOM_BROADCAST_SELECTED, fds[j], result, 1);
                }
                if(flag)  break;
                int state_result = room_change_state();
                if (state_result < 0){
                    fprintf(stderr, "room %d state change failed: %d\n",
                            i, state_result);
                    return;
                }
                broadcast_room_event(i, ROOM_BROADCAST_STATE_CHANGE, -1, Select_Character_Countdown, 0);
            
                break;
            }
            case Select_Character_Countdown:{
                int state_result = room_change_state();
                if (state_result < 0){
                    fprintf(stderr, "room %d state change failed: %d\n",
                            i, state_result);
                    return;
                }
                broadcast_room_event(i, ROOM_BROADCAST_STATE_CHANGE, -1, Game_Start_Countdown, 0);
                broadcast_room_event(i, ROOM_BROADCAST_MAP, -1, game_map_id(), 0);
                for(int j = 0; j < ROOM_MAX_PLAYERS; j++){
                    int posx, posy;
                    int result = game_init_position(j, &posx, &posy);
                    if(result > 0) broadcast_game_event(i, GAME_BROADCAST_MOVE, j, posx, posy, NULL);
                }

                break;
            }    
            case Game_Start_Countdown:{
                int state_result = room_change_state();
                if (state_result < 0){
                    fprintf(stderr, "room %d state change failed: %d\n",
                            i, state_result);
                    return;
                }
                broadcast_room_event(i, ROOM_BROADCAST_STATE_CHANGE, -1, Game_Start, 0);

                break;
            }    
            default:
                break;
            case Game_Start:{
                int fds[PROTOCOL_MAX_MEMBERS];
                room_get_clients(fds);
                //dizzy return check
                if(res.is_dizzy_recover){
                    for(int j = 0; j < ROOM_MAX_PLAYERS; j++){
                        if(res.dizzy_recover_arr[j])
                            broadcast_game_event(i, GAME_BROADCAST_DIZZY_RECOVER, j, 0, 0, NULL);
                    }
                }
                //bomb check
                if(res.bomb_explode_num > 0){
                    int already_explode[mapLength][mapLength] = {0};
                    for(int k = 0; k < maxbomb; k++){
                        if(res.bomb_explode_arr[k]){
                            broadcast_game_event(i, GAME_BROADCAST_BOMB_EXPLODE, k, 0, 0, NULL);
                            for(int x = 0; x < mapLength; x++){
                                for(int y = 0; y < mapLength; y++){
                                    if(res.bomb_explode_res[k].explode_area[x][y] == 2){
                                        broadcast_game_event(i, GAME_BROADCAST_WALL_BREAK, -1, x, y, NULL);
                                    }
                                    if(res.bomb_explode_res[k].explode_area[x][y] == 1){
                                        if(already_explode[x][y] == 0) broadcast_game_event(i, GAME_BROADCAST_BOMB_EXPLODE_AT, -1, x, y, NULL);
                                        already_explode[x][y] = 1;
                                    }
                                }
                            }
                            if(res.bomb_explode_res[k].is_player_dead){
                                for(int idx = 0; idx < ROOM_MAX_PLAYERS; idx++){
                                    if(res.bomb_explode_res[k].player_dead[idx]){
                                        broadcast_game_event(i, GAME_BROADCAST_PLAYER_DIE, idx, 0, 0, NULL);

                                    }
                                }
                            }
                            broadcast_game_event(i, GAME_BROADCAST_BOMB_EXPLODE_END, k, 0, 0, NULL);
                        }
                    }

                }

                for(int k = 0; k < ROOM_MAX_PLAYERS; k++){

                    if(res.skill_use[k] == 1){
                        char message[BufferSize];
                        int length = protocol_format_passive_skill_use(message, sizeof(message));
                        send_message(fds[k],message, length);
                    }
                    else if(res.skill_end[k] == 1){
                        char message[BufferSize];
                        int length = protocol_format_skill_end(message, sizeof(message));
                        send_message(fds[k],message, length);
                        if(res.skill_broadcast[k] == 1) {
                            broadcast_game_event(i, GAME_BROADCAST_SKILL_END, k, invisible, 0, NULL);
                            if(res.skill_is_relocate[k] == 1) broadcast_game_event(i, GAME_BROADCAST_MOVE, k, res.skill_relocate.x, res.skill_relocate.y, NULL);
                        }
                        else if(res.skill_broadcast[k] == 2) broadcast_game_event(i, GAME_BROADCAST_SKILL_AFFECTED_END, k, change_direction, 0, NULL);
                        
                    }
                    else if(res.skill_cd_end[k] == 1){
                        char message[BufferSize];
                        int length = protocol_format_skill_cd_end(message, sizeof(message));
                        send_message(fds[k],message, length);
                    }
                }
                break;
            }
            case Game_End_Countdown:{
                int state_result = room_change_state();
                if (state_result < 0){
                    fprintf(stderr, "room %d state change failed: %d\n",
                            i, state_result);
                    return;
                }
                broadcast_room_event(i, ROOM_BROADCAST_STATE_CHANGE, -1, Wait_For_Join, 0);
                room_remove_robot();
                break;
            }    
            }
            //int timeout_result = game_timeout(i);

        }
        else if (timeout_result < 0 &&
                    timeout_result != ROOM_ERROR_NOT_FOUND) {
            fprintf(stderr, "room %d timeout check failed: %d\n",
                    i, timeout_result);
        }

        int rank_arr[4];
        if(game_end_check(rank_arr) == 1){
            int state_result = room_change_state();
            if (state_result < 0){
                fprintf(stderr, "room %d state change failed: %d\n",
                        i, state_result);
                return;
            }

            broadcast_room_event(i, ROOM_BROADCAST_STATE_CHANGE, -1, Game_End_Countdown, 0);

            int winner = -1, is_draw = 0, draw_arr[ROOM_MAX_PLAYERS] = {0};
            for(int j = 0; j < ROOM_MAX_PLAYERS; j++){
                if(rank_arr[j] == 1){
                    draw_arr[j] = 1;
                    is_draw += 1;
                    if(winner == -1) winner = j;
                }
            }
            if(is_draw > 1){
                int idx = 0;
                for(int j = 0; j < ROOM_MAX_PLAYERS; j++){
                    if(rank_arr[j] == 1){
                        draw_arr[idx++] = j;
                    }
                }
                //broadcast_game_event(i, GAME_BROADCAST_DRAW,  0,is_draw, 0, draw_arr);
            }
            else{
                //broadcast_game_event(i, GAME_BROADCAST_PLAYER_WIN, 0, winner, 0, NULL);
            }
            broadcast_game_event(i, GAME_BROADCAST_RANK, 0, 0, 0, rank_arr); 

        }
    
    return;
}

int server_main(Network *net)
{
    ClientSession sessions[MaxClinet + Max_room + 1];
    ChildInfo info;
    pid_t pid = 1;
    memset(socket_pair, -1, sizeof(int) * Max_room * 2);
    memset(pending_room, -1, sizeof(int) * (MaxClinet + 1));
    memset(waiting_create, 0, sizeof(int) * (MaxClinet + 1));
    for (int i = 0; i <= MaxClinet + Max_room; i++) {
        sessions[i].fd = -1;
        sessions[i].room_id = -1;
    }
    while (network_poll(net, 60) >= 0) {
        int disconnect = synchronize_sessions(net, sessions);
        if(pid > 0) check_room_close(net);
        if(pid == 0) {
            for (int k = 0; k < disconnect; k++) {
                char message[MAXLINE];
                int l = protocol_format_client_disconnect_for_server(message, sizeof(message));
                write(socket_pair[info.room_id][1], message, l);
            }
        }
        for (int i = 1; i <= MaxClinet + Max_room; i++){
            int need_action = 0;
            if (net->clients[i].fd < 0)
                continue;
            while (1) {
                char *newline;
                char message[BufferSize];
                size_t length;
                size_t remaining;
                ProtocolCommand command;
                ProtocolParseResult parse_result;

                if(i <= MaxClinet){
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
                    command.fd = net->clients[i].fd;
                }
                else{
                    if (net->cli_recv[i].recvlen == 0)
                        break;
                    length = net->cli_recv[i].recvlen;
                    if (length > 0 && net->cli_recv[i].recv_buffer[length - 1] == '\n')
                        length--;
                    memcpy(message, net->cli_recv[i].recv_buffer, length);
                    message[length] = '\0';
                    command.fd = net->cli_recv[i].fd;
                    net->cli_recv[i].recvlen = 0;
                }

                parse_result = protocol_parse(message, length, &command);
                if (parse_result != PROTOCOL_PARSE_OK) {
                    printf("invalid command from client %d: %s\n", i,
                    protocol_parse_result_name(parse_result));
                    if (i > MaxClinet) {
                        printf("bad ctrl msg: %s\n", message); 
                        break;
                    }
                    send_error(sessions[i].fd, "COMMAND",
                               protocol_parse_result_name(parse_result));
                    continue;
                }
                printf("client %d command: %s\n", i, command_name(command.type));
                if(pid > 0){
                    main_handle_command(sessions, i, &command, &need_action);
                    if(need_action == 1){
                        if(create_child(&pid, &info, command.fd, net, i) < 0)
                            send_error(command.fd, "ROOM_CREATE", "NO_ROOM_SLOT");
                        break;
                    }
                    else if(need_action == 2){
                        int rid = i - (MaxClinet + 1);
                        if(client_to_this_process(net, command.fd) < 0){
                            close(command.fd);
                        }
                        char message[MAXLINE];
                        int l = protocol_format_room_leave_ack_for_server(message, sizeof(message), command.slot);
                        write(socket_pair[rid][0], message, l);
                    }
                    else if(need_action == 3){
                        client_to_other_process(net, command.fd);
                    }
                    else if(need_action == 4){
                        if(command.slot >= 1 && command.slot <= MaxClinet){
                            pending_room[command.slot] = -1;
                            client_to_other_process(net, net->clients[command.slot].fd);
                        }
                    }
                    else if(need_action == 5){
                        net->clients[i].events = 0;
                        pending_room[i] = command.room_id;
                        waiting_create[i] = 0;
                        break;
                    }
                    else if(need_action == 6){
                        if(command.slot >= 1 && command.slot <= MaxClinet){
                            pending_room[command.slot] = -1;
                            if(net->clients[command.slot].fd >= 0)
                                net->clients[command.slot].events = POLLRDNORM;
                        }
                    }
                    else if(need_action == 10){
                        net->client_num--;
                    }
                    else if(need_action == 11){
                        int roomid = i -(MaxClinet + 1);
                        network_clild_close(net, socket_pair[roomid][0]);
                    }
                }
                else if(pid == 0){
                    handle_command(sessions, i, &command, &info, &need_action);
                    if(need_action == 2){
                        int s = client_to_this_process(net, command.fd);
                        if(s >= 0){
                            sessions[s].fd = command.fd;
                            sessions[s].room_id = info.room_id;
                        }
                    }
                    else if(need_action == 3){
                        client_to_other_process(net, command.fd);
                    }     
                    else if(need_action == 7){
                        child_return_fd(net, sessions, i, info.room_id);
                        break;
                    }
                    else if(need_action == 8){
                        if(command.slot >= 1 && command.slot <= MaxClinet && net->clients[command.slot].fd >= 0){
                            client_to_other_process(net, net->clients[command.slot].fd);
                            sessions[command.slot].fd = -1;
                            sessions[command.slot].room_id = -1;
                        }
                    }
                }
                if (i > MaxClinet) break;
            }
        }

        if(pid == 0){
            timeout_check(sessions, &info, net);
            robot_timeout(&info);
            if(net->clients[MaxClinet + 1 + info.room_id].fd < 0){
                exit(0);
            }
            if(info.room_created && room_get_state() == ROOM_ERROR_NOT_FOUND){
                int remain = 0;
                for (int k = 1; k <= MaxClinet; k++)
                    if (net->clients[k].fd >= 0) remain = 1;
                if (remain == 0) child_exit(info.room_id);
            }
            if (getppid() != info.parent_pid)
                exit(0);
        }
    }
    for (int i = 1; i <= MaxClinet; i++)
        remove_disconnected_session(sessions, i);
    return 0;
}


