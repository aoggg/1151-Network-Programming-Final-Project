# Client／Server 通訊協定

本文件只描述 Client 串接目前 Server 時需要的訊息格式。

## 1. 設計原則

目前使用 TCP 單行文字協定。

- 指令名稱使用 ASCII 大寫字母。
- 指令和參數以一個或多個空白分隔。
- 每則訊息必須以 `\n` 結尾。
- 每行最多 999 bytes，不包含字串結尾 `\0`。
- 整數使用十進位文字表示。
- Client 不傳送 fd；玩家身分由連線決定。
- TCP 不保留訊息邊界。一次 `read()` 可能只取得部分訊息，也可能同時取得多行。
- Client 必須累積收到的資料，再依 `\n` 逐行處理。
- 房間與遊戲狀態以 Server 的回覆及廣播為準。

例如一次 `read()` 可能取得：

```text
OK ROOM_JOIN 0\n
ROOM_MEMBERS 0 2 1 2\n
```

Client 必須把它拆成兩則訊息。

## 2. Client 傳送的指令

### 2.1 建立房間

```text
ROOM_CREATE\n
```

用途：建立房間，發送者成為第一位成員。

成功：

```text
OK ROOM_CREATE <room_id>\n
```

可能的錯誤：

```text
ERROR ROOM_CREATE ALREADY_IN_ROOM\n
ERROR ROOM_CREATE NO_ROOM_SLOT\n
```

### 2.2 加入房間

```text
ROOM_JOIN <room_id>\n
```

用途：加入指定房間。

成功：

```text
OK ROOM_JOIN <room_id>\n
```

可能的錯誤：

```text
ERROR ROOM_JOIN ALREADY_IN_ROOM\n
ERROR ROOM_JOIN INVALID_ROOM_ID\n
ERROR ROOM_JOIN ROOM_NOT_FOUND\n
ERROR ROOM_JOIN ROOM_NOT_JOINABLE\n
ERROR ROOM_JOIN ROOM_FULL\n
ERROR ROOM_JOIN INVALID_ARGUMENT\n
ERROR ROOM_JOIN ROOM_ERROR\n
```

### 2.3 離開房間

```text
ROOM_LEAVE\n
```

用途：離開目前房間，不附帶 room ID。

成功：

```text
OK ROOM_LEAVE <room_id>\n
```

可能的錯誤：

```text
ERROR ROOM_LEAVE NOT_IN_ROOM\n
ERROR ROOM_LEAVE ROOM_ERROR\n
```

### 2.4 準備

```text
READY\n
```

用途：把自己的狀態設為 ready。此指令不接受參數。

成功：

```text
OK READY\n
```

成功後，房內所有 Client 都會收到 `PLAYER_READY`。當所有玩家都 ready，Server 會進入選角階段並廣播 `STATE_CHANGE_TO 1`。

可能的錯誤：

```text
ERROR READY NOT_IN_ROOM\n
ERROR READY ALREADY_READY\n
ERROR READY INVALID_ROOM_STATE\n
ERROR READY ROOM_ERROR\n
```

### 2.5 選擇並鎖定角色

```text
SELECT <character_id>\n
```

用途：選擇角色並立即鎖定。目前合法 `character_id` 為 0 到 3，角色不能重複。

成功：

```text
OK SELECT\n
```

成功後，房內所有 Client 都會收到 `PLAYER_SELECTED`。所有玩家都完成選角時，Server 會進入遊戲階段並廣播 `STATE_CHANGE_TO 2`。

可能的錯誤：

```text
ERROR SELECT NOT_IN_ROOM\n
ERROR SELECT INVALID_ROOM_STATE\n
ERROR SELECT INVALID_CHARACTER_ID\n
ERROR SELECT CHARACTER_UNAVAILABLE\n
ERROR SELECT ALREADY_LOCKED\n
ERROR SELECT ROOM_ERROR\n
```

## 3. Server 傳送的訊息

### 3.1 操作成功

```text
OK <request_name> [value]\n
```

目前實際使用：

```text
OK ROOM_CREATE <room_id>\n
OK ROOM_JOIN <room_id>\n
OK ROOM_LEAVE <room_id>\n
OK READY\n
OK SELECT\n
```

Client 收到 `OK` 後，才把該請求視為成功。

### 3.2 操作失敗

```text
ERROR <request_name> <error_code>\n
```

`request_name` 是原指令名稱。若輸入無法解析為合法指令，名稱為 `COMMAND`。

Client 收到 `ERROR` 後，不應套用該操作預期造成的狀態改變。

### 3.3 房間成員快照

```text
ROOM_MEMBERS <room_id> <member_count> <member_id...>\n
```

用途：建立房間、加入、離開或斷線後，通知房內成員最新名單。

- `room_id`：房間編號。
- `member_count`：後續 member ID 的數量。
- `member_id...`：房內玩家編號。

範例：

```text
ROOM_MEMBERS 0 3 1 2 4\n
```

目前 `member_id` 是 Server 的 Client slot，範圍為 1 到 4；它不是 fd，也不保證重新連線後保持相同。

### 3.4 玩家 ready 廣播

```text
PLAYER_READY <member_id> <ready>\n
```

用途：通知同房 Client，指定玩家的 ready 狀態已改變。

- `member_id`：狀態改變的玩家。
- `ready`：`1` 表示已 ready，`0` 表示未 ready。

目前 READY 成功時的範例：

```text
PLAYER_READY 2 1\n
```

這類房內事件不包含 room ID，因為一個 Client 同時只會位於一間房。

### 3.5 玩家選角廣播

```text
PLAYER_SELECTED <member_id> <character_id> <locked>\n
```

用途：通知同房 Client，指定玩家的角色與鎖定狀態。

- `member_id`：選角玩家。
- `character_id`：角色編號。
- `locked`：`1` 表示已鎖定，`0` 表示尚未鎖定。

目前 `SELECT` 成功後會立即鎖定：

```text
PLAYER_SELECTED 2 3 1\n
```

選角倒數到期時，Server 會替尚未鎖定的玩家分配未被使用的角色，並為每位被自動分配的玩家廣播同一種訊息。

### 3.6 房間階段改變

```text
STATE_CHANGE_TO <state>\n
```

用途：通知房內所有 Client 切換畫面或流程。

目前狀態值：

| `state` | 意義 |
|---:|---|
| `0` | `Wait_for_join`，等待玩家／Lobby。 |
| `1` | `Select_Charater`，選角階段。 |
| `2` | `Game_start`，遊戲進行階段。 |
| `3` | `Game_end`，遊戲結束階段。 |

目前可能的流程：

```text
所有玩家 READY
→ STATE_CHANGE_TO 1
→ 所有人完成 SELECT，或選角倒數到期
→ STATE_CHANGE_TO 2
```

Client 不應只因本地倒數到 0 就自行進入遊戲，必須等待 `STATE_CHANGE_TO 2`。

## 4. 格式錯誤

無法解析指令時：

```text
ERROR COMMAND <parse_error>\n
```

| 錯誤碼 | 意義 |
|---|---|
| `EMPTY` | 空行或沒有指令名稱。 |
| `UNKNOWN_COMMAND` | 未知指令。 |
| `ARGUMENT_COUNT` | 缺少參數或有多餘參數。 |
| `INVALID_INTEGER` | 整數參數格式錯誤。 |
| `OUT_OF_RANGE` | 整數超出 `int` 範圍。 |

## 5. 操作錯誤碼

| 錯誤碼 | 意義 |
|---|---|
| `ALREADY_IN_ROOM` | 已在房間，不能再次建房或加入。 |
| `NOT_IN_ROOM` | 操作要求玩家已在房間。 |
| `NO_ROOM_SLOT` | 沒有可建立的房間位置。 |
| `INVALID_ROOM_ID` | 房間編號超出範圍。 |
| `ROOM_NOT_FOUND` | 房間不存在。 |
| `ROOM_NOT_JOINABLE` | 房間階段不允許加入。 |
| `ROOM_FULL` | 房間已滿。 |
| `INVALID_ARGUMENT` | 操作參數無效。 |
| `INVALID_ROOM_STATE` | 目前房間階段不允許此操作。 |
| `ALREADY_READY` | 玩家已經 ready。 |
| `INVALID_CHARACTER_ID` | 角色編號無效。 |
| `CHARACTER_UNAVAILABLE` | 角色已被其他玩家選擇。 |
| `ALREADY_LOCKED` | 玩家已鎖定角色。 |
| `ROOM_ERROR` | 其他房間操作錯誤。 |

## 6. Client 處理順序

目前沒有 request ID。Client 應等待一項狀態變更請求的 `OK` 或 `ERROR`，再執行依賴該結果的下一項操作。

Server 主動廣播可能緊接在 `OK` 後面，也可能和 `OK` 出現在同一次 `read()`。例如：

```text
OK READY\n
PLAYER_READY 2 1\n
STATE_CHANGE_TO 1\n
```

Client 必須逐行辨認訊息類型。
