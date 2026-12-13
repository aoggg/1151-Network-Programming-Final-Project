#include "server.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    int fd;
    int room_id;
} ClientSession;

typedef enum {
    ROOM_BROADCAST_MEMBERS,
    ROOM_BROADCAST_READY,
    ROOM_BROADCAST_SELECTED, 
    ROOM_BROADCAST_STATE_CHANGE, 
    ROOM_BROADCAST_RETURN_MEMBERS
} RoomBroadcastType;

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

static void share_roomate_status(int room_id, int type, int actor_fd, int value){
    int fds[PROTOCOL_MAX_MEMBERS];
    int member_ids[PROTOCOL_MAX_MEMBERS];
    char message[BufferSize];
    int member_count = room_get_clients(room_id, fds);
    int actor_id = -1;
    int length = -1;    
    (void)type;
    if (member_count < 0)
        return;
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++){
        member_ids[i] = room_get_member_id(room_id, fds[i]);
    }
    if (actor_fd >= 0)
        actor_id = room_get_member_id(room_id, actor_fd);

    for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(member_ids[i] < 0) continue;
        if(member_ids[i] != actor_id){
            int ready = room_get_player_ready(room_id, fds[i]);

            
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
    int member_count = room_get_clients(room_id, fds);
    int actor_id = -1;
    int length = -1;

    if (member_count < 0)
        return;
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(type == ROOM_BROADCAST_STATE_CHANGE) member_ids[i] = room_get_member_id(room_id, fds[i]);
        else member_ids[i] = room_get_return_member_id(room_id, fds[i]);
    }
    if (actor_fd >= 0)
        actor_id = room_get_member_id(room_id, actor_fd);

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
    int member_count = room_get_clients(room_id, fds);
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

// if new protocal come here
static void handle_command(ClientSession *sessions, int client_id,
                           const ProtocolCommand *command)
{
    ClientSession *session = &sessions[client_id];
    int result;
    int room_id;
    int member_id;

    switch (command->type) {
        case PROTOCOL_COMMAND_ROOM_CREATE:{
            if (!require_room_membership(session, "ROOM_CREATE", 0))
                return;
            room_id = room_init(session->fd);
            if (room_id < 0) {
                send_error(session->fd, "ROOM_CREATE", "NO_ROOM_SLOT");
                return;
            }
            session->room_id = room_id;
            member_id = room_get_member_id(room_id, session->fd);
            send_room_entered(session->fd, room_id, member_id, "ROOM_CREATE");
            broadcast_room_event(room_id,
                                ROOM_BROADCAST_MEMBERS, -1, 0, 0);
            return;
        }    
        case PROTOCOL_COMMAND_ROOM_JOIN:{
            if (!require_room_membership(session, "ROOM_JOIN", 0))
                return;
            result = room_join(command->room_id, session->fd);
            if (result < 0) {
                send_error(session->fd, "ROOM_JOIN", room_error(result, "ROOM_JOIN"));
                return;
            }
            session->room_id = command->room_id;
            member_id = room_get_member_id(session->room_id, session->fd);
            send_room_entered(session->fd, session->room_id, member_id, "ROOM_JOIN");
            broadcast_room_event(command->room_id,
                                ROOM_BROADCAST_MEMBERS, -1, 0, 0);
            share_roomate_status(session->room_id, 1, session->fd, 1);
            return;
        }    
        case PROTOCOL_COMMAND_ROOM_LEAVE:{
            if (!require_room_membership(session, "ROOM_LEAVE", 1))
                return;
            room_id = session->room_id;
            result = room_leave(room_id, session->fd);
            if (result < 0) {
                send_error(session->fd, "ROOM_LEAVE", "ROOM_ERROR");
                return;
            }
            session->room_id = -1;
            send_ok(session->fd, "ROOM_LEAVE", 1, room_id);
            broadcast_room_event(room_id,
                                ROOM_BROADCAST_MEMBERS, -1, 0, 0);
            return;
        }    
        case PROTOCOL_COMMAND_READY:{
            if (!require_room_membership(session, "READY", 1))
                return;
            result = player_ready(session->room_id, session->fd);
            if (result < 0) {
                send_error(session->fd, "READY", room_error(result, "READY"));
                return;
            }
            
            send_ok(session->fd, "READY", 0, 0);
            broadcast_room_event(session->room_id,
                                ROOM_BROADCAST_READY, session->fd, 1, 0);

            result = room_all_ready(session->room_id);
            if(result == ROOM_ALL_READY){
                int state_result = room_change_state(session->room_id);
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
        case PROTOCOL_COMMAND_SELECT:{
            if (!require_room_membership(session, "SELECT", 1))
                return;
            result = select_character(session->room_id, session->fd,
                                    command->character_id);
            if (result < 0) {
                send_error(session->fd, "SELECT", room_error(result, "SELECT"));
                return;
            }
            send_ok(session->fd, "SELECT", 0, 0);
            broadcast_room_event(session->room_id,
                                ROOM_BROADCAST_SELECTED, session->fd, command->character_id, 1);
            if(result == ROOM_ALL_SELECT){
                int state_result = room_change_state(session->room_id);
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
        case PROTOCOL_COMMAND_MOVE:{
            if (!require_room_membership(session, "MOVE", 1))
                return;
            MoveResult res;
            res.mover_id = session->fd;
            result = game_movement(session->room_id, session->fd, "MOVE", command->direction, &res);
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
            result = game_movement(session->room_id, session->fd, "PUT_BOMB", command->direction, &res);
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
            result = player_return(session->room_id, session->fd);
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
            result = game_movement(session->room_id, session->fd, "SKILL", command->direction, &res);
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

static void remove_disconnected_session(ClientSession *sessions, int client_id)
{
    ClientSession *session = &sessions[client_id];
    int room_id;

    if (session->fd < 0)
        return;
    room_id = session->room_id;
    if (room_id >= 0)
        room_disconnect(room_id, session->fd);
    session->fd = -1;
    session->room_id = -1;
    if (room_id >= 0)
        broadcast_room_event(room_id,
                             ROOM_BROADCAST_MEMBERS, -1, 0, 0);
    if(room_rollback_state(room_id) == 1)
        broadcast_room_event(room_id,
                             ROOM_BROADCAST_STATE_CHANGE, 0, Wait_For_Join, 0);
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

static void timeout_check(ClientSession *sessions){
    for (int i = 0; i < Max_room; i++) {
        
        GameTimeoutResult res; 
        memset(&res, 0, sizeof(res));
        res.is_dizzy_recover = 0;

        int timeout_result = room_timeout(i, &res);

        if (timeout_result == ROOM_TIMEOUT_EXPIRED) {
            int state = room_get_state(i);
            if(state < 0) continue;
            switch (state)
            {
            case Wait_For_Join:{
                int fds[PROTOCOL_MAX_MEMBERS];
                int member_count = room_get_clients(i, fds);
                int flag = 0;
                for(int j = ROOM_MAX_PLAYERS - 1; j >= 0; j--){
                    if(fds[j] == -1) continue;
                    int result = kick_player(i, fds[j]);
                    if (result < 0 && result != ROOM_ERROR_ALREADY_RETURN) {
                        fprintf(stderr, "player kick failed: %d\n",
                                result);
                        flag = 1;
                        continue;
                    }
                    else if(result == ROOM_ERROR_ALREADY_RETURN) continue;
                    for(int k = 1; k <= MaxClinet; k++){
                        if(sessions[k].fd == fds[j]){
                            sessions[k].room_id = -1;
                            break;
                        }
                    }
                    char message[BufferSize];
                    int length = protocol_format_kick(message, sizeof(message));
                    send_message(fds[j], message, (size_t)length);
                }
                if(flag == 0){
                    room_return_end(i);
                    broadcast_room_event(i, ROOM_BROADCAST_MEMBERS, -1, 0, 0);
                    if(room_all_ready(i) == ROOM_ALL_READY){
                        int state_result = room_change_state(i);
                        if (state_result < 0){
                            fprintf(stderr, "room %d state change failed: %d\n",
                                    i, state_result);
                            continue;
                        }
                        broadcast_room_event(i, ROOM_BROADCAST_STATE_CHANGE, -1, Select_Character, 0);

                    }
                }
                break;
            }
            case Select_Character:{
                int fds[PROTOCOL_MAX_MEMBERS];
                int member_count = room_get_clients(i, fds);
                int flag = 0;
                for(int j = 0; j < ROOM_MAX_PLAYERS; j++){
                    if(fds[j] < 0) continue;
                    int result = random_charactor(i, fds[j]);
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
                int state_result = room_change_state(i);
                if (state_result < 0){
                    fprintf(stderr, "room %d state change failed: %d\n",
                            i, state_result);
                    continue;
                }
                broadcast_room_event(i, ROOM_BROADCAST_STATE_CHANGE, -1, Select_Character_Countdown, 0);
            
                break;
            }
            case Select_Character_Countdown:{
                int state_result = room_change_state(i);
                if (state_result < 0){
                    fprintf(stderr, "room %d state change failed: %d\n",
                            i, state_result);
                    continue;
                }
                broadcast_room_event(i, ROOM_BROADCAST_STATE_CHANGE, -1, Game_Start_Countdown, 0);
                for(int j = 0; j < ROOM_MAX_PLAYERS; j++){
                    int posx, posy;
                    int result = game_init_position(i, j, &posx, &posy);
                    if(result > 0) broadcast_game_event(i, GAME_BROADCAST_MOVE, j, posx, posy, NULL);
                }
                break;
            }    
            case Game_Start_Countdown:{
                int state_result = room_change_state(i);
                if (state_result < 0){
                    fprintf(stderr, "room %d state change failed: %d\n",
                            i, state_result);
                    continue;
                }
                broadcast_room_event(i, ROOM_BROADCAST_STATE_CHANGE, -1, Game_Start, 0);

                break;
            }    
            default:
                break;
            case Game_Start:{
                int fds[PROTOCOL_MAX_MEMBERS];
                room_get_clients(i, fds);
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
                int state_result = room_change_state(i);
                if (state_result < 0){
                    fprintf(stderr, "room %d state change failed: %d\n",
                            i, state_result);
                    continue;
                }
                broadcast_room_event(i, ROOM_BROADCAST_STATE_CHANGE, -1, Wait_For_Join, 0);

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
        if(game_end_check(i, rank_arr) == 1){
            int state_result = room_change_state(i);
            if (state_result < 0){
                fprintf(stderr, "room %d state change failed: %d\n",
                        i, state_result);
                continue;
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
                broadcast_game_event(i, GAME_BROADCAST_DRAW,  0,is_draw, 0, draw_arr);
            }
            else{
                broadcast_game_event(i, GAME_BROADCAST_PLAYER_WIN, 0, winner, 0, NULL);
            }
            broadcast_game_event(i, GAME_BROADCAST_RANK, 0, 0, 0, rank_arr); 

        }
    }
    return;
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

        timeout_check(sessions);
    }
    for (int i = 1; i <= MaxClinet; i++)
        remove_disconnected_session(sessions, i);
    return 0;
}


