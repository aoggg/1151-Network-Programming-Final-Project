# Client 進度與 Server 串接

進度日期 2026-11-19，於 11/20 核對並更新。

## 目前進度

- raylib GUI 已有主選單、Lobby 和正式選角畫面，沿用共用配色、像素素材與中文字體。建房、加房、READY 與確認角色已接到既有 TCP Client。
- 成員、準備狀態、角色歸屬與階段切換依 Server 回覆更新。按下確認會送出 `SELECT <character_id>`，收到廣播後才顯示鎖定。配合現有協定，正式畫面停用取消選角。
- 收到選角階段通知後顯示約 10 秒倒數。這是以本地收到通知的時間估算，階段結束仍以 Server 為準。收到 `STATE_CHANGE_TO 2` 後顯示等待遊戲畫面的狀態，地圖、角色移動與碰撞仍待完成。
- `gui_client` 和 `gui_preview` 均編譯通過。訊息拆包與狀態轉換檢查已通過，也已有單人進入 Game Start 的畫面紀錄。兩個 GUI Client 的完整操作與同步仍待驗證。
- raylib 已透過 `external/raylib` submodule 引入，準備與啟動指令見 [README](../README.md)。

## 接下來要一起確認

1. 用兩個 GUI Client 驗證建房／加房、全員 READY、角色競選、逾時自動選角、離房與斷線後的畫面狀態。
2. 目前 Client 暫按角色 ID 0–3 對應 Coral、Honey、Sage、Mist，需要和 Server 對齊。
3. Server 目前只廣播階段，尚未傳選角剩餘秒數。若要精確同步倒數，需要一起定義時間資料。建房／加房回覆的 `<room_id> <member_id>` 也需同步到 [通訊協定](../PROTOCOL.md)。
4. 接續確認開局地圖、出生點、玩家資料，以及移動輸入與位置廣播格式。正式對戰以 Server 的位置與碰撞判定為準。

主選單、Lobby 與選角共用的配色、元件狀態與文字配置見 [UI 配色規範](UI_STYLE.md)。
