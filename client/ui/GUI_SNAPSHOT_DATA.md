# GUI 入口新增資料（ABI 6）

`gui_run(const GuiHost *)`、`next_snapshot`、`on_intent` 的簽名與既有操作編號不變。
C 端包含最新 `gui_entry.h`，使用 `GUI_ABI_VERSION` 並重新建置。GUI 不持有
ClientState、不連線、不解析協定；本次也沒有加回右側 HUD 或新增 Q 的操作意圖。

## 玩家炸彈與技能

填入 `snapshot.players[slot].combat`，每張完整快照保留目前已知數值。

| 欄位 | C Client 提供的內容 |
| --- | --- |
| `bomb_count_known` | 是否知道這位玩家的炸彈額度；0 表示未知 |
| `bomb_available` | 還能同時放置幾顆炸彈；由 C 計算，不是整局剩餘使用次數 |
| `bomb_capacity` | 同時放置上限，目前共用設定為 `maxbomb4player` |
| `skill_status` | `GUI_SKILL_UNKNOWN/READY/COOLDOWN/ACTIVE/PORTAL_SET/PASSIVE/UNAVAILABLE` |
| `skill_usable` | 當下是否可用；PORTAL_SET 仍可能可用，不必等同 READY |
| `cooldown_known` | 是否知道冷卻資料 |
| `cooldown_remaining_ms` | 交付這張快照時的剩餘冷卻毫秒 |
| `cooldown_total_ms` | 這次冷卻總毫秒數；不要由 GUI 猜測角色設定 |
| `lives_known/remaining_lives` | 是否知道實際剩餘生命，以及生命數 |

零初始化表示未知，不表示 READY、零炸彈或零生命。
UNKNOWN、COOLDOWN、PASSIVE、UNAVAILABLE 的 `skill_usable` 必須為 0。
技能能否送出仍由 C 判斷；這些欄位不會自行發送任何操作。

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
非中心只能是中心所在橫列或直欄上的直線／尾端；不能填轉角或 T 字。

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
