# GUI 入口新增資料（ABI 11）

`gui_run(const GuiHost *)`、`next_snapshot`、`on_intent` 的簽名與既有操作編號不變。
C 端包含最新 `gui_entry.h`，使用 `GUI_ABI_VERSION` 並重新建置。GUI 不持有
ClientState、不連線、不解析協定。

遊戲畫面每次按下 Q 會回報 `GUI_INTENT_USE_SKILL = 13`，長按不連發。
C 的 `on_intent` 需接收此意圖，確認遊戲階段、存活與技能狀態後決定是否送出請求；
GUI 不會自行改成技能已啟動、扣冷卻或組裝協定文字。既有操作編號不變。

## Lobby 準備與取消

Lobby 依本機玩家的 `players[local_slot].ready` 顯示 READY 或 CANCEL READY。
`allowed.ready` 表示目前可切換準備狀態，兩個方向共用。C 端處理
`GUI_INTENT_READY`（4）與 `GUI_INTENT_UNREADY`（14），分別送出既有的 READY 與 UNREADY。
按鈕與玩家卡片在收到新的 Ready 快照後更新（取消時為 `PLAYER_READY <id> 0`）。

## 玩家炸彈與技能

炸彈額度在 `snapshot.local_hud`，每張完整快照只填一次本機玩家的資料。
在 `fill_game_snapshot()` 中，可把原本玩家迴圈內的三個欄位移到迴圈外：

```c
out->local_hud.bomb_count_known = 1;
out->local_hud.bomb_capacity = maxbomb4player;
out->local_hud.bomb_available = maxbomb4player - client->bombcnt;
```

| 欄位 | C Client 提供的內容 |
| --- | --- |
| `bomb_count_known` | 是否知道這位玩家的炸彈額度；0 表示未知 |
| `bomb_available` | 還能同時放置幾顆炸彈；由 C 計算，不是整局剩餘使用次數 |
| `bomb_capacity` | 同時放置上限，目前共用設定為 `maxbomb4player` |

技能狀態仍填入 `snapshot.players[slot].combat`。

| 欄位 | C Client 提供的內容 |
| --- | --- |
| `skill_status` | `GUI_SKILL_UNKNOWN/READY/COOLDOWN/ACTIVE/PORTAL_SET/PASSIVE/UNAVAILABLE` |
| `skill_usable` | 當下是否可用；PORTAL_SET 仍可能可用，不必等同 READY |

零初始化表示未知，不表示 READY 或零炸彈。
Honey 不交付生命數，尚未消耗使用 `PASSIVE`，消耗後使用 `UNAVAILABLE`。
UNKNOWN、COOLDOWN、PASSIVE、UNAVAILABLE 的 `skill_usable` 必須為 0。
技能能否送出仍由 C 判斷；這些欄位不會自行發送任何操作。

### 右側技能欄顯示

- `ACTIVE`：圖示覆蓋 `#63777A`、45% 不透明度，不顯示冷卻秒數。
- `COOLDOWN`：保留遮罩，圖示上顯示奶油白的剩餘整秒數。
  GUI 收到冷卻狀態後自行計時，Coral 15 秒、Mist 25 秒。Sage 從收到放門狀態開始計 20 秒。
  C 端只提供技能狀態與可用性。一般快照或其他玩家更新不會重設倒數。
- 倒數到 0 不會自行變 READY；等 C 回報 `READY` 才恢復彩色。
- Honey 尚未消耗為 `PASSIVE`，消耗後請回報 `UNAVAILABLE`：顯示 USED、套遮罩，沒有 Q 或冷卻倒數。
- Sage 仍可再次使用的傳送門請回報 `PORTAL_SET`，與一般 READY 分開顯示。
- 其他角色或狀態缺資料時顯示 NO DATA，不會用預覽數值代替。

離線預覽：`./build/gui_preview --hud-demo`。
`1–4` 切角色、`H` 或 `Q` 切換模擬技能階段、`B` 切炸彈數量、`M` 切小地圖。
例如 `--hud-demo --hud-character mist --hud-state cooldown` 可直接檢查 25 秒倒數；
`--hud-demo --hud-character honey --hud-state used` 可檢查已消耗的被動技能。

## 每顆爆炸的火焰資料

沿用 `GUI_EFFECT_EXPLOSION_TILE`，每個實際火焰格的 `GuiEffectEvent` 新增
`explosion`（`GuiExplosionTile`）。既有 `event_id` 仍在同一 stage 中遞增，
`x/y` 仍是該格位置。`source_slot` 是玩家編號，不能拿來存炸彈編號。

| `explosion` 欄位 | 內容 |
| --- | --- |
| `explosion_id` | 本次爆炸的正整數識別碼，同一 stage 不重用；不能只用會回收的 bomb_id |
| `origin_x/origin_y` | 炸彈爆炸前的位置；C 必須在刪除炸彈資料前保存 |
| `connections` | 此格屬於**這顆爆炸**的連接方向，使用 `1u << up/down/left/right` 組合 |
| `is_center` | 此格是否等於上述炸彈中心，中心即使被擋住也保留中心 Sprite |
| `complete` | 非零 explosion_id 必須填 1，表示 C 已收齊並確認這組的幾何資訊 |

`connections` 表示「朝哪邊接到同一次爆炸的相鄰格」，不是火焰傳播方向。
例如右側尾端只有 `1u << left`，中間橫線為 `(1u << left) | (1u << right)`。
GUI 以中心決定非中心格的水平／垂直軸向，並用同一個爆炸 ID 的相鄰格或
方向提示判斷是否繼續向外。即使 `connections=0`，仍可畫出朝向正確的尾端。
如果連鎖廣播略過中心格，GUI 仍會依爆炸中心座標顯示該中心。

C 收到完整的一組、解析到既有 `EXPLODES_END` 後，才交付這組事件。
一組超過 `GUI_MAX_EFFECT_EVENTS` 時，可拆成有序的多張快照，保持相同
`stage_id`、`explosion_id`，並沿用完整的地圖／玩家狀態。GUI 會讓同一組共用動畫起點。
一般快照把 `effect_count` 清成 0，不要不停產生新的事件 ID 重播舊火焰。

同一格若屬於兩次爆炸，需要提供兩筆不同 `event_id` 的貢獻，分別填各自的
`explosion_id` 和連接方向；不能先將兩顆炸彈的方向合併後再當成同一來源。
GUI 只合成實際覆蓋到同一格的火焰，不會接上旁邊無關的火焰。

既有協定會在同一輪跨炸彈去除重複火焰格，所以現有分組資料**不一定足以還原**
每顆炸彈完整的幾何。這是 C／Server 資料完整性的需求，不是已新增的協定指令。
來源不完整時，保留 `explosion_id = 0`：GUI 沿用舊式鄰格判斷，無法保證獨立十字。
不要從目前地圖、猜測半徑或 GUI 自己跑碰撞來補格子。

木箱破壞仍交付獨立的 `GUI_EFFECT_CRATE_BREAK`，並交付同格的火焰事件；
地圖破壞與玩家傷害一律以 C 的權威快照為準。

## Sage 傳送門與技能事件

`snapshot.portal` 為單一傳送門的完整持續狀態。active=1 時填入
`owner_slot`、`x/y`，位置使用格子座標；active=0 表示目前沒有門。
Client 必須保留原始門座標，不能只提供 PORTAL_SET 字樣。
只有 owner 收到門位置的現有協定下，只交付該 Client 自己的門，不能補出遠端門。
每張快照都保留已存在的門；active 清為 0 才移除。GUI 不設門的存活秒數。

傳送成功使用既有 `effects[]` 通道，新增兩種一次性事件：

| type | x/y | source_slot | skill_action_id |
| --- | --- | --- | --- |
| `GUI_EFFECT_TELEPORT_DEPART` (4) | 傳送前的位置 | 使用技能的玩家 | 該次傳送的正整數 ID |
| `GUI_EFFECT_TELEPORT_ARRIVE` (5) | 權威目的地 | 同一位玩家 | 與出發事件相同 |

兩筆使用不同且遞增的 `event_id`；`target_slot=-1`、
`direction=GUI_NO_DIRECTION`、`explosion` 全零。
`skill_action_id` 在同一 stage 不重用，用來讓兩端動畫同步，不是網路指令編號。
只知道其中一端時只交付該端事件，不猜測另一端座標。

同一批快照應包含已更新的玩家目的地、`snap_position=1`、門的 active=0，
以及已確認的出發／抵達事件。即使只傳一格也要 snap。
下一筆普通更新把 snap_position 清回 0，effect_count 清回 0；重播 event_id 不會重播動畫。
GUI 立即使用新位置，播放約 300ms 的三格特效，不延遲網路處理或改寫權威座標。

請在移除門或覆寫玩家座標前保存出發點與門位置，但**只在權威移動確認成功後**
交付事件，不能因為按 Q、收到 OK SKILL、距離很遠或門消失就自行判定傳送成功。
遠端一般 MOVE_TO 不一定能區分傳送或其他移位；不知道原因時只更新位置，不發送技能事件。
C 也須過濾不可見玩家與不允許知道的端點，GUI 不要求額外揭露隱藏資訊。

Sage 的冷卻從收到 `GUI_SKILL_PORTAL_SET` 開始。門存在且仍可返回時，
填入 `skill_status=GUI_SKILL_PORTAL_SET` 和當下的 `skill_usable`。
傳送後轉為 `GUI_SKILL_COOLDOWN` 時，GUI 沿用放門時開始的倒數。
傳送門的顯示由 `portal.active` 決定。

`players[i].chaos_affected` 為 C 提供的持續混亂狀態，GUI 不重排按鍵；
`GUI_EFFECT_PASSIVE_TRIGGER` (6) 可交付 Honey 被動觸發一次事件（source_slot=受益玩家、
x/y=特效位置）。被動消耗仍用 combat 狀態維護。

`chaos_affected` 現在會顯示 `chaos_stars.png` 的三格頭頂循環動畫，清為 0 後立即移除。
目前只有本機收到 SKILL_AFFECTED／END 時，C 可用
`snapshot.players[client->player_id].chaos_affected = client->chaos_key` 交付；
其他玩家只填入已知且允許顯示的狀態，不要因 Mist 正在施放就把所有玩家旗標設成 1。
隱形遠端玩家不顯示星星，本機隱形時星星同樣半透明；死亡後不顯示。
可用 `./build/gui_preview --chaos-demo` 預覽，或加 `--dizzy-demo` 檢查兩種星星同時顯示。

離線 Sage 預覽：`./build/gui_preview --portal-demo`。
按 Q 放門，WASD 移開後再次 Q 傳送；傳送前後特效都使用既有 portal.png／transfer.png。
預覽冷卻與成功結果完全由離線 Mock 產生，不連線也不測試正式碰撞規則。
