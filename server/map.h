/*
 * map.h：地圖資料與查詢
 * 整體實作順序：第 7 階段。
 * 宣告本模組對外資料型別、函式介面與回傳結果；不放全域變數定義。
 * 模組內實作順序：
 * 1. 載入 maps/arena.txt；先確定地圖格式再實作讀取。
 * 2. 驗證地圖尺寸、格子種類與出生點。
 * 3. 查詢邊界、空地、不可破壞牆與可破壞牆。
 * 4. 提供移動與爆炸所需查詢，修改可破壞牆並回報地圖變化。
 * 5. Server 保有權威地圖狀態；每局可從初始地圖重設。
 */

#ifndef MAP_H
#define MAP_H

#include "unp.h"
#include "game_types.h"
#include "common.h"


int map_init(Game *game, int map_id);

int map_wall_destory(Game *game, XY pos);

int player_in_explode(Game *game, XY pos);

int vaild_move(Game *game, XY pos, direction dir, int is_invisible);

TileType map_return_type(Game *game, XY pos);

#endif