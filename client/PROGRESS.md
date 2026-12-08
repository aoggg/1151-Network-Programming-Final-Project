# Client 進度與 Server 串接

更新日期 2026-12-08。

## 目前進度

- ClientState 已統一使用 GamePlayer players[]，加入地圖與炸彈位置，修正舊欄位引用與標頭問題。C Client 已能編譯及連結，剩一個未使用參數警告。
- PLAYER 事件集中到 game_protocol，處理移動、碰撞、暈眩恢復和死亡；另已加入炸彈放置／爆炸、牆破壞事件及開局地圖載入。
- GUI 已獨立成 client_ui，使用 GuiFrame／GuiAction，gui_client 為離線 Mock。人物跟隨、小地圖、M 切換與 180ms 移動畫面保留。
- GUI、預覽及純 GUI 檢查通過。新增 C 事件和正式雙 GUI 連線仍待驗收。

## 下次工作 checklist

- [x] 統一 ClientState 欄位並清除 C Client 編譯／連結錯誤。
- [x] 拆出遊戲事件模組，接上 PLAYER、BOMB、WALL_BREAK_AT。
- [ ] 補炸彈爆炸座標與位置一致性驗證，確認重複／無效事件不破壞狀態。
- [ ] 完成離房、斷線、新一局的玩家、地圖、炸彈及暈眩資料重設，清除剩餘警告。
- [ ] 提供每幀接收、連線狀態、逐筆事件／快照與 C 操作介面。
- [ ] 將 GuiAction 轉成 C 操作、快照轉成 GuiFrame，建立正式連線入口。
- [ ] 將暈眩、炸彈與地圖變化傳入 GUI 並完成呈現。
- [ ] 驗收兩個正式 GUI 的完整流程。

現有 Server 協定已有約 1 秒暈眩、DIZZY_RECOVER 及炸彈相關事件，接續核對實際同步行為。現有線上協定不支援取消選角，正式串接需停用離線 Mock 的取消功能。

介面見 [gui_frontend.hpp](ui/include/gui_frontend.hpp)，啟動方式見 [README](../README.md)。
