/*
 * game_types.h：對戰模組共用資料型別。
 * 整體實作順序：第 5 階段，在 game、map、movement 之前。
 * 1. 定義玩家識別、座標、方向與地圖格子型別。
 * 2. 定義玩家本局狀態：位置、存活、暈眩期限與炸彈額度。
 * 3. 隨炸彈及技能階段補上炸彈、冷卻與持續效果資料型別。
 * 4. 明確記錄座標、時間與長度單位。
 * 不放 socket 或接收 buffer；房間階段由 room 統一保存。
 * 不定義全域狀態，避免模組間循環包含。
 */

#ifndef GAMETYPE_H
#define GAMETYPE_H

#include "unp.h"
#include "common.h"

#define robot_fd 1000000

typedef enum {
    Game_SUCCESS = 1,
    Game_SUCCESS_OTHER_BOMB_EXPLODE = 2,
    Game_ERROR_NO_MORE_BOMB = -35,
    Game_ERROR = -31,
    Game_ERROR_NO_PLAYER = -32,
    Game_ERROR_MAP_CREATE_ERROR = -33,
    Game_ERROR_INVAILD_PLAYER = -34,
    Game_ERROR_INVAILD_STATE = -36,
    Game_ERROR_INVAILD_MOVE = -37,
    Game_ERROR_HIT = -38, //相撞
    Game_ERROR_MAX_BOMB_FOR_PLAYER = -39,
    Game_ERROR_CLOCK = -40,
    Game_ERROR_MAX_BOMB = -41,
    Game_ERROR_INVAILD_BOMB = -42, 
    Game_ERROR_BOMB_EXIST = -43,
    Game_ERROR_SKILL_NOT_ENABLE = -44,
    Game_ERROR_SKILL_USING = -45,
    Game_ERROR_NOT_PASSIVE_SKILL = -46,
    Game_ERROR_INVALID_SKILL = -47,
    Game_ERROR_NOT_ACTIVE_SKILL = -48,
    Game_ERROR_PASSIVE_USED = -49,
    Game_ERROR_TIMEOUT_NONEED = -50,
    Game_ERROR_MAP = -51
} GameResult;

typedef struct{
    SkillType type;
    int is_success, need_teleport;
    XY portal_pos;
}GameSkillResult;

typedef struct {
    int mover_id, bomb_id;
    XY mover_pos, temp_pos, direction_pos;

    int collided;
    int affect_num;
    int other_id[ROOM_MAX_PLAYERS - 1];
    XY other_pos[ROOM_MAX_PLAYERS - 1];

    PlayerState mover_state;
    GameSkillResult skill_result;
} MoveResult;

typedef struct bomb{
    XY pos;
    struct timespec timeout;
    int powerful, owner, used;// powerful for skill
}Bomb;

typedef struct game
{
    GamePlayer player[4];
    int rank[4];
    Bomb bomb[maxbomb];
    int player_cnt;
    TileType map[20][20];
    int map_length, portal_on_field, map_id;
    XY portal_pos;
}Game;


typedef struct{
    int explode_area[mapLength][mapLength], player_dead[ROOM_MAX_PLAYERS], is_player_dead;
    XY bomb_pos;
}GameExplodeResult;

typedef struct{
    int is_dizzy_recover, dizzy_recover_arr[ROOM_MAX_PLAYERS], player_all_dead, player_win, alive_id;
    int bomb_explode_num, bomb_explode_arr[maxbomb];
    GameExplodeResult bomb_explode_res[maxbomb];
    int skill_use[ROOM_MAX_PLAYERS], skill_end[ROOM_MAX_PLAYERS], skill_cd_end[ROOM_MAX_PLAYERS], skill_broadcast[ROOM_MAX_PLAYERS], skill_is_relocate[ROOM_MAX_PLAYERS];
    XY skill_relocate;
}GameTimeoutResult;



#endif