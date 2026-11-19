/*
 * server.h：伺服器流程整合
 * 整體實作順序：第 3 階段。
 * 宣告本模組對外資料型別、函式介面與回傳結果；不放全域變數定義。
 * 模組內實作順序：
 * 1. 保存 Network、Room 與連線到玩家的對應關係。V
 * 2. 初始化各模組，執行主迴圈；每輪接收資料、取出完整訊息、呼叫 protocol，再分派給 room 或 game。V
 * 3. 使用單調時間更新倒數、炸彈、暈眩與冷卻；沒有網路事件時仍需更新。
 * 4. 將遊戲結果編碼後傳送或廣播；處理加入、離線與結束清理。V
 */

#ifndef SERVER_H
#define SERVER_H

#include "network.h"
#include "protocol.h"
#include "room.h"

int server_main(Network *net);

#endif
