# 遊戲伺服器通訊協定

## 1. 設計原則

目前網路層使用 TCP，所有 Client 與 Server 訊息皆採用**單行文字協定**。

- 指令名稱使用 ASCII 大寫字母。
- 參數以一個或多個空白分隔。
- 每則訊息必須以 `\n` 結尾。
- 一則訊息內不得包含其他換行。
- 第一版限制每行不超過 999 bytes，包含參數但不包含字串結尾 `\0`。
- 整數使用十進位文字表示。
- 不假設一次 `send()` 對應一次 `read()`。
- 接收端必須累積 TCP 資料，再依 `\n` 切出完整訊息。
- Client 顯示的倒數與動畫只是預測，實際狀態永遠由 Server 決定。

不直接傳送 C struct。C struct 可能包含 padding，且不同平台可能有不同的 endian、型別大小與記憶體配置。Server 內部可以使用 struct 保存解析結果或房間快照，再由 protocol 模組編碼成文字。

## 2. 模組責任

### Network

- 接收與累積 TCP 資料。
- 依換行切分完整訊息。
- 將指定長度的訊息傳送給單一 Client。
- 回報連線中斷與傳送錯誤。

### Protocol

- 解析 Client 傳來的完整指令。
- 檢查指令名稱、參數數量、參數型別與值域。
- 將 Server 的成功、錯誤及房間快照編碼成單行訊息。
- 不直接修改 Room，也不自行判定遊戲規則。

若採用「解析後直接分派」的架構，Protocol 可以呼叫 Server 的處理入口，但不應直接操作 Room 或 socket。

### Server

- 根據連線判斷發送者身分。
- 維護 Client 與 Room 的對應關係。
- 呼叫 Room 函式執行建立、加入與離開。
- 查詢房間成員，並負責房間廣播。
- 將 Room 狀態整理成快照，再交給 Protocol 編碼。
- 在 Client 斷線時將其移出房間。

### Room

- 管理房間成員、房主、成員數量及房間階段。
- 管理選角或遊戲階段的截止時間。
- 提供只讀查詢介面，讓 Server 取得成員或房間快照。
- 不直接傳送網路訊息。

## 3. Room 函式與協定的對應

| Room 函式 | Client 指令 | 說明 |
|---|---|---|
| `room_init()` | `ROOM_CREATE` | Client 建立新房間。 |
| `room_join()` | `ROOM_JOIN <room_id>` | Client 加入指定房間。 |
| `room_leave()` | `ROOM_LEAVE` | Client 主動離開；斷線時也由 Server 呼叫。 |
| `room_change_state()` | 不直接開放 | Server 根據 ready、倒數或遊戲結果呼叫。 |
| `room_close()` | 原則上不直接開放 | 最後一人離開或 Server 決定關閉時呼叫。 |
| `room_get_clients()` | 不對 Client 開放 | Server 廣播前查詢收件人。 |

Client 不可直接要求任意切換 Room 狀態。Client 只能傳送自己的操作意圖，例如 `READY` 或 `LOCK`，由 Server 檢查條件後呼叫 `room_change_state()`。

## 4. Client 傳給 Server 的指令

### 4.1 建立房間

```text
ROOM_CREATE\n
```

不接受參數。

成功回覆：

```text
OK ROOM_CREATE <room_id>\n
```

範例：

```text
OK ROOM_CREATE 0\n
```

沒有房間空位：

```text
ERROR ROOM_CREATE NO_ROOM_SLOT\n
```

### 4.2 加入房間

```text
ROOM_JOIN <room_id>\n
```

範例：

```text
ROOM_JOIN 0\n
```

Client 不得在指令中提供 fd 或玩家 ID。Server 必須根據收到訊息的連線判斷發送者。

成功回覆：

```text
OK ROOM_JOIN <room_id>\n
```

可能的錯誤：

```text
ERROR ROOM_JOIN INVALID_ROOM_ID\n
ERROR ROOM_JOIN ROOM_NOT_FOUND\n
ERROR ROOM_JOIN ROOM_NOT_JOINABLE\n
ERROR ROOM_JOIN ROOM_FULL\n
ERROR ROOM_JOIN ALREADY_IN_ROOM\n
```

`ALREADY_IN_ROOM` 由 Server 維護的 Client → Room 對應判斷。

### 4.3 離開房間

```text
ROOM_LEAVE\n
```

Client 不需附帶 room ID。Server 應從 Client → Room 對應找出該 Client 所在房間。

成功回覆：

```text
OK ROOM_LEAVE <room_id>\n
```

尚未加入任何房間：

```text
ERROR ROOM_LEAVE NOT_IN_ROOM\n
```

### 4.4 準備與取消準備

第一版建議使用兩個明確指令：

```text
READY\n
UNREADY\n
```

Room 尚未保存 ready 狀態，因此這兩個指令先保留為下一階段功能。

可能的錯誤：

```text
ERROR READY NOT_IN_ROOM\n
ERROR READY INVALID_ROOM_STATE\n
```

## 5. Server 傳給 Client 的訊息

### 5.1 一般成功回覆

```text
OK <request_name> [result...]\n
```

範例：

```text
OK ROOM_CREATE 0\n
OK ROOM_JOIN 0\n
OK ROOM_LEAVE 0\n
```

### 5.2 一般錯誤回覆

```text
ERROR <request_name> <error_code>\n
```

錯誤代碼使用穩定的文字名稱，不直接將 Room 函式內部的負數回傳值傳給 Client。Server 負責將內部結果轉換成協定錯誤碼。

### 5.3 房間完整狀態

第一版使用完整房間快照更新 Client：

```text
ROOM_STATE <room_id> <state> <owner_id> <member_count> <member_id...> <countdown_id> <remaining_ms>\n
```

等待玩家時的範例：

```text
ROOM_STATE 0 WAITING 101 3 101 102 103 0 0\n
```

欄位意義：

- `room_id`：房間 ID。
- `state`：房間階段。
- `owner_id`：房主的公開玩家 ID。
- `member_count`：成員數量。
- `member_id...`：依 `member_count` 出現相同數量的玩家 ID。
- `countdown_id`：倒數版本；沒有倒數時為 0。
- `remaining_ms`：Server 產生快照時的剩餘毫秒數。

選角倒數中的範例：

```text
ROOM_STATE 0 SELECTING 101 3 101 102 103 4 9850\n
```

表示這是倒數 ID 4，產生訊息時剩餘 9850 ms。

固定的房間狀態文字：

```text
WAITING
SELECTING
PLAYING
FINISHED
```

Client 收到完整快照後，應以新快照覆蓋本地 Lobby／房間畫面狀態。

## 6. fd 與玩家 ID

Room 目前保存 `client_fd` 與 `room_owner_fd`，可供 Server 在程序內部找到傳送目標，但 fd 不得傳送給 Client。

- fd：Server 程序內部的連線識別，關閉後可能被重複使用。
- player ID：Client 可見的穩定玩家識別。

在正式 player ID 完成前，可暫時使用 Network 的 Client slot 作為測試 ID。Server 產生房間快照時，需將 Room 中的 fd 轉換成 player ID，再交給 Protocol 編碼。

## 7. Server 內部房間快照

建議 Server 內部使用一份 RoomSnapshot 類型，概念欄位如下：

```text
room_id
state
owner_player_id
member_count
member_player_ids[4]
countdown_id
remaining_ms
```

RoomSnapshot 只用於 Server 內部，不直接透過 TCP 傳送。

處理流程：

```text
Room 資料
→ Server 取得房間快照
→ Protocol 將快照格式化成單行文字
→ Server 查詢同房 fd
→ Network 逐一傳送
```

目前 `room_get_clients()` 只提供成員 fd。後續還需要只讀查詢介面，取得房間狀態、房主、timeout 是否啟用及截止時間，或一次取得完整的 RoomSnapshot。

## 8. 房間廣播流程

以 Client 102 加入 Room 0 為例：

```text
Client → Server: ROOM_JOIN 0\n
```

Server 處理順序：

1. Network 切出完整一行。
2. Protocol 驗證 `ROOM_JOIN` 與 room ID 格式。
3. Server 檢查 Client 尚未加入其他房間。
4. Server 呼叫 `room_join(0, connfd)`。
5. 加入成功後更新 Client → Room 對應。
6. 回覆加入者：

```text
OK ROOM_JOIN 0\n
```

7. Server 呼叫 `room_get_clients()` 取得同房 fd。
8. Server 建立最新 RoomSnapshot。
9. Protocol 將快照編碼成：

```text
ROOM_STATE 0 WAITING 101 2 101 102 0 0\n
```

10. Server 將同一份 `ROOM_STATE` 傳送給房內所有成員。

玩家離開、ready 狀態改變、選角、鎖定與房主轉移後，都可以沿用相同的完整快照廣播流程。

## 9. 倒數同步

Server 使用 `CLOCK_MONOTONIC` 保存權威截止時間，不直接把 `timespec` 傳給 Client，因為不同裝置的單調時鐘起點不同。

Server 傳送：

- `countdown_id`
- 產生訊息當下的 `remaining_ms`

Client 收到後，以自己的單調時鐘建立本地截止時間：

```text
Client 本地截止時間 = Client 收到訊息的時間 + remaining_ms
```

Client 每次繪製時重新計算剩餘時間，不使用每秒固定減一。倒數顯示到 0 後，Client 必須等待 Server 的正式狀態訊息，不能自行開始遊戲。

新的 `countdown_id` 會取代舊倒數，避免較晚抵達的舊訊息覆蓋新狀態。

## 10. Protocol 實作要求

### 解析 Client 指令

- 輸入完整一行及實際長度，不包含 `\n`。
- 解析指令名稱及參數。
- 檢查空指令、未知指令、缺少參數及多餘參數。
- room ID 使用 `strtol()` 解析，檢查轉換錯誤、尾端文字及溢位。
- 不使用 `atoi()` 判斷格式是否合法。
- 發送者身分由 Server 根據連線決定。

### 編碼 Server 訊息

- 使用呼叫者提供的輸出 buffer 與容量。
- 使用 `snprintf()` 建立訊息。
- 檢查 `snprintf()` 回傳值，確保訊息沒有被截斷。
- 成功輸出的訊息必須包含最後的 `\n`。
- 回傳實際訊息長度，供 Network 傳送。

## 11. Network 傳輸要求

- Network 應提供「傳送給單一 Client」的介面。
- Server 的房間廣播函式先呼叫 `room_get_clients()`，再逐一呼叫單人傳送。
- 單一 Client 傳送失敗時，不能停止其他成員的廣播。
- 傳送失敗後，Server 應清理該連線、將玩家移出房間，再廣播新的房間狀態。
- 在目前阻塞 socket 架構下，可使用 `writen()` 嘗試傳完指定長度；正式版本仍需處理慢速 Client 可能阻塞主迴圈的問題。

