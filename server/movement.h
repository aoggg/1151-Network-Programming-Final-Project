/*
 * movement.h：移動、碰撞與暈眩
 * 整體實作順序：第 8 階段。
 * 宣告本模組對外資料型別、函式介面與回傳結果；不放全域變數定義。
 * 模組內實作順序：
 * 1. 先定義座標單位、移動速度與輸入頻率規則。
 * 2. 驗證玩家存活、暈眩狀態、地圖邊界、牆與炸彈阻擋。
 * 3. 更新合法位置；處理玩家相撞及暈眩期限。
 * 4. 定義同時移動、交換位置與出生重疊等邊界規則。
 * 5. 回報位置與狀態變化，不直接傳送網路訊息。
 */


#ifndef MOVE_H
#define MOVE_H

#include "unp.h"
#include "game_types.h"
#include "map.h"

int move(Game *game, direction dir, MoveResult *res);

int hit_test(Game *game, MoveResult *res, XY newpos);

int teleport_move(Game *game, int player_id);
#endif