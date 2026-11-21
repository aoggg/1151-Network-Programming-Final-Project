# Client／Server 通訊協定

本文件描述 Client 串接目前 Server 時實際支援的訊息格式。

## 1. 設計原則

目前使用 TCP 單行文字協定。

- 指令名稱使用 ASCII 大寫字母。
- 指令和參數以一個或多個空白分隔。
- 每則訊息必須以 \n 結尾。
- 每行最多 999 bytes，不包含字串結尾 \0。
- 整數使用十進位文字表示。
- Client 不傳送 fd 或 member ID；玩家身分由 TCP 連線決定。
- TCP 不保留訊息邊界。一次 read() 可能取得部分訊息或多行訊息。
- Client 必須累積接收資料，再依 \n 逐行處理。
- Client 同時只會位於一間房，因此房內事件不重複攜帶 room ID。
- 房間狀態、玩家位置與碰撞結果以 Server 訊息為準。

## 2. Client 傳送的指令

### 2.1 建立房間

~~~text
ROOM_CREATE\n
~~~

成功：

~~~text
OK ROOM_CREATE <room_id> <member_id>\n
~~~

可能的錯誤：

~~~text
ERROR ROOM_CREATE ALREADY_IN_ROOM\n
ERROR ROOM_CREATE NO_ROOM_SLOT\n
~~~

### 2.2 加入房間

~~~text
ROOM_JOIN <room_id>\n
~~~

成功回覆包含房間編號與該玩家在房內的 member ID：

~~~text
OK ROOM_JOIN <room_id> <member_id>\n
~~~

可能的錯誤：

~~~text
ERROR ROOM_JOIN ALREADY_IN_ROOM\n
ERROR ROOM_JOIN INVALID_ROOM_ID\n
ERROR ROOM_JOIN ROOM_NOT_FOUND\n
ERROR ROOM_JOIN ROOM_NOT_JOINABLE\n
ERROR ROOM_JOIN ROOM_FULL\n
ERROR ROOM_JOIN INVALID_ARGUMENT\n
~~~

### 2.3 離開房間

~~~text
ROOM_LEAVE\n
~~~

成功：

~~~text
OK ROOM_LEAVE <room_id>\n
~~~

目前只允許在等待加入階段離房。

可能的錯誤：

~~~text
ERROR ROOM_LEAVE NOT_IN_ROOM\n
ERROR ROOM_LEAVE ROOM_ERROR\n
~~~

### 2.4 準備

~~~text
READY\n
~~~

成功：

~~~text
OK READY\n
~~~

成功後，房內所有 Client 都會收到：

~~~text
PLAYER_READY <member_id> 1\n
~~~

至少需要兩位玩家，而且所有玩家都 Ready，房間才會進入選角階段。

可能的錯誤：

~~~text
ERROR READY NOT_IN_ROOM\n
ERROR READY ALREADY_READY\n
ERROR READY INVALID_ROOM_STATE\n
ERROR READY ROOM_ERROR\n
~~~

### 2.5 選擇並鎖定角色

~~~text
SELECT <character_id>\n
~~~

目前合法 character_id 為 0 到 3，且同房角色不能重複。SELECT 成功後會立即鎖定。

成功：

~~~text
OK SELECT\n
~~~

成功後，房內所有 Client 都會收到：

~~~text
PLAYER_SELECTED <member_id> <character_id> 1\n
~~~

可能的錯誤：

~~~text
ERROR SELECT NOT_IN_ROOM\n
ERROR SELECT INVALID_ROOM_STATE\n
ERROR SELECT INVALID_CHARACTER_ID\n
ERROR SELECT CHARACTER_UNAVAILABLE\n
ERROR SELECT ALREADY_LOCKED\n
ERROR SELECT ROOM_ERROR\n
~~~

### 2.6 移動

~~~text
MOVE <direction>\n
~~~

Client 只傳送移動方向，不傳座標。方向值如下：

| direction | 方向 |
|---:|---|
| 0 | 上 |
| 1 | 下 |
| 2 | 左 |
| 3 | 右 |

MOVE 只在 Game_Start 狀態合法。

操作被 Server 接受時：

~~~text
OK MOVE\n
~~~

正常移動後，房內所有 Client（包含操作玩家）都會收到：

~~~text
PLAYER <member_id> MOVE_TO <x> <y>\n
~~~

x、y 是 Server 驗證後的權威格子座標，目前範圍皆為 0 到 19。

可能的錯誤：

~~~text
ERROR MOVE NOT_IN_ROOM\n
ERROR MOVE INVALID_ROOM_STATE\n
ERROR MOVE INVAILD_PLAYER\n
ERROR MOVE INVAILD_STATE\n
ERROR MOVE INVAILD_MOVE\n
~~~

目前實作中的 INVAILD_* 拼字即為線上實際傳送內容，Client 應先依此處理。

## 3. Server 主動訊息

### 3.1 操作成功與失敗

~~~text
OK <request_name> [value...]\n
ERROR <request_name> <error_code>\n
~~~

Client 收到對應的 OK 後，才能把該請求視為已接受。Server 主動廣播可能緊接在 OK 後面，甚至出現在同一次 read()。

若整行無法解析，ERROR 的 request_name 為 COMMAND。

### 3.2 房間成員快照

~~~text
ROOM_MEMBERS <room_id> <member_count> <member_id...>\n
~~~

建立、加入、離開或斷線後，Server 會向房內成員廣播最新快照。

目前 member ID：

- 範圍為 0 到 3。
- 不是 fd，也不是 Network Client slot。
- 玩家仍在房間時保持不變，即使 Server 壓縮內部 Room 陣列。
- 玩家離房後，空出的 ID 可以由之後加入的玩家重用。

範例：

~~~text
ROOM_MEMBERS 0 2 0 1\n
~~~

### 3.3 玩家 Ready

~~~text
PLAYER_READY <member_id> <ready>\n
~~~

目前 Ready 成功時 ready 為 1。

### 3.4 玩家選角

~~~text
PLAYER_SELECTED <member_id> <character_id> <locked>\n
~~~

目前 SELECT 成功或選角逾時自動分配後，locked 為 1。

### 3.5 房間階段改變

~~~text
STATE_CHANGE_TO <state>\n
~~~

| state | 名稱 | 用途 |
|---:|---|---|
| 0 | Wait_For_Join | 等待玩家加入與 Ready。 |
| 1 | Select_Character | 玩家選角，最長約 10 秒。 |
| 2 | Select_Character_Countdown | 選角完成後約 2 秒過場。 |
| 3 | Game_Start_Countdown | 遊戲開始前約 3 秒倒數。 |
| 4 | Game_Start | 遊戲操作階段，MOVE 在此階段合法。 |
| 5 | Game_End | 遊戲結束。 |

目前已驗證流程：

~~~text
全員 READY
→ STATE_CHANGE_TO 1
→ 全員 SELECT 或選角逾時
→ STATE_CHANGE_TO 2
→ STATE_CHANGE_TO 3
→ STATE_CHANGE_TO 4
~~~

Client 可以自行顯示每秒倒數，但必須等待 Server 的下一個 STATE_CHANGE_TO 才能正式切換階段。

目前 STATE_CHANGE_TO 4 不攜帶地圖與出生位置快照，Client 端仍需和 Server 使用相同地圖與初始化約定。

### 3.6 正常移動

~~~text
PLAYER <member_id> MOVE_TO <x> <y>\n
~~~

這是 Server 保存並廣播的權威位置。

### 3.7 玩家碰撞

當 MOVE 進入其他玩家所在格時，Server 將這次操作視為已接受，先回覆：

~~~text
OK MOVE\n
~~~

接著依序向房內所有 Client 廣播：

~~~text
PLAYER <mover_id> MOVE_TO <collision_x> <collision_y>\n
PLAYER <mover_id> HIT_AND_MOVE_TO <mover_final_x> <mover_final_y>\n
PLAYER <other_id> HIT_AND_MOVE_TO <other_final_x> <other_final_y>\n
~~~

第一則 MOVE_TO 是碰撞動畫的接觸位置；後兩則 HIT_AND_MOVE_TO 是 Server 保存的最終位置。Client 應依序播放移動、碰撞和擊退動畫，並以前述最終位置更新權威狀態。

目前首次碰撞後，兩位玩家都會進入 dizzy。暈眩恢復及多重碰撞尚未納入目前協定流程。

## 4. 指令解析錯誤

~~~text
ERROR COMMAND <parse_error>\n
~~~

| 錯誤碼 | 意義 |
|---|---|
| EMPTY | 空行或沒有指令名稱。 |
| UNKNOWN_COMMAND | 未知指令。 |
| ARGUMENT_COUNT | 缺少參數或有多餘參數。 |
| INVALID_INTEGER | 參數不是合法整數，或 MOVE 方向不在 0 到 3。 |
| OUT_OF_RANGE | 整數超出 C int 範圍。 |

## 5. Client 處理要求

- 累積 TCP 資料並逐行解析，不能假設一次 recv() 對應一則訊息。
- 房間操作應等待 OK 或 ERROR，再進行依賴該結果的下一步。
- 廣播也會傳給事件發起者。
- Client 應以 member ID 管理房內角色，不應使用成員清單的位置當作 ID。
- 正常 MOVE 以 MOVE_TO 座標為準。
- 碰撞時應完整處理三則連續廣播，再以兩則 HIT_AND_MOVE_TO 保存最終位置。
