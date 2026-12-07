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

接著房內所有成員會收到最新的 ROOM_MEMBERS 快照（見 3.2）。之後 Server 只對新加入的玩家補送房內已經 Ready 的成員，每位一則：

~~~text
PLAYER_READY <member_id> 1\n
~~~

尚未 Ready 的成員不會補送；原本就在房內的成員不會收到這些補送訊息。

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

| 錯誤碼 | 情況 |
|---|---|
| INVAILD_STATE | 玩家處於暈眩（dizzy）或已死亡。 |
| INVAILD_MOVE | 目標格超出地圖（0 到 19 以外）或不是空地（牆、可破壞牆或炸彈）。 |

### 2.7 放置炸彈

~~~text
PUT_BOMB\n
~~~

不帶參數，炸彈放在玩家目前所在的格子。PUT_BOMB 只在 Game_Start 狀態合法。

操作被 Server 接受時：

~~~text
OK PUT_BOMB\n
~~~

接著房內所有 Client（包含放置者）都會收到 BOMB ... PUT_AT（見 3.9）。

可能的錯誤：

~~~text
ERROR PUT_BOMB NOT_IN_ROOM\n
ERROR PUT_BOMB INVALID_ROOM_STATE\n
ERROR PUT_BOMB INVAILD_PLAYER\n
ERROR PUT_BOMB INVAILD_STATE\n
ERROR PUT_BOMB NO_MORE_BOMB\n
ERROR PUT_BOMB BOMB_EXISTS_HERE\n
ERROR PUT_BOMB MAX_BOMB\n
~~~

| 錯誤碼 | 情況 |
|---|---|
| INVAILD_STATE | 玩家處於暈眩（dizzy）或已死亡。 |
| NO_MORE_BOMB | 該玩家場上未爆炸的炸彈已達上限（每人 15 顆）。 |
| BOMB_EXISTS_HERE | 腳下這格已經有炸彈。 |
| MAX_BOMB | 整場炸彈數已達上限（60 顆）。 |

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

除了 READY 成功時的廣播，新玩家加入房間時也會單獨收到其他已 Ready 成員的 PLAYER_READY（見 2.2），Client 應以同一套邏輯處理。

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
| 4 | Game_Start | 遊戲操作階段，MOVE、PUT_BOMB 在此階段合法。 |
| 5 | Game_End | 遊戲結束。 |

目前已驗證流程：

~~~text
全員 READY
→ STATE_CHANGE_TO 1
→ 全員 SELECT 或選角逾時
→ STATE_CHANGE_TO 2
→ STATE_CHANGE_TO 3
→ 每位玩家一則 PLAYER <member_id> MOVE_TO <x> <y>（初始位置，見 3.6）
→ STATE_CHANGE_TO 4
~~~

Client 可以自行顯示每秒倒數，但必須等待 Server 的下一個 STATE_CHANGE_TO 才能正式切換階段。

進入 Game_Start_Countdown 時，Server 會在 STATE_CHANGE_TO 3 之後廣播每位玩家的初始位置（見 3.6）。地圖仍不會傳送，Client 端需和 Server 使用相同的地圖檔。

### 3.6 正常移動

~~~text
PLAYER <member_id> MOVE_TO <x> <y>\n
~~~

這是 Server 保存並廣播的權威位置。

同一則訊息也用來告知初始位置：房間進入 Game_Start_Countdown 時，Server 在 STATE_CHANGE_TO 3 之後，向房內所有 Client 為每位玩家各送一則 MOVE_TO，其座標即為出生點。這些訊息不是玩家的移動操作，Client 應直接把角色放在該位置，不要播放移動動畫。

出生點依成員在房內的順序（不是 member ID）分配：

| 房內順序 | 出生點 (x, y) |
|---:|---|
| 第 1 位 | (0, 0) |
| 第 2 位 | (19, 0) |
| 第 3 位 | (0, 19) |
| 第 4 位 | (19, 19) |

範例：房內有 member 0 與 member 2（member 1 已離開）：

~~~text
STATE_CHANGE_TO 3\n
PLAYER 0 MOVE_TO 0 0\n
PLAYER 2 MOVE_TO 19 0\n
~~~

### 3.7 玩家碰撞

當 MOVE 進入其他玩家所在格時，Server 將這次操作視為已接受，先回覆：

~~~text
OK MOVE\n
~~~

接著依序向房內所有 Client 廣播：

~~~text
PLAYER <mover_id> MOVE_TO <collision_x> <collision_y>\n
PLAYER <mover_id> HIT_AND_MOVE_TO <mover_final_x> <mover_final_y>\n
PLAYER <other_id_1> HIT_AND_MOVE_TO <other_1_final_x> <other_1_final_y>\n
[PLAYER <other_id_2> HIT_AND_MOVE_TO <other_2_final_x> <other_2_final_y>\n]
[PLAYER <other_id_3> HIT_AND_MOVE_TO <other_3_final_x> <other_3_final_y>\n]
~~~

- 第一則 MOVE_TO 是碰撞動畫的接觸位置，也就是撞人者原本要前往的格子；它不是撞人者的最終位置。
- 第二則起的 HIT_AND_MOVE_TO 是 Server 保存的最終位置：先是撞人者，接著依連鎖順序列出每位被撞的玩家。被撞玩家的數量為 1 到 3 人，所以碰撞廣播共 3 到 5 則。
- Client 應依序播放移動、碰撞和擊退動畫，並以 HIT_AND_MOVE_TO 的位置更新權威狀態。

碰撞規則：

1. 撞人者退回移動前的格子。
2. 被撞者朝撞人者的移動方向被推一格。
3. 若被推的目標格上有其他玩家，該玩家也會被同方向推一格（連鎖）；前一位被撞者停在被推到的格子上。
4. 若連鎖中最後一位被撞者的目標格是牆、可破壞牆、炸彈或超出地圖，整條連鎖上的被撞者都不移動，維持原位。
5. 碰撞後，撞人者與所有被撞者都進入 dizzy，約 1 秒後恢復（見 3.8）。被撞者若原本已在 dizzy，暈眩期限不會重新計算。
6. 已死亡的玩家不參與碰撞，可直接穿過。

範例：A（member 0）在 (16,0) 向右撞到 B（member 1）在 (17,0)，B 右方為空地：

~~~text
OK MOVE\n
PLAYER 0 MOVE_TO 17 0\n
PLAYER 0 HIT_AND_MOVE_TO 16 0\n
PLAYER 1 HIT_AND_MOVE_TO 18 0\n
~~~

### 3.8 暈眩恢復

~~~text
PLAYER <member_id> DIZZY_RECOVER\n
~~~

玩家的暈眩期限到期時，Server 將其狀態恢復為正常，並向房內所有 Client 廣播此訊息。每次暈眩只會送出一則。

- 暈眩期間該玩家的 MOVE 會回覆 ERROR MOVE INVAILD_STATE。
- 收到 DIZZY_RECOVER 後，該玩家才可以再次移動。
- 同一次碰撞中的多位玩家通常會在同一輪一起恢復，訊息順序不保證。

### 3.9 放置炸彈

~~~text
BOMB <bomb_id> PUT_AT <x> <y>\n
~~~

- bomb_id 是 Server 分配的炸彈編號（0 到 59），不是 member ID。Server 使用目前最小的空編號，炸彈爆炸後編號會被重複使用，所以 Client 收到 EXPLODES_AT 後就應刪除該編號的炸彈。
- x、y 是炸彈所在格，也就是放置者當下的位置。
- 炸彈約 5 秒後爆炸（見 3.10）。
- 放置者可以停在炸彈上，也可以離開；離開後包含放置者在內的所有玩家都不能走進或被推進該格，直到它爆炸。

範例：member 0 在 (0,0) 放下第一顆炸彈：

~~~text
OK PUT_BOMB\n
BOMB 0 PUT_AT 0 0\n
~~~

### 3.10 炸彈爆炸

炸彈到期時，Server 依序向房內所有 Client 廣播：

~~~text
BOMB <bomb_id> EXPLODES_AT <x> <y>\n
[WALL_BREAK_AT <x> <y>\n ...]
[PLAYER <member_id> DIE\n ...]
~~~

- EXPLODES_AT 一定是第一則，x、y 是炸彈位置；炸彈格隨即變回空地。
- 之後是這顆炸彈炸掉的每一面可破壞牆，該格變為空地。
- 最後是被炸死的每位玩家。
- 同一輪有多顆炸彈爆炸時，依 bomb_id 由小到大，每顆炸彈各自送出上面一組訊息。

爆炸範圍：

1. 以炸彈為中心的十字形，上下左右各 2 格，含炸彈本身那格。
2. 碰到地圖邊界或不可破壞的牆就停止，牆後的格子不受影響。
3. 碰到可破壞的牆會將其炸掉（WALL_BREAK_AT），且爆炸不會被可破壞的牆擋住，會繼續往後延伸到滿 2 格（牆後的玩家也會被炸到）。
4. 範圍內所有存活玩家死亡（包含放置者自己）。
5. 目前沒有連鎖引爆：範圍內的其他炸彈不會提前爆炸。

死亡後：

- 該玩家的 MOVE、PUT_BOMB 會回覆 ERROR ... INVAILD_STATE。
- 死亡玩家不參與碰撞，其他玩家可以穿過他所在的格子。
- 他放在場上的炸彈仍會照常爆炸。

範例：bomb 0 在 (5,2)，下方 (5,3) 為可破壞牆，member 1 站在 (3,2)：

~~~text
BOMB 0 EXPLODES_AT 5 2\n
WALL_BREAK_AT 5 3\n
PLAYER 1 DIE\n
~~~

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
- STATE_CHANGE_TO 3 之後、STATE_CHANGE_TO 4 之前收到的 MOVE_TO 是初始位置，應直接放置角色。
- 碰撞時應完整處理 MOVE_TO 與其後所有連續的 HIT_AND_MOVE_TO（共 3 到 5 則），再以 HIT_AND_MOVE_TO 保存每位玩家的最終位置。
- 收到 HIT_AND_MOVE_TO 的玩家進入暈眩，直到收到該玩家的 DIZZY_RECOVER 為止。
- 以 bomb_id 管理場上炸彈：收到 PUT_AT 時新增，收到同編號的 EXPLODES_AT 時移除（編號會被重複使用）。
- 爆炸範圍由 Client 依 3.10 的規則與本地地圖自行計算來播放火焰動畫；牆與玩家狀態以 WALL_BREAK_AT、PLAYER DIE 為準。
- 收到 PLAYER DIE 後，該玩家不能再操作。
