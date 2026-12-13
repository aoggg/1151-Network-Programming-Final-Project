# Client 進度與 Server 串接

更新日期 2026-12-12。

## 目前進度

- 正式 C main 已接 GuiHost，房間、選角、揭示與遊戲基本流程可建置。
- C 端新增每 180ms 長按移動排程與 PUT_BOMB 意圖，檢查正式遊戲階段和本機玩家 normal 狀態。
- 快照新增玩家暈眩／死亡及炸彈座標，並偵測玩家狀態和炸彈變化。
- 碰撞火花、爆炸格和箱子破壞已轉成 GUI 效果事件。爆炸批次在 EXPLODES_END 後產生快照。
- 12/12 正式版、離線版、預覽編譯成功，gui_game_test 通過；正式雙 GUI 的新增操作與效果仍待驗收。

## 下次工作 checklist

- [x] C main 接回 GuiHost，恢復正式連線編譯。
- [x] C 端長按移動、放炸彈意圖，以及暈眩／死亡／炸彈資料。
- [x] 碰撞、爆炸與箱子破壞效果事件的基本轉接。
- [ ] 補 allowed.move／put_bomb、可觀戰目標與完整遊戲權限。
- [ ] 驗證雙 GUI 的長按、放炸彈、連鎖爆炸、暈眩恢復及觀戰。
- [ ] 補逐筆事件快照、跨回合重設、錯誤彈窗與倒數資料。
- [ ] 驗證爆炸座標、重複事件、事件容量與 EXPLODES_END 批次一致性。

目前 C host 的 allowed.move／put_bomb 尚未填入，需先補齊，再驗收 GUI 操作。現有檢查涵蓋 GUI 行為，新增 C host 處理仍需正式連線測試。

本次版本包含 C host、快照效果、GUI 素材與進度文件，提交至 client 分支。介面見 [gui_entry.h](include/gui_entry.h)。
