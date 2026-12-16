#include "room.h"

static Room *myroom = NULL;
static void player_reset(Player *player)
{
    player->character_id = -1;
    player->ready = 0;
    player->locked = 0;
    player->client_fd = -1;
    // player->member_id = -1;
    player->return_ready = 1;
}

static int get_room(Room **room)
{
    if (myroom == NULL) return ROOM_ERROR_NOT_FOUND;
    *room = myroom;
    return ROOM_SUCCESS;
}

static int find_player_index(const Room *room, int connfd)
{
    for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(room->player[i].client_fd == connfd)
            return i;
    }
    return ROOM_ERROR_NOT_MEMBER;
}

static int timespec_reached(const struct timespec *now,
                            const struct timespec *deadline)
{
    if(now->tv_sec != deadline->tv_sec)
        return now->tv_sec > deadline->tv_sec;
    return now->tv_nsec >= deadline->tv_nsec;
}

int room_init(int connfd, int roomid)
{
    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;
    myroom = malloc(sizeof(Room));
    if(myroom == NULL) return ROOM_ERROR_ALLOCATION;

    for(int j = 0; j < ROOM_MAX_PLAYERS; j++)
        player_reset(&myroom->player[j]);
    myroom->player[0].client_fd = connfd;
    // myroom->player[0].member_id = 0;
    // myroom->myroom_owner_fd = connfd;
    myroom->state = Wait_For_Join;
    myroom->timeout_used = 0;
    myroom->timeout.tv_sec = 0;
    myroom->timeout.tv_nsec = 0;
    myroom->room_id = roomid;
    myroom->client_cnt = 1;
    myroom->robot_exist = 0;
    return roomid;
}

int room_join(int connfd)
{
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;
    int empty_index = -1;
    // int member_id = 0;

    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;

    if(room->state != Wait_For_Join) return ROOM_ERROR_INVALID_STATE;

    for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(room->player[i].client_fd == connfd)
            return ROOM_ERROR_ALREADY_MEMBER;
        if(empty_index < 0 && room->player[i].client_fd == -1)
            empty_index = i;
    }

    if(empty_index < 0) return ROOM_ERROR_FULL;

    // for(member_id = 0; member_id < ROOM_MAX_PLAYERS; member_id++){
    //     int used = 0;
    //     for(int i = 0; i < room->client_cnt; i++){
    //         if(room->player[i].member_id == member_id){
    //             used = 1;
    //             break;
    //         }
    //     }
    //     if(!used) break;
    // }

    player_reset(&room->player[empty_index]);
    room->player[empty_index].client_fd = connfd;
    // room->player[empty_index].member_id = empty_index;
    room->client_cnt += 1;
    return 1;
}

int room_leave( int connfd)
{
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    int player_index;

    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;

    player_index = find_player_index(room, connfd);
    if(player_index < 0) return player_index;
    if(room->state != Wait_For_Join) return ROOM_ERROR_INVALID_STATE;

    if (connfd == robot_fd) room->robot_exist = 0;

    room->client_cnt -= 1;
    // for(int i = player_index; i < ROOM_MAX_PLAYERS - 1; i++)
    //     room->player[i] = room->player[i + 1];
    player_reset(&room->player[player_index]);

    if(room->client_cnt == 0){
        room_close();
    }
    
    // else if(room->room_owner_fd == connfd){
    //     room->room_owner_fd = room->player[0].client_fd;
    // }
    return ROOM_SUCCESS;
}

void room_disconnect(int connfd){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return;

    int player_index;

    if(connfd < 0) return;

    player_index = find_player_index(room, connfd);
    if(player_index < 0) return;
    if(room->state == Game_Start || room->state == Game_Start_Countdown)
        game_disconnect(&(room->game), player_index);

    room->client_cnt -= 1;
    // for(int i = player_index; i < ROOM_MAX_PLAYERS - 1; i++)
    //     room->player[i] = room->player[i + 1];
    player_reset(&room->player[player_index]);
    if (room->robot_exist && room->client_cnt == 1) {
        int bot_index = find_player_index(room, robot_fd);
        if (bot_index >= 0)
            player_reset(&room->player[bot_index]);
        room->robot_exist = 0;
        room->client_cnt = 0;
    }
    if(room->client_cnt == 0){
        room_close();
    }
    // else if(room->room_owner_fd == connfd){
    //     room->room_owner_fd = room->player[0].client_fd;
    // }


    return;
}

int room_rollback_state(void){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;


    if(room->client_cnt == 1){
        if(room->state == Select_Character || room->state == Select_Character_Countdown){
            room->state = Wait_For_Join;
            room->timeout_used = 0;
            for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
                room->player[i].character_id = -1;
                room->player[i].ready = 0;
                room->player[i].locked = 0;
            }
            return ROOM_SUCCESS;
        }    
    }

    return -1;
}

int room_change_state(void)
{
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    switch(room->state){
        case Wait_For_Join:
            for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
                room->player[i].character_id = -1;
                room->player[i].locked = 0;
            }
            if(clock_gettime(CLOCK_MONOTONIC, &room->timeout) < 0)
                return ROOM_ERROR_CLOCK;
            room->state = Select_Character;
            room->timeout.tv_sec += 10;
            room->timeout_used = 1;
            break;

        case Select_Character:            
            if(clock_gettime(CLOCK_MONOTONIC, &room->timeout) < 0)
                return ROOM_ERROR_CLOCK;
            room->timeout.tv_sec += 2;
            room->state = Select_Character_Countdown;
            room->timeout_used = 1;
            break;

        case Select_Character_Countdown:
            
            if(clock_gettime(CLOCK_MONOTONIC, &room->timeout) < 0)
                return ROOM_ERROR_CLOCK;
            int mem_id[ROOM_MAX_PLAYERS], character_select[ROOM_MAX_PLAYERS];
            for(int i = 0; i < ROOM_MAX_PLAYERS; i++){ 
                mem_id[i] = i;
                if(room->player[i].client_fd == -1) mem_id[i] = -1;
                character_select[i] = room->player[i].character_id;
            }
            int r = game_init(&(room->game), room->client_cnt, mem_id, character_select);
            if(r < 0){
                printf("game_init_error\n");
                return r;
            }
            room->timeout.tv_sec += 3;
            room->state = Game_Start_Countdown;
            room->timeout_used = 1;
            break;

        case Game_Start_Countdown:
            room->state = Game_Start;
            room->timeout_used = 0;
            break;

        case Game_Start:
            if(clock_gettime(CLOCK_MONOTONIC, &room->timeout) < 0)
                return ROOM_ERROR_CLOCK;
            room->timeout.tv_sec += 3;
            room->state = Game_End_Countdown;
            room->timeout_used = 1;
            break;

        case Game_End_Countdown:
            room->timeout_used = 1;
            if(clock_gettime(CLOCK_MONOTONIC, &room->timeout) < 0)
                return ROOM_ERROR_CLOCK;
            room->timeout.tv_sec += 10;
            room->state = Wait_For_Join;
            for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
                room->player[i].return_ready = 0;
                room->player[i].ready = 0;
            }
            break;

        //case Game_End:
        
        default:
            return ROOM_ERROR_INVALID_STATE;
    }
    return ROOM_SUCCESS;
}

void room_close(void)
{
    Room *room;
    int result = get_room(&room);
    if (result < 0) return;

    for(int i = 0; i < ROOM_MAX_PLAYERS; i++)
        player_reset(&room->player[i]);
    // room->room_owner_fd = -1;
    room->state = Wait_For_Join;
    room->timeout_used = 0;
    room->room_id = -1;
    room->client_cnt = 0;
    free(room);
    myroom = NULL;
}

int room_get_clients(int *output_fds)
{
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;


    if(output_fds == NULL) return ROOM_ERROR_INVALID_ARGUMENT;

    for(int i = 0; i < ROOM_MAX_PLAYERS; i++)
        output_fds[i] = room->player[i].client_fd;
    return room->client_cnt;
}

int room_get_member_id(int connfd)
{
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    int player_index;

    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;

    player_index = find_player_index(room, connfd);
    if(player_index < 0) return player_index;
    return player_index;
}

int room_get_return_member_id(int connfd)
{
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    int player_index;

    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;

    player_index = find_player_index(room, connfd);
    if(player_index < 0) return player_index;
    if(room->player[player_index].return_ready == 0) return -1;
    return player_index;
}

int room_get_state(void)
{
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;


    int state = room -> state;
    return state;
}

int room_get_player_ready(int connfd){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    int player_index;

    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;

    player_index = find_player_index(room, connfd);
    if(player_index < 0) return player_index;
    return room->player[player_index].ready;
}

int room_timeout(GameTimeoutResult *res)
{
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;
    struct timespec now;


    if(room->state != Game_Start){
        if(!room->timeout_used) return ROOM_TIMEOUT_PENDING;
        if(clock_gettime(CLOCK_MONOTONIC, &now) < 0)
            return ROOM_ERROR_CLOCK;

        if(timespec_reached(&now, &room->timeout))
            return ROOM_TIMEOUT_EXPIRED;
        return ROOM_TIMEOUT_PENDING;
    }
    else{
        if(clock_gettime(CLOCK_MONOTONIC, &now) < 0)
            return ROOM_ERROR_CLOCK;
        return game_timeout(&(room->game), res, &now);
    }
}

int select_character(int connfd, int ch_id)
{
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    int player_index;

    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;
    if(ch_id < 0 || ch_id >= ROOM_CHARACTER_COUNT)
        return ROOM_ERROR_INVALID_CHARACTER;

    if(room->state != Select_Character) return ROOM_ERROR_INVALID_STATE;

    player_index = find_player_index(room, connfd);
    if(player_index < 0) return player_index;
    if(room->player[player_index].locked)
        return ROOM_ERROR_ALREADY_LOCKED;

    for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(i == player_index) continue;
        if(room->player[i].character_id == ch_id)
            return ROOM_ERROR_CHARACTER_TAKEN;
    }

    room->player[player_index].character_id = ch_id;
    room->player[player_index].locked = 1;

    int flag = 1;
    for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(room->player[i].client_fd == -1) continue;
        flag &= room->player[i].locked;
    }

    if(flag) return ROOM_ALL_SELECT;

    return ROOM_SUCCESS;
}

int unselect_character(int connfd)
{
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    int player_index;

    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;

    if(room->state != Select_Character) return ROOM_ERROR_INVALID_STATE;

    player_index = find_player_index(room, connfd);
    if(player_index < 0) return player_index;
    if(room->player[player_index].locked == 0)
        return ROOM_ERROR_ALREADY_UNLOCKED;
    int ret = room->player[player_index].character_id;
    room->player[player_index].locked = 0;
    room->player[player_index].character_id = -1;

    return ret;
}

int player_ready(int connfd){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    int player_index;

    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;

    if(room->state != Wait_For_Join) return ROOM_ERROR_INVALID_STATE;

    player_index = find_player_index(room, connfd);
    if(player_index < 0) return player_index;

    if(room->player[player_index].return_ready == 0)
        return ROOM_ERROR_NOT_RETURN;

    if(room->player[player_index].ready)
        return ROOM_ERROR_ALREADY_READY;

    room->player[player_index].ready = 1;

    return ROOM_SUCCESS;

}

int player_unready(int connfd){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    int player_index;

    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;

    if(room->state != Wait_For_Join) return ROOM_ERROR_INVALID_STATE;

    player_index = find_player_index(room, connfd);
    if(player_index < 0) return player_index;

    if(room->player[player_index].return_ready == 0)
        return ROOM_ERROR_NOT_RETURN;

    if(room->player[player_index].ready == 0)
        return ROOM_ERROR_ALREADY_UNREADY;

    room->player[player_index].ready = 0;

    return ROOM_SUCCESS;

}

int room_all_ready(void){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;


    if(room->state != Wait_For_Join) return ROOM_ERROR_INVALID_STATE;

    int num = 0, flag = 1;
    for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(room->player[i].client_fd == -1) continue;
        flag &= room->player[i].ready;
        num += room->player[i].ready;

    }

    if(flag && num > 1) return ROOM_ALL_READY;
    else return ROOM_SUCCESS;
}

int random_charactor(int connfd){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    int player_index;

    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;

    if(room->state != Select_Character) return ROOM_ERROR_INVALID_STATE;

    player_index = find_player_index(room, connfd);
    if(player_index < 0) return player_index;
    if(room->player[player_index].locked)
        return ROOM_ERROR_ALREADY_LOCKED;

    if(room->player[player_index].character_id == -1){
        
        do{
            int r = rand() % ROOM_CHARACTER_COUNT;
            for(int j = 0; j < ROOM_MAX_PLAYERS; j++){
                if(room->player[j].character_id == r){
                    r = -1;
                    break;
                }
            }
            room->player[player_index].character_id = r;
            room->player[player_index].locked = 1;
        }while(room->player[player_index].character_id == -1);
    }
    return room->player[player_index].character_id;
}

int game_movement(int connfd, char *command, int args, MoveResult *res){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    
    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;

    if(room->state != Game_Start) return ROOM_ERROR_INVALID_STATE;


    int idx = find_player_index(room, connfd);
    if(idx < 0) return idx;

    res->mover_id = idx;

    if(strcmp(command,"MOVE") == 0){
        result = game_player_move(&(room->game), args, res->mover_id, res);
        return result;
    }
    else if(strcmp(command, "PUT_BOMB") == 0){
        result = game_bomb_put(&(room->game), res->mover_id, res);
        return result;
    }
    else if(strcmp(command, "SKILL") == 0){
        result = game_skill_use(&(room->game), res->mover_id, &(res->skill_result));
        return result;
    }


    return ROOM_ERROR_INVALID_ARGUMENT;
}

int game_init_position(int player_id, int *x, int *y){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;


    if(room->state != Game_Start_Countdown) return ROOM_ERROR_INVALID_STATE;

    result = game_get_position(&(room->game), player_id, x, y);
    return result;
}

int game_end_check(int *rank_arr){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

 
    if(room->state != Game_Start) return ROOM_ERROR_INVALID_STATE;


    result = game_end(&(room->game), rank_arr);
    return result;
}

int player_return(int connfd){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    int player_index;

    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;


    if(room->state != Wait_For_Join) return ROOM_ERROR_INVALID_STATE;
    
    player_index = find_player_index(room, connfd);
    if(player_index < 0) return player_index;
    if(room->player[player_index].return_ready == 1) return ROOM_ERROR_ALREADY_RETURN;
    room->player[player_index].return_ready = 1;

    return ROOM_SUCCESS;
}

int kick_player(int connfd){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;

    int player_index;

    if(connfd < 0) return ROOM_ERROR_INVALID_ARGUMENT;

    if(room->state != Wait_For_Join) return ROOM_ERROR_INVALID_STATE;
    
    player_index = find_player_index(room, connfd);
    if(player_index < 0) return player_index;

    if(room->player[player_index].return_ready == 1)
        return ROOM_ERROR_ALREADY_RETURN;

    return room_leave(connfd);
}

int room_return_end(void){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;


    if(room->state != Wait_For_Join) return ROOM_ERROR_INVALID_STATE;
    
    room->timeout_used = 0;

    return ROOM_SUCCESS;
}

int game_map_id(void){
    Room *room;
    get_room(&room);

    return room->game.map_id;

}

int room_add_robot(void){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;
    if(room->client_cnt != 1) return ROOM_ERROR_INVALID_STATE;
    result = room_join(robot_fd);
    if (result < 0) return result;
    room->robot_exist = 1;
    return player_ready(robot_fd);

}

int room_has_robot(void){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;
    return room->robot_exist;
    
}

int room_robot_movement(int *dir){
    Room *room;
    int result = get_room(&room);
    if(result < 0) return result;
    if(room->state != Game_Start) return ROOM_ERROR_INVALID_STATE;
    if(!room->robot_exist) return 0;

    int self = find_player_index(room, robot_fd);
    if(self < 0) return 0;
    return robot_decide(&room->game, self, dir);
}

int room_remove_robot(void){
    Room *room;
    int result = get_room(&room);
    if (result < 0) return result;
    if (!room->robot_exist) return 0;
    return room_leave(robot_fd);
}
