# Server / Game Logic 進度彙整

本文件記錄目前 Server 實際完成的功能、目前限制與下一階段。Client 訊息格式請參考根目錄 `PROTOCOL.md`。

## 1. 目前完成範圍

目前已完成進度表中的架構、Lobby 與選角主要流程：

```text
Client 連線
→ 建立／加入房間
→ 全員 READY
→ 進入選角並啟動 10 秒截止時間
→ 玩家選角並鎖定
→ 全員完成或選角超時自動分配角色
→ 進入 Game_start
```

裸地圖、移動、碰撞、炸彈、死亡、可破壞牆、技能與勝負判定尚未實作。

## 2. 模組進度

| 模組 | 已完成 | 尚未完成／延後 |
|---|---|---|
| Network | TCP listening socket、最多四個 Client、`poll()`、接收資料累積、依換行交給 Server、斷線處理；已移除測試 echo | 過長訊息處理、非阻塞輸出佇列 |
| Protocol | 解析 `ROOM_CREATE`、`ROOM_JOIN`、`ROOM_LEAVE`、`READY`、`SELECT`；編碼 `OK`、`ERROR`、`ROOM_MEMBERS`、`PLAYER_READY`、`PLAYER_SELECTED`、`STATE_CHANGE_TO` | 移動、炸彈、死亡、技能與完整遊戲事件格式 |
| Server | Client session、指令分派、房間操作、錯誤回覆、事件廣播、斷線離房、每輪 timeout 檢查 | 遊戲邏輯分派、遊戲結束與重新開始流程、傳送失敗後完整清理 |
| Room | Player 資料、建房／加房／離房、房主轉移、ready、選角、鎖定、全員完成判斷、階段切換、選角截止時間、自動分配未使用角色 | Game state 資料、結束與 reset 規則、多房間配置 |
| Game／Map／Movement／Bomb／Skill | 已建立檔案與模組責任 | 實際邏輯 |
| Test | 已有 Protocol 與 Room 基礎測試檔案 | 需依最新無 room ID 的廣播格式更新 Protocol 測試；仍需補 timeout 與完整 TCP 流程測試 |

## 3. 房間與玩家資料

目前一個 Room 最多四位玩家，Server 設定 `Max_room = 1`。

每位 Room Player 保存：

- `client_fd`
- `ready`
- `character_id`
- `locked`

初始值：

```text
ready = 0
character_id = -1
locked = 0
```

Room 目前保存房主 fd、成員數量、房間狀態、timeout 是否啟用與單調時鐘截止時間。

## 4. Lobby 功能

### 建立、加入與離開

- 建房者成為第一位成員及房主。
- 同一 fd 不能重複加入。
- 只有 `Wait_for_join` 階段允許加入。
- 房間最多四人。
- 玩家離開後，其完整 Player 資料會從陣列移除並壓縮。
- 房主離開時轉交給目前第一位成員。
- 最後一人離開時釋放房間。
- 成員改變後 Server 廣播 `ROOM_MEMBERS`。

### READY

- 只有房內玩家能執行。
- 只允許在 `Wait_for_join` 階段執行。
- 重複 READY 回傳錯誤。
- READY 成功後廣播 `PLAYER_READY`。
- `player_ready()` 會檢查全部玩家的 ready 狀態。
- 全員 ready 時回傳 `ROOM_ALL_READY`，Server 呼叫 `room_change_state()` 進入選角並廣播 `STATE_CHANGE_TO 1`。

目前沒有最低開始人數限制，因此單人房按 READY 也會進入選角。

## 5. 選角功能

- 只有房內玩家能執行。
- 只允許在 `Select_Charater` 階段執行。
- 角色 ID 範圍為 0 到 3。
- 角色不能與其他玩家重複。
- SELECT 成功後立即設定 `locked = 1`。
- 已鎖定玩家不能再次選角。
- 選角成功後廣播 `PLAYER_SELECTED`。
- `select_character()` 會檢查所有玩家是否 locked。
- 全員完成時回傳 `ROOM_ALL_SELECT`，Server 進入 `Game_start` 並廣播 `STATE_CHANGE_TO 2`。

## 6. 選角 timeout

全員 ready 進入選角時，Room 使用 `CLOCK_MONOTONIC` 建立十秒後的絕對截止時間。

Server 每次 `network_poll()` 返回後檢查所有房間：

1. 尚未到期時不處理。
2. 到期後取得房內所有 fd。
3. 已鎖定玩家維持原角色。
4. 未鎖定玩家由 `random_charactor()` 分配尚未使用的角色並設為 locked。
5. 每位自動選角玩家都會收到 `PLAYER_SELECTED` 廣播。
6. 任一自動選角發生非預期錯誤時，本輪不進入遊戲，下一輪重新嘗試。
7. 全部處理成功後進入 `Game_start`，關閉選角 timer，廣播 `STATE_CHANGE_TO 2`。

亂數種子在 `main()` 啟動時設定一次。

## 7. Server 廣播事件

`broadcast_room_event()` 目前支援：

| 事件類型 | 訊息 | 觸發時機 |
|---|---|---|
| `ROOM_BROADCAST_MEMBERS` | `ROOM_MEMBERS` | 建房、加入、離開、斷線 |
| `ROOM_BROADCAST_READY` | `PLAYER_READY` | 玩家 READY 成功 |
| `ROOM_BROADCAST_SELECTED` | `PLAYER_SELECTED` | 主動選角或 timeout 自動選角 |
| `ROOM_BROADCAST_STATE_CHANGE` | `STATE_CHANGE_TO` | 進入選角或進入遊戲 |

成員廣播使用 room ID；ready、選角與狀態事件只發給該房間成員，因此不包含 room ID。

## 8. 目前限制

- 目前只支援一間房、每房最多四人。
- `member_id` 暫時使用 Network Client slot，不是永久玩家 ID。
- Client 只能 ready，尚未支援取消 ready。
- SELECT 同時代表選擇和鎖定，尚未拆成 SELECT／LOCK。
- 沒有最低開始人數限制。
- 遊戲階段目前沒有時間上限，由後續死亡與勝負條件結束。
- 下一局的 ready／角色／locked reset 規則暫時不處理。
- 完整 `ROOM_STATE` 尚未實作，目前採用個別事件廣播。
- 過長 Client 訊息的處理暫時不考慮。
- 預留的移動、炸彈、死亡與技能 command enum 尚未接上解析及處理。

## 9. 下一階段建議

依進度表，下一階段進入「裸地圖＋多人移動」：

1. 決定地圖座標、格子大小及出生點格式。
2. 在 Game 中建立每位玩家的權威位置與存活狀態。
3. 決定 `GAME_START` 訊息需要的地圖、角色與出生位置資料。
4. 定義 Client 的移動輸入訊息。
5. 實作 Server 移動合法性驗證。
6. 廣播權威玩家位置。
7. 補上兩位以上 Client 的 Lobby → 選角 → Game Start 整合測試。
