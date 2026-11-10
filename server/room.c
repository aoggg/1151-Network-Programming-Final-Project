#include "room.h"


static Room *room_arr[Max_room] = {NULL};

int room_init(int connfd){
    Room *room = malloc(sizeof(Room));
    if(room == NULL) return -1;
    for(int i = 0; i < Max_room; i++){
        if(room_arr[i] == NULL){
            room_arr[i] = room;
            room->client_fd[0] = connfd;
            for(int i = 1; i < 4; i++) room->client_fd[i] = -1;
            room->room_owner_fd = connfd;
            room->state = Wait_for_join;
            room->timeout_used = 0;
            room->room_id = i;
            room->client_cnt = 1;
            return i;//return room id
        }
    }
    free(room);
    return -1;//no new room
}

int room_join(int roomid, int connfd){
    if(0 > roomid || roomid >= Max_room) return -3;//invaild room
    Room *room = room_arr[roomid];
    if(room == NULL) return -1; //room not exist
    if(room->state != Wait_for_join) return -2; //already in game
    for(int i = 0; i < 4; i++){
        if(room->client_fd[i] == -1){
            room->client_fd[i] = connfd;
            room->client_cnt += 1;
            return roomid;//
        }
    }
    return -10; //room full
    
}

int room_leave(int roomid, int connfd){
    if(0 > roomid || roomid >= Max_room) return -3;//invaild room

    Room *room = room_arr[roomid];
    if(room == NULL) return -1; //room not exist

    for(int i = 0; i < 4; i++){
        if(room->client_fd[i] == connfd){
            room->client_fd[i] = -1;
            room->client_cnt -= 1;
            for(int j = i ; j < 3; j++)
                room->client_fd[j] = room->client_fd[j + 1];
            room->client_fd[3] = -1;

            if(room ->client_cnt == 0){
                room_close(roomid);
            }
            else if(room->room_owner_fd == connfd){
                room->room_owner_fd = room->client_fd[0];
            }
            return 1;//exist success
        }
    }
    return -10;//client not in room

}

int room_change_state(int roomid){
    if(0 > roomid || roomid >= Max_room) return -3;//invaild room
    Room *room = room_arr[roomid];
    if(room == NULL) return -1; //room not exist
    switch(room->state){
        case (Wait_for_join):{

            // 取得開始時間
            clock_gettime(CLOCK_MONOTONIC, &room->timeout);

            room->state = Select_Charater;

            room->timeout.tv_sec +=  10;
            room->timeout_used = 1;
            break;
        }
        case (Select_Charater):{

            // 取得開始時間
            clock_gettime(CLOCK_MONOTONIC, &room->timeout);
            room->state = Game_start;
            room->timeout.tv_sec += 70;
            room->timeout_used = 1;
            break;
        }
        case (Game_start):{
            room->state = Game_end;
            
            room->timeout_used = 0;
            break;
        }
        case (Game_end):{
            room->state = Wait_for_join;
            room->timeout_used = 0;
            break;
        }
        default:{
            return -1;
        }
    }
    return 1;

}

void room_close(int roomid){
    if(0 > roomid || roomid >= Max_room) return;//invaild room

    if(room_arr[roomid] == NULL) return;
    Room *room = room_arr[roomid];
    for(int i = 0; i < 4; i++) room->client_fd[i] = -1;
    room->room_owner_fd = -1;
    room->state = Wait_for_join;
    room->timeout_used = 0;
    room->room_id = -1;
    room_arr[roomid] = NULL;
    free(room);
}

int room_get_clients(int roomid, int *output_fds){
    if(output_fds == NULL) return -1;
    if(0 > roomid || roomid >= Max_room) return -3;//invaild room
    Room *room = room_arr[roomid];
    if(room == NULL) return -1; //room not exist
    for(int i = 0; i < 4; i++){
        output_fds[i] = room->client_fd[i];
    }
    return room->client_cnt;
}