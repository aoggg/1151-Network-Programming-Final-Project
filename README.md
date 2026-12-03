# 1151 Network Programming Final Project

## 開始之前

請先安裝 Git、CMake 3.16 以上版本、make，以及支援 C++17 的 C／C++ 編譯器。macOS 可透過 `xcode-select --install` 安裝編譯工具。

下載專案後，在專案根目錄執行以下指令，取得 GUI 使用的 raylib submodule。

```sh
cd np-project
git submodule update --init --recursive external/raylib
```

已經下載過專案的組員，更新時執行以下指令。

```sh
git pull
git submodule sync --recursive
git submodule update --init --recursive external/raylib
```

raylib 會使用專案指定的版本。若 CMake 找不到 `external/raylib/CMakeLists.txt`，請先重新執行上面的 submodule 初始化指令。

## GUI 預覽

在專案根目錄設定並編譯。

```sh
cmake -S . -B build
cmake --build build --target gui_preview
./build/gui_preview
```

預覽程式會從 `client/assets/` 載入素材，請從專案根目錄啟動。修改程式後可直接重新執行編譯和啟動指令。

目前 `gui_preview` 專門展示地圖，直接讀取 `maps/arena.txt`。`0` 畫地板、`1` 畫不可破壞牆 `wall.png`、`2` 畫箱子 `box.png`；不連線、不模擬碰撞或破壞。現有地圖為 20 × 20，以 2 倍顯示，每格 32 × 32，置中於 960 × 720 視窗。四個角色以地圖相同的 2 倍比例靜態顯示於空地，完整保留 24 × 24 透明影格、腳底對齊地板；位置僅供展示，不代表 Server 出生點。

地板使用 `client/assets/floorA.png` 為主，約 15% 穿插 `floorB.png`，以座標產生固定分布，不會每幀隨機變化，也不影響地圖格子種類。四種素材均為 16 × 16，使用 point filter 及整數倍縮放。

擷取地圖實際繪製結果：

```sh
./build/gui_preview --screenshot /tmp/np-map-preview.png
```

### 保留的選角元件

主選單、Lobby、Character Selection 及 `gui_client` 入口仍保留；以下是選角元件的操作與串接說明，目前不由地圖 Preview 啟動。

- 點擊角色卡片：切換黃色切角外框標示的 Preview，技能說明跟著更新，不會新增 YOU 或確認外框。Hover 不改變選擇。
- 點擊 `CONFIRM`：外部確認回覆更新狀態後，才顯示黃色切角外框及 YOU，移除 Preview 外框並鎖定卡片切換；按鈕改為磚紅色 `CANCEL`。取消成功回覆會清除自己的確認結果，恢復外框及預覽功能。
- 標籤統一 54 × 24 並置中；同角色兩人並排，三／四人分兩列。進度依 occupied 玩家計算分母、確認人數與等待名單，沒有四人清單的重複顯示。全員確認只顯示等待 Server，GUI 不自行進入遊戲。
- 每位玩家最多確認一個角色，每個角色最多一人。已占用角色仍可預覽技能，但 Confirm 會變暗且停用；其他玩家取消的狀態快照抵達後即可重新確認。正式 Server 仍須再次檢查占用及既有確認狀態。
- 技能僅顯示名稱、說明和 ACTIVE / PRESS Q 或 PASSIVE，不實作技能效果、時間或冷卻。

### 選角倒數

選角元件測試時可在新階段起點呼叫 `StartCountdown(10.0)`，目前地圖 Preview 不啟用選角倒數。畫面依 `GetTime()` 的 elapsed time 計算截止時間差，以向上取整顯示 `00:10` 到 `00:00`，不按影格累減。Confirm／Cancel 及 `SetState()` 都不重設倒數；重新開始新階段時才明確呼叫 `StartCountdown()`。

卡片上方左側是操作提示，右側是倒數。剩餘 4 秒以上為 `#33434A`，3～1 秒為 `#C8A957`，0 秒為 `#B85E5B` 並顯示 `TIME'S UP`。到期後 Confirm／Cancel 停用，不會替未確認玩家選角色、清除確認結果或自行進入遊戲；未確認玩家仍可查看技能介紹。

正式版的倒數預設未啟用，未取得 Server 時間時顯示 `TIME LEFT --:--`。網路層未修改。未來外層控制器需取得選角階段識別／開始及結束事件、剩餘秒數（含計算時間基準）或 Server 統一截止時間，並處理傳輸延遲與時鐘差。以 Server 校準後的本地 `GetTime()` 截止時間呼叫 `SetCountdownDeadline()`，不要直接混用 Server 時鐘或 Unix timestamp。Server 應負責最終的逾時判定、請求成功／拒絕、未選玩家處理結果及階段切換；定期玩家快照不能重新開始倒數。

### 選角素材

已有 `client/assets/character_card.png`，48 × 64，3 倍顯示為 144 × 192。卡片色條、名稱、玩家標籤、預覽與確認外框（統一 3px）由程式繪製。底板缺失或尺寸錯誤時，會顯示明確標示的替代卡片。

已載入 `client/assets/coral.png`、`honey.png`、`sage.png`、`mist.png`。目前實際檔案皆為 24 × 24 的單張正面角色圖，以 `{0, 0, 24, 24}` 影格、4 倍 point filter 顯示（完整影格為 96 × 96，水平置中，影格頂端位於卡片 y + 24）。若換成動畫圖集，須先核對實際影格排列再更新載入端的 `CharacterSprite::standingFrame`；尺寸不符時會顯示 placeholder，不會直接拉伸整張圖集。

### 選角字體層次

共用 `UiAssets` 載入三款 Fusion Pixel。10px 版用於 42px 主標題、Confirm／Cancel 及字形約 20px 的繁體中文說明；8px 版用於 24px 角色名、技能名、標籤與進度；12px 版用於 16px 輔助提示。raylib 以 ascent 到 descent 的行高載入，三款 atlas 的原始行高分別為 14／12／16px，繪製採整數倍縮放。繁體中文、間隔點及等待名單逗號皆明確載入；全部使用 point filter，測量與繪製採一致 spacing 並對齊整數座標。

### 選角狀態與未來串接

`client/ui/include/character_selection.hpp` 定義四個固定玩家座位、自己座位及各自的可選 confirmed 角色。每位玩家以單一 optional 角色記錄確認結果；`CanConfirm()` 依最新快照檢查角色占用，Mock 回覆另行驗證每個角色最多一人。

`CharacterSelection` 的本地 Preview 和外部 `CharacterSelectionState` 分開。`Update()` 回傳 `ConfirmRequested`（含角色）或 `CancelRequested` 意圖；確認結果只由 `SetState()` 更新。外部快照若已確認自己，會同步技能預覽並鎖定其他卡片。`selectionOpen=false` 可在 Server 結束選角時停止互動。地圖 Preview 不再包含選角 Mock；正式選角資料仍由 `gui_client` 的 Server 回覆更新。

正式串接由外層明確對應 Server 角色 ID，再處理操作意圖。成功的成員選角／取消結果及加入離開事件都轉為完整快照後呼叫 `SetState()`，拒絕或逾時不能先改 UI 確認結果；收到選角結束事件後停止操作，由 Server 階段切換決定是否進遊戲。

已核對現有 `PROTOCOL.md`、`server/protocol.c` 和 `server/room.c`：`SELECT` 會立即鎖定，不接受已鎖定玩家再次選角，目前沒有取消指令。`PLAYER_SELECTED` 雖有 locked 欄位，但不代表 Client 已能提出取消請求。當前 Server 也會拒絕重複角色；GUI 的停用僅為操作提示，正式版仍須由 Server 原子地判定占用並回覆成功或拒絕，不能相信本地快照永遠最新。

需與 Server 組員確認：取消請求如何表達、成功／拒絕如何回覆及廣播；取消是否釋放角色占用；全員鎖定／倒數結束與取消同時抵達時的處理順序；成員異動後的完整選角狀態及重新同步方式。這些目前均未新增網路指令，沒有修改 C Client／Server 或 Protocol。

## GUI 連線 Client

準備好下節的 UNP 程式庫後，在專案根目錄編譯。

```sh
cmake -S . -B build
cmake --build build --target gui_client
```

先啟動 Server，再於另一個終端機執行 GUI。跨電腦連線時換成 Server 的 IPv4 位址。

```sh
./build/gui_client 127.0.0.1
```

GUI 可建立／加入房間、準備和確認角色。全員準備後依 Server 廣播切換至選角畫面，選角結果以 Server 回覆為準。目前選角確認後會鎖定，逾時自動選角也會同步顯示。進入遊戲階段後會顯示等待遊戲畫面的狀態。

## 終端機 Client 與 Server

兩端都依賴課程使用的 UNP 程式庫。請先將 UNP 原始碼資料夾放在專案根目錄，命名為 `unpv13e`。這個資料夾已被 Git 忽略，需要各自在本機準備。

首次準備 UNP 時，在專案根目錄執行以下指令。

```sh
(cd unpv13e && ./configure)
make -C unpv13e/lib
make -C unpv13e/libfree
```

完成後應有 `unpv13e/lib/unp.h` 和 `unpv13e/libunp.a`。若本機已有可用的程式庫，可直接編譯專案。

```sh
make -C server
make -C client
make -C server test
```

先在一個終端機啟動 Server。

```sh
./server/server
```

再開另一個終端機，從專案根目錄連線。測試多人流程時可開兩個 Client。

```sh
./client/main 127.0.0.1
```

Server 使用 TCP 8888 埠。跨電腦測試時，將 `127.0.0.1` 換成 Server 的 IPv4 位址。

可先輸入 `ROOM_CREATE` 建房，另一個 Client 輸入 `ROOM_JOIN 0` 加入。兩邊各輸入 `READY`，收到選角階段廣播後，分別輸入 `SELECT 0` 與 `SELECT 1`。

## 相關文件

- [Client 進度與串接事項](client/PROGRESS.md)
- [UI 配色規範](client/UI_STYLE.md)
- [Client／Server 通訊協定](PROTOCOL.md)
- [Server 進度](server/PROGRESS.md)
