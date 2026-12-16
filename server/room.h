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
#include <stdlib.h>
#include "game.h"
#include "common.h"
#include "robot.h" 

typedef enum {
    ROOM_SUCCESS = 1,
    ROOM_ALL_READY = 2,
    ROOM_ALL_SELECT = 3,
    ROOM_ALL_RETURN = 4,
    ROOM_ERROR_NOT_FOUND = -1,
    ROOM_ERROR_INVALID_STATE = -2,
    ROOM_ERROR_INVALID_ID = -3,
    ROOM_ERROR_ALREADY_LOCKED = -4,
    ROOM_ERROR_INVALID_CHARACTER = -5,
    ROOM_ERROR_CHARACTER_TAKEN = -6,
    ROOM_ERROR_CLOCK = -7,
    ROOM_ERROR_NOT_MEMBER = -8,
    ROOM_ERROR_FULL = -9,
    ROOM_ERROR_ALREADY_MEMBER = -10,
    ROOM_ERROR_NO_SLOT = -11,
    ROOM_ERROR_INVALID_ARGUMENT = -12,
    ROOM_ERROR_ALLOCATION = -13,
    ROOM_ERROR_ALREADY_READY = -14,
    ROOM_ERROR_NOT_RETURN = -15,
    ROOM_ERROR_ALREADY_RETURN = -16,
    ROOM_ERROR_ALREADY_UNREADY = -17,
    ROOM_ERROR_ALREADY_UNLOCKED = -18
} RoomResult;

typedef enum {
    ROOM_TIMEOUT_PENDING = 0,
    ROOM_TIMEOUT_EXPIRED = 1
} RoomTimeoutResult;

typedef struct{
    int character_id, ready, locked, client_fd, return_ready;
}Player;

typedef struct{
    struct timespec timeout;
    int timeout_used, room_id, client_cnt, robot_exist;
    Player player[ROOM_MAX_PLAYERS];
    State state;
    Game game;
}Room;

int room_init(int connfd, int roomid);

int room_join(int connfd);

int room_leave(int connfd);

int room_change_state(void);

void room_close(void);

int room_get_clients(int *output_fds);

int room_get_member_id(int connfd);

int room_get_return_member_id(int connfd);

int room_get_player_ready(int connfd);

int room_get_state(void);

int room_timeout(GameTimeoutResult *res);

int player_ready(int connfd);

int select_character(int connfd, int ch_id);

int random_charactor(int connfd);

int game_movement(int connfd, char *command, int args, MoveResult *res);

int game_init_position(int player_id, int *x, int *y);

int game_end_check(int *rank_arr);

void room_disconnect(int connfd);

int room_rollback_state(void);

int player_return(int connfd);

int kick_player(int connfd);

int room_return_end(void);

int room_all_ready(void);

int player_unready(int connfd);

int unselect_character(int connfd);

int game_map_id(void);

int room_add_robot(void);

int room_has_robot(void);

int room_robot_movement(int *dir);

int room_remove_robot(void);
#endif
