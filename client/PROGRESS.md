# Client 進度與 Server 串接

更新日期 2026-11-17

## 目前進度

- Client 正在把終端機 TCP 原型接上大廳狀態。建房、加房成功回覆的解析已開始，成員、準備與選角事件仍在串接。新版 Client 尚未完成編譯，雙 Client 流程待驗證。
- Server 現在回覆 `OK ROOM_CREATE <room_id> <member_id>` 和 `OK ROOM_JOIN <room_id> <member_id>`。房內的 `member_id` 為 0–3，Client 用它辨識自己與其他成員。根目錄的 [通訊協定](../PROTOCOL.md) 仍列舊的單參數成功回覆，這兩則以目前 Server 實作為準。
- 11/19 第二次報告仍以離線地圖、角色移動與固定牆碰撞為展示目標，可獨立於 Server 執行。

## 接下來要一起確認

1. **大廳與選角**等 Client 可編譯後，用兩個 Client 核對建房、加房、成員 ID、全員 READY，以及主動選角和逾時自動選角。兩邊收到 `STATE_CHANGE_TO 2` 後才進入遊戲。
2. **開局資料**對齊地圖座標、固定牆、出生點，以及 Server 要提供的玩家與地圖資料。
3. **多人移動**確認移動輸入和 Server 位置廣播格式。正式對戰以 Server 的位置與碰撞判定為準。
