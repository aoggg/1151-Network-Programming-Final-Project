/*
 * skill.h：四個技能與冷卻
 * 整體實作順序：第 11 階段。
 * 宣告本模組對外資料型別、函式介面與回傳結果；不放全域變數定義。
 * 模組內實作順序：
 * 1. 先與 Client 確認四個技能各自的效果、目標、距離、持續時間與冷卻。
 * 2. 先完成第一個技能的施放驗證、效果與冷卻，再依序完成第二至第四個。
 * 3. 驗證玩家存活、階段、暈眩、目標與冷卻等條件。
 * 4. 使用截止時間管理持續效果及冷卻，回報技能與狀態變化。
 * 5. 處理技能互動、死亡、離線與重開時的效果清理；不直接操作 socket。
 */

#ifndef SKILL_H 
#define SKILL_H

#include "unp.h"
#include "game_types.h"
#include "common.h"
#include "movement.h"

void skill_init(Game *game, int player_id);

int skill_used(Game *game, int player_id, int call_by_user, GameSkillResult *res);

int skill_timeout_reaching(Game *game, int player_id);

int find_nearest_road(Game *game, int playerid, XY *moveto);
#endif