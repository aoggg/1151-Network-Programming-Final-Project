/*
 * room.h：房間與階段狀態機
 * 整體實作順序：第 4 階段。
 * 宣告本模組對外資料型別、函式介面與回傳結果；不放全域變數定義。
 * 模組內實作順序：
 * 1. 管理最多四位成員、加入、離開與 ready。 V
 * 2. 管理 Lobby、Character Select、Playing、Game Over 階段及合法轉換。 V
 * 3. 處理選角、鎖定、選角倒數、到時自動選角與全員鎖定開始。 
 * 4. 開始時初始化本局；結算後支援回大廳或清除選角與本局狀態再來一局。
 * 5. 定義各階段離線行為、最低開始人數與角色是否允許重複。 
 */

#ifndef ROOM_H
#define ROOM_H

#include "unp.h"

#define Max_room 1

typedef enum{
    Select_Charater = 1,
    Game_start = 2,
    Game_end = 3,
    Wait_for_join = 0
}State;

typedef struct{
    struct timespec timeout;
    int client_fd[4], room_owner_fd, timeout_used, room_id, client_cnt;
    int character[4];
    State state;
}Room;


int room_init(int connfd);

int room_join(int roomid, int connfd);

int room_leave(int roomid, int connfd);

int room_change_state(int roomid);

void room_close(int roomid);

int room_get_clients(int roomid, int *output_fds);

#endif