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

### 1.1 連線上限

Server 同時最多接受 4 個連線。第 5 個連線建立後會收到一行：

~~~text
SERVER_FULL\n
~~~

接著 Server 立即關閉該連線。Client 應顯示伺服器已滿，不需要再送任何指令。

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

目前只允許在等待加入階段離房。其他階段要離開只能直接斷線，斷線處理見 3.12。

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

遊戲結束後的回房期內（見 2.8），還沒送 RETURN 的成員不能 READY；因為他們不能 Ready，只要房內還有人沒回房就不會開局。

可能的錯誤：

~~~text
ERROR READY NOT_IN_ROOM\n
ERROR READY ALREADY_READY\n
ERROR READY INVALID_ROOM_STATE\n
ERROR READY ROOM_ERROR\n
~~~

| 錯誤碼 | 情況 |
|---|---|
| ROOM_ERROR | 目前包含「回房期內尚未 RETURN」的情況（尚未給專用錯誤碼）。 |

#### 取消準備

~~~text
UNREADY\n
~~~

不帶參數，取消自己的 Ready。只在等待狀態（Wait_For_Join）合法；因為最後一位 READY 時房間會立刻進入選角，所以不會發生「全員 Ready 後有人取消」的情況。

成功：

~~~text
OK UNREADY\n
~~~

成功後，房內所有 Client 都會收到：

~~~text
PLAYER_READY <member_id> 0\n
~~~

回房期內與 PLAYER_READY ... 1 相同，只送給已回房的成員。之後加入房間的人不會收到這位成員的 Ready 狀態。

可能的錯誤：

~~~text
ERROR UNREADY NOT_IN_ROOM\n
ERROR UNREADY ALREADY_UNREADY\n
ERROR UNREADY INVALID_ROOM_STATE\n
ERROR UNREADY ROOM_ERROR\n
~~~

| 錯誤碼 | 情況 |
|---|---|
| ALREADY_UNREADY | 目前本來就不是 Ready。 |
| INVALID_ROOM_STATE | 房間不在等待狀態（例如已進入選角）。 |
| ROOM_ERROR | 回房期內尚未 RETURN。 |

範例：

~~~text
member 0 → READY
所有人   ← PLAYER_READY 0 1
member 0 → UNREADY
member 0 ← OK UNREADY
所有人   ← PLAYER_READY 0 0
~~~

### 2.5 選擇並鎖定角色

~~~text
SELECT <character_id>\n
~~~

目前合法 character_id 為 0 到 3，且同房角色不能重複。SELECT 成功後會立即鎖定；想換角色時先送 UNSELECT 取消，再重新 SELECT。

每個角色對應一個技能（詳見 2.9）：

| character_id | 技能 | 類型 |
|---:|---|---|
| 0 | 隱形 INVISIBLE | 主動 |
| 1 | 額外一條命 EXTRA_LIFE | 被動 |
| 2 | 傳送 TELEPORT | 主動 |
| 3 | 操作調換 CHANGE_DIRECTION | 主動 |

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

| 錯誤碼 | 情況 |
|---|---|
| CHARACTER_UNAVAILABLE | 該角色已被其他成員選走（取消選角的角色會被釋放，可以再選）。 |
| ALREADY_LOCKED | 自己已經選好角色；要換角色請先 UNSELECT。 |

#### 取消選角

~~~text
UNSELECT\n
~~~

不帶參數，取消自己已鎖定的角色。只在選角狀態（Select_Character）合法；全員選好後房間會立刻進入 Select_Character_Countdown，此時不能再取消。

取消後角色會被釋放，其他成員可以選這個角色，自己也可以再選任何未被占用的角色。全員選好角色前不會進入倒數。取消後到選角時間結束都沒有再選的人，會和其他未選角的人一樣由 Server 自動分配。

成功：

~~~text
OK UNSELECT\n
~~~

成功後，房內所有 Client 都會收到（character_id 是剛剛取消的角色）：

~~~text
PLAYER_SELECTED <member_id> <character_id> 0\n
~~~

可能的錯誤：

~~~text
ERROR UNSELECT NOT_IN_ROOM\n
ERROR UNSELECT ALREADY_UNLOCKED\n
ERROR UNSELECT INVALID_ROOM_STATE\n
~~~

| 錯誤碼 | 情況 |
|---|---|
| ALREADY_UNLOCKED | 還沒有選角色，或已經取消過。 |
| INVALID_ROOM_STATE | 房間不在選角狀態（包含全員選好後的 Select_Character_Countdown）。 |

範例：

~~~text
member 0 → SELECT 2
所有人   ← PLAYER_SELECTED 0 2 1
member 0 → UNSELECT
member 0 ← OK UNSELECT
所有人   ← PLAYER_SELECTED 0 2 0
member 1 → SELECT 2
所有人   ← PLAYER_SELECTED 1 2 1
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
| INVAILD_MOVE | 目標格超出地圖（0 到 19 以外）或不是空地（牆、可破壞牆或炸彈）。隱形中的玩家可以走上炸彈格（見 2.9）。 |

受到操作調換（CHANGE_DIRECTION）影響時，Server 會先把 direction 換成對應的實際方向再移動，MOVE_TO 的座標是實際移動的結果。

### 2.7 放置炸彈

~~~text
PUT_BOMB\n
~~~

不帶參數，炸彈放在玩家目前所在的格子。PUT_BOMB 只在 Game_Start 狀態合法。

操作被 Server 接受時：

~~~text
OK PUT_BOMB <bomb_id>\n
~~~

bomb_id 與接著廣播的 BOMB <bomb_id> PUT_AT 相同。接著房內所有 Client（包含放置者）都會收到 BOMB ... PUT_AT（見 3.9）。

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

### 2.8 結算後回房

~~~text
RETURN\n
~~~

不帶參數。遊戲結束、收到 STATE_CHANGE_TO 0 後的 **10 秒回房期**內使用，表示玩家從結算畫面回到房間。

成功：

~~~text
OK RETURN\n
~~~

接著：

1. **已經回房的成員**（包含自己）收到最新的回房名單 RETURN_MEMBERS（見 3.13）。還沒回房的人不會收到。
2. **只有剛回房的這個人**會收到其他已 Ready 成員的狀態，每位一則 `PLAYER_READY <member_id> 1`（與 2.2 新加入房間時相同）。

回房期內，ROOM_MEMBERS、PLAYER_READY、RETURN_MEMBERS 都**只送給已回房的成員**，名單也只列出已回房的成員；還在結算畫面的人收不到房間的任何更新。回房時再以 RETURN_MEMBERS 與補送的 PLAYER_READY 取得最新狀態。STATE_CHANGE_TO 不受此限制，所有成員都會收到。

回房後才能 READY（見 2.4）。成員 id 不變。

回房期規則：

1. 進入回房期時，Server 已清空所有人的 Ready、角色與鎖定狀態。
2. 回房期內 ROOM_JOIN、ROOM_LEAVE 照常可用。新加入的人視為已回房，可以直接 READY。
3. 所有成員都回房並 READY（至少 2 人）時立刻開局，不必等滿 10 秒。
4. 回房期結束（約 10 秒）時，還沒回房的人被踢出房間：本人收到 KICK（見 3.13），其他人收到 ROOM_MEMBERS。若留下的人都已 READY 且至少 2 人，接著直接 STATE_CHANGE_TO 1。
5. 沒有任何人回房時，所有人都被踢出，房間關閉，房號可以重新使用。
6. 被踢出後不能再用 RETURN；要回同一間房請用 ROOM_JOIN <room_id>，和在大廳加入房間相同（可能拿到不同的 member id，房間滿了或已開局則加入失敗）。

可能的錯誤：

~~~text
ERROR RETURN NOT_IN_ROOM\n          ← 已被踢出、已離開，或從未在房內
ERROR RETURN INVALID_ROOM_STATE\n   ← 房間不在等待狀態（例如已開局）
ERROR RETURN ROOM_ERROR\n           ← 已經回房過（包含回房期以外、本來就在房內的成員）
~~~

已經回房再送 RETURN 目前回 ROOM_ERROR（尚未給專用錯誤碼）。

### 2.9 使用技能

~~~text
SKILL\n
~~~

不帶參數，使用自己角色的技能。SKILL 只在 Game_Start 狀態合法。

操作被 Server 接受時：

~~~text
OK SKILL\n
~~~

接著依技能不同，Server 會送出 3.14 的訊息。

可能的錯誤：

~~~text
ERROR SKILL NOT_IN_ROOM\n
ERROR SKILL INVALID_ROOM_STATE\n
ERROR SKILL INVAILD_PLAYER\n
ERROR SKILL INVAILD_STATE\n
ERROR SKILL SKILL_NOT_ENABLE\n
ERROR SKILL NOT_ACTIVE_SKILL\n
~~~

| 錯誤碼 | 情況 |
|---|---|
| INVAILD_STATE | 玩家處於暈眩（dizzy）或已死亡。 |
| SKILL_NOT_ENABLE | 技能目前不能用：隱形或操作調換仍在持續中、技能冷卻中，或傳送時傳送門上有其他玩家或炸彈（傳送門保留，可稍後再試）。 |
| NOT_ACTIVE_SKILL | EXTRA_LIFE 是被動技能，不能手動使用。 |

各技能規則：

| 技能 | 持續 | 冷卻 | 規則 |
|---|---|---|---|
| 隱形 INVISIBLE | 8 秒 | 結束後 15 秒 | 隱形期間不與任何玩家碰撞（自己撞別人、別人撞自己都不會發生），也可以走上炸彈格。結束時若與其他存活玩家同格或站在炸彈上，Server 會把他移到最近的空地（見下方）。 |
| 額外一條命 EXTRA_LIFE | — | 每局一次 | 第一次被炸到時不會死亡，暈眩中也有效。同一輪被多顆炸彈波及只算一次。之後再被炸到就照常死亡。 |
| 傳送 TELEPORT | — | 放傳送門後 20 秒 | 第一次 SKILL 在腳下放傳送門；第二次 SKILL 傳送回傳送門並移除它。傳送門沒有時間限制。冷卻從**放傳送門**開始計算：傳送時若已超過 20 秒，傳送後立即收到 SKILL_CD_END。 |
| 操作調換 CHANGE_DIRECTION | 10 秒 | 結束後 25 秒 | 其他所有玩家的四個方向被打亂成一個隨機的一對一對應，持續期間固定不變；使用者自己不受影響。 |

隱形結束時的位置調整：

- 只有結束隱形的玩家會被移動，其他人不動。
- 從目前位置用 BFS 往外找，只經過空地（不穿過牆、可破壞牆、炸彈），方向順序為上、下、左、右；找到的第一個沒有存活玩家的空地就是新位置。
- 原本那格是空地且沒有和人重疊時不移動；找不到任何空地時也留在原地。
- 移動時 Server 以 PLAYER <member_id> MOVE_TO <x> <y> 廣播新位置，新位置不一定與原位置相鄰。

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
- 玩家仍在房間時保持不變；其他人離開不會讓別人的 ID 改變。
- 玩家離房後，空出的 ID 可以由之後加入的玩家重用；新加入的玩家拿到目前最小的空 ID。
- 名單依 member ID 由小到大排列，ID 可能不連續（例如 ROOM_MEMBERS 0 2 0 2）。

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

SELECT 成功或選角逾時自動分配後，locked 為 1：該成員使用這個角色。

UNSELECT 成功後，locked 為 0：該成員放棄這個角色，Client 應把該角色標示為可選、把該成員標示為未選角。

### 3.5 房間階段改變

~~~text
STATE_CHANGE_TO <state>\n
~~~

| state | 名稱 | 用途 |
|---:|---|---|
| 0 | Wait_For_Join | 等待玩家加入與 Ready。遊戲結束約 3 秒後也會送 0，表示 10 秒回房期開始（見 2.8）；此時 Client 應留在結算畫面，等 RETURN 成功才切到房間畫面。 |
| 1 | Select_Character | 玩家選角，最長約 10 秒。 |
| 2 | Select_Character_Countdown | 選角完成後約 2 秒過場。 |
| 3 | Game_Start_Countdown | 遊戲開始前約 3 秒倒數。 |
| 4 | Game_Start | 遊戲操作階段，MOVE、PUT_BOMB 在此階段合法。 |
| 5 | Game_End_Countdown | 勝負已定，約 3 秒結算過場（見 3.11）。MOVE、PUT_BOMB 不再合法。 |
| 6 | Game_End | 目前不使用，Server 不會送出。 |

目前已驗證流程：

~~~text
全員 READY
→ STATE_CHANGE_TO 1
→ 全員 SELECT 或選角逾時
→ STATE_CHANGE_TO 2
→ STATE_CHANGE_TO 3
→ 每位玩家一則 PLAYER <member_id> MOVE_TO <x> <y>（初始位置，見 3.6）
→ STATE_CHANGE_TO 4
→ ……遊戲進行，剩下 1 人或全員死亡
→ STATE_CHANGE_TO 5、勝負與名次（見 3.11）
→ 約 3 秒後 STATE_CHANGE_TO 0（回房期開始）
→ 各自 RETURN、READY；回房期結束時未回房者收到 KICK
→ 留下的人全部 READY（至少 2 人）→ STATE_CHANGE_TO 1，進入下一局
~~~

Client 可以自行顯示每秒倒數，但必須等待 Server 的下一個 STATE_CHANGE_TO 才能正式切換階段。

退回等待狀態：在 Select_Character 或 Select_Character_Countdown 時，若有人斷線後房內只剩 1 人，Server 會送出：

~~~text
ROOM_MEMBERS <room_id> 1 <member_id>\n
STATE_CHANGE_TO 0\n
~~~

此時 Server 已把房內所有人的 ready、角色與鎖定狀態清空，但**不會另外廣播 PLAYER_READY <member_id> 0**。Client 收到 STATE_CHANGE_TO 0 時，必須自行把所有成員視為未 Ready、未選角。之後需要所有成員重新 READY 才會再次開局。

進入 Game_Start_Countdown 時，Server 會在 STATE_CHANGE_TO 3 之後廣播每位玩家的初始位置（見 3.6）。地圖仍不會傳送，Client 端需和 Server 使用相同的地圖檔。

### 3.6 正常移動

~~~text
PLAYER <member_id> MOVE_TO <x> <y>\n
~~~

這是 Server 保存並廣播的權威位置。

同一則訊息也用來告知初始位置：房間進入 Game_Start_Countdown 時，Server 在 STATE_CHANGE_TO 3 之後，向房內所有 Client 為每位玩家各送一則 MOVE_TO，其座標即為出生點。這些訊息不是玩家的移動操作，Client 應直接把角色放在該位置，不要播放移動動畫。

出生點依 member ID 分配：

| member ID | 出生點 (x, y) |
|---:|---|
| 0 | (0, 0) |
| 1 | (19, 0) |
| 2 | (0, 19) |
| 3 | (19, 19) |

範例：房內有 member 0 與 member 2（member 1 已離開）：

~~~text
STATE_CHANGE_TO 3\n
PLAYER 0 MOVE_TO 0 0\n
PLAYER 2 MOVE_TO 0 19\n
~~~

遊戲中 MOVE_TO 也用於傳送與隱形結束時的位置調整（見 2.9、3.14），這兩種情況新位置可能不與原位置相鄰，Client 應直接把角色放到新座標。

### 3.7 玩家碰撞

當 MOVE 進入其他玩家所在格時，Server 將這次操作視為已接受，先回覆：

（移動者或該格玩家處於隱形時不會碰撞，移動者直接進入該格，只會收到一般的 MOVE_TO。）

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

- bomb_id 是 Server 分配的炸彈編號（0 到 59），不是 member ID。Server 使用目前最小的空編號，炸彈爆炸後編號會被重複使用，所以 Client 收到 BOMB <bomb_id> EXPLODES 後就應刪除該編號的炸彈。
- x、y 是炸彈所在格，也就是放置者當下的位置。
- 炸彈約 5 秒後爆炸（見 3.10）。
- 放置者可以停在炸彈上，也可以離開；離開後包含放置者在內的所有玩家都不能走進或被推進該格，直到它爆炸。

範例：member 0 在 (0,0) 放下第一顆炸彈：

~~~text
OK PUT_BOMB 0\n
BOMB 0 PUT_AT 0 0\n
~~~

### 3.10 炸彈爆炸

炸彈到期時，Server 對每顆爆炸的炸彈，依序向房內所有 Client 廣播一組訊息：

~~~text
BOMB <bomb_id> EXPLODES\n
[EXPLODES_AT <x> <y>\n ...]        ┐ 火焰格與被炸掉的牆，兩種訊息混在一起，
[WALL_BREAK_AT <x> <y>\n ...]      ┘ 依座標排序（先比 x，再比 y）
[PLAYER <member_id> DIE\n ...]
BOMB <bomb_id> EXPLODES_END\n
~~~

| 訊息 | 意義 |
|---|---|
| BOMB \<bomb_id\> EXPLODES | 這顆炸彈開始爆炸，一定是這組的第一則。炸彈格變回空地，Client 應移除該編號的炸彈。 |
| EXPLODES_AT \<x\> \<y\> | 爆炸火焰經過的一格：炸彈本身那格、空地，或被連鎖引爆的炸彈所在格。 |
| WALL_BREAK_AT \<x\> \<y\> | 這格的可破壞牆被炸掉，變為空地；火焰也到達這格。 |
| PLAYER \<member_id\> DIE | 被這顆炸彈炸死的玩家。 |
| BOMB \<bomb_id\> EXPLODES_END | 這顆炸彈的訊息到此結束，一定是這組的最後一則。 |

- EXPLODES_AT 包含炸彈本身那格，和其他火焰格一起依座標排序。
- 同一輪有多顆炸彈爆炸時（包含整條連鎖），依 bomb_id 由小到大，每顆炸彈各送一組，各組之間不會交錯。
- 同一輪中，同一格只會用 EXPLODES_AT 送一次：若某格已出現在較小 bomb_id 那一組，後面的組不會再送這格。
- EXPLODES_END 是在同一輪緊接著送出，不代表火焰動畫結束的時間點；火焰要顯示多久由 Client 決定。

爆炸範圍：

1. 以炸彈為中心的十字形，上下左右各 2 格，含炸彈本身那格。
2. 碰到地圖邊界或不可破壞的牆就停止，牆後的格子不受影響。
3. 碰到可破壞的牆會將其炸掉（WALL_BREAK_AT），爆炸也在該格停止，牆後的格子不受影響。
4. 範圍內所有存活玩家死亡（包含放置者自己）。
5. 連鎖引爆：範圍內若有其他炸彈，該炸彈會在同一輪立即爆炸（不論它原本還剩多久），並以它自己的位置與範圍繼續計算，可一路連鎖下去。
6. 爆炸經過其他炸彈的格子時不會停止，會繼續延伸到滿 2 格。

死亡後：

- 該玩家的 MOVE、PUT_BOMB 會回覆 ERROR ... INVAILD_STATE。
- 死亡玩家不參與碰撞，其他玩家可以穿過他所在的格子。
- 他放在場上的炸彈仍會照常爆炸。

範例：bomb 0 在 (5,2)，上方 (5,1) 為不可破壞的牆，下方 (5,3) 為可破壞牆，member 1 站在 (3,2)：

~~~text
BOMB 0 EXPLODES\n
EXPLODES_AT 3 2\n
EXPLODES_AT 4 2\n
EXPLODES_AT 5 2\n          ← 炸彈本身
WALL_BREAK_AT 5 3\n
EXPLODES_AT 6 2\n
EXPLODES_AT 7 2\n
PLAYER 1 DIE\n
BOMB 0 EXPLODES_END\n
~~~

連鎖範例：bomb 0 在 (0,0)，bomb 1 在 (2,0)（較晚放置，原本還沒到期），member 1 站在 (4,0)。bomb 0 到期時同一輪送出：

~~~text
BOMB 0 EXPLODES\n
EXPLODES_AT 0 0\n          ← bomb 0 本身
EXPLODES_AT 0 1\n
EXPLODES_AT 0 2\n
EXPLODES_AT 1 0\n
EXPLODES_AT 2 0\n          ← bomb 1 的位置，被連鎖引爆
BOMB 0 EXPLODES_END\n
BOMB 1 EXPLODES\n
EXPLODES_AT 2 1\n
EXPLODES_AT 2 2\n
EXPLODES_AT 3 0\n
EXPLODES_AT 4 0\n
PLAYER 1 DIE\n
BOMB 1 EXPLODES_END\n
~~~

bomb 1 本身 (2,0) 與範圍內的 (1,0)、(0,0) 都已經在 bomb 0 那組送過，所以 bomb 1 那組不會再送這三格。因此 Client 不能假設每組都含有自己炸彈那格，炸彈位置請以 PUT_AT 記錄的為準。

### 3.11 遊戲結束

某一輪處理完所有爆炸（含連鎖）後，若存活玩家 ≤ 1 人，遊戲結束。Server 在該輪的爆炸訊息之後，依序送出：

~~~text
STATE_CHANGE_TO 5\n
RANKING PLAYER 0 RANK <r0> PLAYER 1 RANK <r1> PLAYER 2 RANK <r2> PLAYER 3 RANK <r3>\n
~~~

Server 不另外送勝利或平手訊息，Client 以 RANKING 判斷：只有一位名次為 1 時，他獲勝；兩位以上名次為 1 時，這些人平手。約 3 秒後：

~~~text
STATE_CHANGE_TO 0\n
~~~

名次規則：

- 名次 = 1 + 比你晚死的人數（存活者算最晚）。存活者為第 1 名。
- 同一輪死亡的玩家名次相同，**包含連鎖爆炸**：被到期炸彈炸死的人和被它連鎖引爆的炸彈炸死的人算同一輪，結果是平手，不是後者獲勝。
- 名次採「並列後跳號」：例如兩人並列第 1，下一位是第 3 名。
- RANKING 一律列出 member 0 到 3；該位置沒有玩家時名次為 0。
- 遊戲中斷線的玩家（不論斷線前是否已死亡）名次為 0，不列入排名，見 3.12。
- 全員在同一輪死亡時，所有人並列第 1（平手）。

結束後：

- MOVE、PUT_BOMB 回覆 ERROR ... INVALID_ROOM_STATE。
- 場上尚未爆炸的炸彈不會再爆炸，也不會再送爆炸訊息。
- 約 3 秒後 STATE_CHANGE_TO 0，開始 10 秒回房期，回房流程見 2.8。

範例一：兩人局，member 0 被自己的炸彈炸死（member 1 名次 1，獲勝）：

~~~text
BOMB 0 EXPLODES\n
EXPLODES_AT 0 0\n
EXPLODES_AT 0 1\n
EXPLODES_AT 0 2\n
EXPLODES_AT 1 0\n
EXPLODES_AT 2 0\n
PLAYER 0 DIE\n
BOMB 0 EXPLODES_END\n
STATE_CHANGE_TO 5\n
RANKING PLAYER 0 RANK 2 PLAYER 1 RANK 1 PLAYER 2 RANK 0 PLAYER 3 RANK 0\n
STATE_CHANGE_TO 0\n         ← 約 3 秒後
~~~

範例二：兩人在同一輪死亡（同一顆炸彈，或連鎖的不同炸彈），兩人都是名次 1，平手：

~~~text
……該輪所有爆炸訊息……
STATE_CHANGE_TO 5\n
RANKING PLAYER 0 RANK 1 PLAYER 1 RANK 1 PLAYER 2 RANK 0 PLAYER 3 RANK 0\n
~~~

範例三：三人局，member 0 先死，member 1 之後死，member 2 存活：

~~~text
STATE_CHANGE_TO 5\n
RANKING PLAYER 0 RANK 3 PLAYER 1 RANK 2 PLAYER 2 RANK 1 PLAYER 3 RANK 0\n
~~~

若 member 0、1 在同一輪死亡、member 2 存活，則名次為 2、2、1。

### 3.12 玩家斷線

目前沒有專門的斷線訊息。玩家在任何階段斷線，Server 都會把他移出房間，並向房內剩下的成員廣播新的 ROOM_MEMBERS。Client 以 ROOM_MEMBERS 的名單變化判斷有人離開。

| 斷線時的房間狀態 | 留下的成員收到 | 說明 |
|---|---|---|
| 0 Wait_For_Join | ROOM_MEMBERS | 與 ROOM_LEAVE 相同。 |
| 1 Select_Character、2 Select_Character_Countdown | ROOM_MEMBERS；若只剩 1 人，接著 STATE_CHANGE_TO 0 | 剩 2 人以上時照常繼續。退回等待狀態的規則見 3.5。 |
| 3 Game_Start_Countdown、4 Game_Start | ROOM_MEMBERS；若存活者因此 ≤ 1 人，同一輪接著送出遊戲結束訊息（3.11） | 斷線玩家從遊戲中移除：角色不再存在、不參與碰撞、名次為 0。**不會送 PLAYER DIE。** 他放在場上的炸彈仍會照常爆炸。 |
| 5 Game_End_Countdown | ROOM_MEMBERS | 已送出的 RANKING 不會更新。 |
| 0 回房期 | ROOM_MEMBERS（只送給已回房的人） | 與等待狀態離房相同；若斷線後剩下的人都已回房並 READY（至少 2 人），不會自動開局，需等回房期結束或有人再 READY。 |

其他規則：

- 房內最後一位成員斷線時，房間關閉並釋放，房號可以給新的 ROOM_CREATE 使用。
- 斷線的玩家不會再收到任何房間訊息；之後連線的新 Client 也不會收到這個房間的訊息。
- Client 在遊戲中收到 ROOM_MEMBERS 時，應移除名單中已不存在的 member 的角色。

範例：兩人局遊戲中 member 1 斷線，member 0 收到：

~~~text
ROOM_MEMBERS 0 1 0\n
STATE_CHANGE_TO 5\n
RANKING PLAYER 0 RANK 1 PLAYER 1 RANK 0 PLAYER 2 RANK 0 PLAYER 3 RANK 0\n
STATE_CHANGE_TO 0\n         ← 約 3 秒後
~~~

斷線專用訊息（例如 PLAYER <member_id> DISCONNECT）尚在討論，目前未實作。

### 3.13 回房名單與踢出

回房名單（只送給已經回房的成員，每次有人 RETURN 成功時送出）：

~~~text
RETURN_MEMBERS <count> <member_id...>\n
~~~

- 列出目前已回房的成員，順序與 ROOM_MEMBERS 相同（房內順序）。
- 與 ROOM_MEMBERS 不同，**不帶 room_id**。
- 還沒回房的人收不到這則訊息；完整成員仍以 ROOM_MEMBERS 為準。

踢出通知（只送給被踢的人）：

~~~text
KICK\n
~~~

- 回房期結束時仍未 RETURN 的成員會收到，之後不再收到這個房間的任何訊息。
- Client 可以留在結算畫面，「回房」按鈕改成送 ROOM_JOIN <原本的 room_id>。KICK 不帶房號，Client 需自行記住。

範例：三人局結束，member 1、2 回房，member 0 沒有回房：

~~~text
member 1 送 RETURN：
  → member 1 收到 OK RETURN、RETURN_MEMBERS 1 1
member 1 送 READY：
  → 只有已回房的 member 1 收到 PLAYER_READY 1 1（member 0、2 還沒回房，收不到）
member 2 送 RETURN：
  → member 2 收到 OK RETURN；member 1、2 收到 RETURN_MEMBERS 2 1 2
  → member 2 另外收到 PLAYER_READY 1 1（已 Ready 成員的狀態）
member 2 送 READY：
  → 全員收到 PLAYER_READY 2 1（member 0 沒回房、沒 READY，不開局）
回房期結束：
  → member 0 收到 KICK
  → member 1、2 收到 ROOM_MEMBERS 0 2 1 2、STATE_CHANGE_TO 1
~~~

### 3.14 技能訊息

| 訊息 | 收到的人 | 時機 |
|---|---|---|
| `PLAYER_SKILL_USE <member_id> INVISIBLE` | 使用者以外的人 | 使用隱形 |
| `PLAYER_SKILL_END <member_id> INVISIBLE` | 使用者以外的人 | 隱形結束 |
| `SKILL_AFFECTED CHANGE_DIRECTION` | 使用者以外的人 | 使用操作調換，自己的方向開始被打亂 |
| `SKILL_AFFECTED_END CHANGE_DIRECTION` | 使用者以外的人 | 操作調換結束，方向恢復 |
| `PORTAL_PUT_AT <x> <y>` | 只有使用者 | 放下傳送門 |
| `PLAYER <member_id> MOVE_TO <x> <y>` | 所有人 | 傳送成功；或隱形結束時被移到空地 |
| `PASSIVE_SKILL_USE` | 只有使用者 | EXTRA_LIFE 生效（這次被炸沒有死） |
| `SKILL_END` | 只有使用者 | 自己的隱形或操作調換結束 |
| `SKILL_CD_END` | 只有使用者 | 冷卻結束，可以再次使用 SKILL |

時間到的事件與炸彈爆炸在同一輪處理，順序為：DIZZY_RECOVER → 爆炸訊息 → 技能訊息。同一位玩家的技能訊息依序為 SKILL_END（給使用者）、PLAYER_SKILL_END 或 SKILL_AFFECTED_END（給其他人）、需要移動時再加一則 MOVE_TO。

EXTRA_LIFE 生效時，爆炸訊息中不會出現該玩家的 PLAYER DIE，爆炸訊息之後使用者會收到 PASSIVE_SKILL_USE；其他人不會收到通知。

範例一：member 0 使用隱形，走到 member 1 所在的 (19,0)，結束時被移到 (19,1)：

~~~text
member 0 → SKILL
member 0 ← OK SKILL
member 1 ← PLAYER_SKILL_USE 0 INVISIBLE
（member 0 MOVE 3，兩人同格，不碰撞）
所有人   ← PLAYER 0 MOVE_TO 19 0
（約 8 秒後）
member 0 ← SKILL_END
member 1 ← PLAYER_SKILL_END 0 INVISIBLE
所有人   ← PLAYER 0 MOVE_TO 19 1
（約 15 秒後）
member 0 ← SKILL_CD_END
~~~

範例二：member 0 傳送：

~~~text
member 0 → SKILL
member 0 ← OK SKILL
member 0 ← PORTAL_PUT_AT 1 0
（member 0 走到 (4,0)）
member 0 → SKILL
member 0 ← OK SKILL
所有人   ← PLAYER 0 MOVE_TO 1 0
~~~

範例三：member 0 使用操作調換：

~~~text
member 0 → SKILL
member 0 ← OK SKILL
其他人   ← SKILL_AFFECTED CHANGE_DIRECTION
（約 10 秒後）
member 0 ← SKILL_END
其他人   ← SKILL_AFFECTED_END CHANGE_DIRECTION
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
- 以 bomb_id 管理場上炸彈：收到 PUT_AT 時新增，收到同編號的 BOMB ... EXPLODES 時移除（編號會被重複使用）。
- 爆炸火焰格 = 該組所有 EXPLODES_AT + WALL_BREAK_AT，不需要 Client 自己計算範圍（同一輪重複的格子只會出現在第一組）；牆與玩家狀態以 WALL_BREAK_AT、PLAYER DIE 為準。
- 一組爆炸訊息從 BOMB ... EXPLODES 開始，到 BOMB ... EXPLODES_END 結束，可以用 EXPLODES_END 判斷這顆炸彈的資料已經收齊。
- 收到 PLAYER DIE 後，該玩家不能再操作。
- 收到 STATE_CHANGE_TO 5 後停止送 MOVE、PUT_BOMB，接著讀取一則 RANKING 來顯示結果：名次 1 只有一人為獲勝、多人為平手；名次 0 的 member 不顯示。
- 遊戲結束後收到的 STATE_CHANGE_TO 0 代表回房期開始，畫面留在結算，不要切回房間。按「回房」送 RETURN，收到 OK RETURN 才切到房間畫面；回房後才能 READY。
- 收到 KICK 後畫面可以不動，「回房」改送 ROOM_JOIN <原本的 room_id>，收到 OK ROOM_JOIN 才切到房間畫面（member id 以回覆為準）。
- RETURN_MEMBERS 只用來顯示誰已經回房，成員名單仍以 ROOM_MEMBERS 為準。
- 收到 STATE_CHANGE_TO 0 時，把所有成員的 Ready、角色與鎖定狀態清空（Server 不會逐一廣播 PLAYER_READY ... 0）。
- 遊戲中收到 ROOM_MEMBERS 時，移除名單中消失的 member 的角色（斷線不會送 PLAYER DIE）。
- 連線後若收到 SERVER_FULL，表示伺服器已滿，連線會被關閉。
- PLAYER_READY 的第二個值可能是 1（READY）或 0（UNREADY），依值更新該成員的 Ready 狀態。
- PLAYER_SELECTED 的 locked 為 0 時代表該成員取消了這個角色，角色重新變成可選。
- MOVE_TO 不一定是相鄰格（傳送、隱形結束時的位置調整），收到時直接把角色放到新座標。
- 隱形的玩家仍會收到並廣播 MOVE_TO；收到 PLAYER_SKILL_USE ... INVISIBLE 到 PLAYER_SKILL_END ... INVISIBLE 之間，由 Client 自行決定如何隱藏該角色。
- 收到 SKILL_AFFECTED CHANGE_DIRECTION 後照常送 MOVE，實際方向由 Server 決定，以 MOVE_TO 為準。
- 傳送門位置只有使用者知道（PORTAL_PUT_AT），傳送成功後傳送門就消失。
