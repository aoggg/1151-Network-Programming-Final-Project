# Server / Game Logic 進度彙整

本文件記錄目前 Server 實際完成、已測試的功能與尚未完成範圍。Client 訊息格式請參考根目錄 PROTOCOL.md。

## 1. 目前已驗證流程

目前已使用兩條真實 TCP 連線完成以下端到端測試：

~~~text
Client A／B 連線
→ A 建立房間
→ B 加入房間
→ 兩位玩家 Ready
→ 進入選角
→ 兩位玩家選擇並鎖定不同角色
→ Select_Character_Countdown
→ Game_Start_Countdown
→ Game_Start
→ 玩家 0 正常移動 18 格
→ 第 19 次移動撞上玩家 1
→ 廣播碰撞接觸位置與雙方最終位置
→ 兩位玩家進入 dizzy
~~~

本階段只驗證第一次碰撞。暈眩恢復、暈眩後操作及多重碰撞不在本次範圍。

## 2. 模組進度

| 模組 | 已完成／已驗證 | 尚未完成或限制 |
|---|---|---|
| Network | TCP listening socket、最多四個 Client、poll()、每位 Client 獨立接收 buffer、拆分多行、斷線偵測 | 過長訊息策略、非阻塞輸出佇列、遊戲中斷線的完整 Room 清理 |
| Protocol | ROOM_CREATE、ROOM_JOIN、ROOM_LEAVE、READY、SELECT、MOVE 解析；OK、ERROR、房間、狀態、移動與碰撞編碼 | 炸彈、技能、死亡、Game End 的完整訊息 |
| Server | Session、房間指令分派、狀態廣播、MOVE 分派、正常移動與碰撞廣播 | PUT_BOMB、SKILL、DEAD 分派；遊戲結束與重開 |
| Room | 最多四人、穩定 member ID、加入／離開、Ready、選角、六階段狀態機、timeout、持有一份 Game | 目前僅一間房；遊戲中離房／斷線策略；下一局 reset |
| Game | 初始化有效玩家、四角出生、玩家狀態驗證、MOVE 分派 | 暈眩期限與恢復、死亡、勝負判定、Game End |
| Map | 載入 20×20 arena、road／wall／weakwall、邊界與可移動查詢；編譯時建立絕對 MAP_PATH | 開檔與格式錯誤處理、多地圖、可破壞牆實際更新 |
| Movement | 四方向格子移動、牆與邊界阻擋、首次玩家碰撞、擊退、雙方 dizzy | 被撞方向存在第三位玩家時的規則、炸彈阻擋、狀態恢復、同時移動 |
| Bomb／Skill | 型別與模組骨架 | 實際遊戲邏輯 |
| Test | Game 移動單元測試、地圖測試、兩 Client TCP 端到端測試 | 暈眩恢復、多重碰撞、斷線、炸彈、技能、勝負測試 |

## 3. Room 與 member ID

目前 Max_room = 1，每房最多四人。

Room 的 Player 保存：

- client_fd
- member_id
- ready
- character_id
- locked

member ID 範圍為 0 到 3。Room 陣列在玩家離開等待區時會壓縮，但整個 Player 結構一起移動，因此仍在房內的玩家 member ID 不會改變。

game_movement() 目前先用 fd 找到 Room 陣列位置，再取得保存的 member ID，最後操作 game.player[member_id]。因此 Game 不再把 Room 陣列位置誤當成玩家 ID。

## 4. 房間階段

| 值 | 狀態 | 行為 |
|---:|---|---|
| 0 | Wait_For_Join | 加入、離開與 Ready。 |
| 1 | Select_Character | 選角；約 10 秒後為未鎖定玩家自動選角。 |
| 2 | Select_Character_Countdown | 選角完成後約 2 秒過場。 |
| 3 | Game_Start_Countdown | 約 3 秒遊戲開始倒數，並初始化 Game。 |
| 4 | Game_Start | 接受遊戲操作，目前已接上 MOVE。 |
| 5 | Game_End | 預留的遊戲結束狀態。 |

至少兩位玩家且全員 Ready 才會從等待區進入選角。Client 的本地倒數只負責畫面，是否合法仍由 Server 狀態決定。

## 5. 地圖與遊戲初始化

目前地圖檔為根目錄 maps/arena.txt：

- 尺寸 20×20。
- 0 為 road。
- 1 為 wall。
- 2 為 weakwall。
- Map 以 map[x][y] 存取。
- x、y 合法範圍為 0 到 19。

Makefile 以自身所在位置計算專案目錄，並透過 MAP_PATH 巨集把地圖絕對路徑編入 Server。因此編譯後可從其他工作目錄啟動並載入地圖；搬移專案後需要重新編譯。

目前玩家出生位置位於地圖四角。Game 初始化會將未參與的 player slot 設為 not_exist，並重設炸彈使用狀態。

## 6. MOVE 與碰撞

Client 傳送：

~~~text
MOVE <direction>
~~~

方向為上 0、下 1、左 2、右 3。Client 不傳座標，Server 根據目前位置及地圖決定結果。

正常移動：

~~~text
OK MOVE
PLAYER <member_id> MOVE_TO <x> <y>
~~~

首次碰撞：

~~~text
OK MOVE
PLAYER <mover_id> MOVE_TO <collision_x> <collision_y>
PLAYER <mover_id> HIT_AND_MOVE_TO <mover_final_x> <mover_final_y>
PLAYER <other_id> HIT_AND_MOVE_TO <other_final_x> <other_final_y>
~~~

第一則 MOVE_TO 用於 Client 播放移動到接觸點的動畫；兩則 HIT_AND_MOVE_TO 是雙方最後的權威位置。碰撞後兩位玩家狀態都設為 dizzy。

## 7. 測試狀態

以下命令已通過：

~~~bash
make -C server
make -C server test-game
make -C server test-network
~~~

test-game 驗證：

- 上、下、左、右正常移動。
- 稀疏玩家 ID 的碰撞識別。
- 移動者與被撞者最終位置。
- 碰撞後雙方狀態與 MoveResult 都是 dizzy。

test-network 會自行啟動 Server 並建立兩條 TCP 連線，驗證：

- ROOM_CREATE／ROOM_JOIN。
- member ID 與房間成員廣播。
- READY／SELECT。
- 狀態 1、2、3、4 的廣播順序。
- 18 次正常 MOVE。
- 第 19 次首次碰撞。
- 兩個 Client 收到相同的權威位置廣播。

完整編譯目前仍有未使用 enum 分支及除錯名稱的警告，但不影響上述流程。既有 make test 的 Room 測試連結依賴尚未更新，因此目前使用獨立的 test-game 與 test-network 驗證新功能。

## 8. 目前已知限制

- 暈眩目前不會自動恢復。
- 未定義暈眩玩家再次操作及連續／多重碰撞規則。
- 推撞目的地只檢查地圖，尚未處理第三位玩家或炸彈占用。
- 尚未限制 Client 的移動輸入頻率。
- STATE_CHANGE_TO 4 尚未攜帶地圖、角色與出生位置快照。
- PUT_BOMB、SKILL 雖已能解析，但 Server 尚未分派。
- DEAD、Game End、勝負判定與重新開始尚未完成。
- 遊戲中玩家離線時，Room 尚未移除該玩家；目前可能留下失效 fd 並造成傳送錯誤。
- game_init() 與 map_init() 尚未完整向上傳遞開檔或初始化錯誤。
- command_name() 尚未列出 MOVE，因此 Server 除錯輸出會顯示 UNKNOWN，但指令仍能正常執行。
- 目前只支援一間房。

## 9. 下一階段

建議依序進行：

1. 定義並實作 dizzy 截止時間與恢復。
2. 決定推撞遇到第三位玩家、炸彈或地圖阻擋時的規則。
3. 增加 GAME_START 初始化快照，讓 Client 取得地圖、角色與出生位置。
4. 完成遊戲中斷線清理。
5. 實作炸彈放置、爆炸、牆破壞與廣播。
6. 實作死亡、勝負判定、Game End 與下一局 reset。
