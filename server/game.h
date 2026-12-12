/*
 * game.h：單局遊戲協調
 * 整體實作順序：第 6 階段。
 * 宣告本模組對外資料型別、函式介面與回傳結果；不放全域變數定義。
 * 模組內實作順序：
 * 1. 初始化本局玩家、出生點、地圖、炸彈與技能狀態。
 * 2. 依玩家身分驗證並分派操作，統一呼叫 movement、bomb、skill。
 * 3. 依時間更新本局狀態，統一套用傷害、死亡與狀態效果。
 * 4. 判斷剩一人生還的勝利與零人生還的平手，回報 room。
 * 5. 清理並重設本局資料；不重建既有網路連線，不直接操作 socket。
 */

#ifndef GAME_H
#define GAME_H

#include "unp.h"
#include "game_types.h"
#include "movement.h"
#include "bomb.h"
#include "map.h"
#include "skill.h"

int game_init(Game *game, int player_cnt, int *playerid, int *character_select);

int game_player_move(Game *game, direction dir, int player_id, MoveResult *res);

int game_bomb_put(Game *game, int player_id, MoveResult *res);

int game_skill_use(Game *game, int player_id, GameSkillResult *sk_res);

int game_timeout(Game *game, GameTimeoutResult *res, struct timespec *now);

int game_get_position(Game *game, int player_id, int *posx, int *posy);

int game_end(Game *game, int *rank);

void game_disconnect(Game *game, int player_id);

#endif