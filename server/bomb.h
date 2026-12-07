/*
 * bomb.h：炸彈與爆炸
 * 整體實作順序：第 9 階段。
 * 宣告本模組對外資料型別、函式介面與回傳結果；不放全域變數定義。
 * 模組內實作順序：
 * 1. 驗證放置位置、玩家狀態與可用炸彈數量。
 * 2. 放置後扣除數量，記錄擁有者與爆炸截止時間。
 * 3. 時間到時計算爆炸範圍、牆壁阻擋與可破壞牆影響。
 * 4. 回報受影響玩家，由 game 統一處理死亡；回收炸彈數量。
 * 5. 定義是否連鎖引爆、爆炸持續時間與擁有者離線後的處理。
 */

#ifndef BOMB_H
#define BOMB_H

#include "unp.h"
#include "game_types.h"
#include "map.h"

int bomb_put(Game *game, int player_id, MoveResult *res);

int bomb_explode(Game *game, int bomb_id, GameExplodeResult *res);

#endif