#ifndef GUI_ENTRY_H
#define GUI_ENTRY_H

/* Presentation ABI only. No raylib, sockets, ClientState, or wire protocol types. */
#include <stdint.h>
#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GUI_ABI_VERSION 11
#define GUI_NAME_CAPACITY 64
#define GUI_STATUS_CAPACITY 256
#define GUI_MAX_EFFECT_EVENTS 64
#define GUI_ERROR_TITLE_CAPACITY 96
#define GUI_ERROR_MESSAGE_CAPACITY 512

typedef enum { GUI_MENU, GUI_LOBBY, GUI_SELECTION, GUI_GAME, GUI_REVEAL, GUI_RESULTS } GuiScreenId;
/* GUI_REVEAL is display-only: use it for Select_Character_Countdown and keep
   it during Game_Start_Countdown if desired. C switches screen to GUI_GAME at
   Game_Start. Supply present/character_id/local_slot from confirmed results.
   No new State, timer, intent, network command, or struct layout is introduced. */
/* int storage also accommodates the GUI-only no-input sentinel. */
#define GUI_NO_DIRECTION (-1)
/* Direction masks: 1u << up, etc. Arrow and WASD aliases are combined. */
typedef enum { GUI_STATUS_INFO, GUI_STATUS_ERROR } GuiStatusKind;

typedef enum { GUI_ERROR_NOTICE, GUI_ERROR_FAILURE, GUI_ERROR_DISCONNECTED } GuiErrorSeverity;
typedef struct {
    int active; /* 0: no popup; 1: display the current error */
    uint64_t error_id; /* positive, unique for the entire gui_run (not per stage) */
    char title[GUI_ERROR_TITLE_CAPACITY];
    char message[GUI_ERROR_MESSAGE_CAPACITY]; /* UTF-8, NUL terminated */
    int severity; /* GuiErrorSeverity; appearance only, never triggers reconnect */
    int blocking; /* suspend underlying GUI input; state/animation keep updating */
    /* C queues errors and exposes one at a time until it receives DISMISS_ERROR.
       Keep the same ID/content while waiting. GUI suppresses acknowledged IDs,
       including in later snapshots/stages. Clearing active is also allowed.
       Dismissal does not retry, reconnect, change screens, or close the window. */
} GuiErrorPopup;

typedef enum {
    GUI_SKILL_UNKNOWN = 0, GUI_SKILL_READY = 1, GUI_SKILL_COOLDOWN = 2,
    GUI_SKILL_ACTIVE = 3, GUI_SKILL_PORTAL_SET = 4,
    GUI_SKILL_PASSIVE = 5, GUI_SKILL_UNAVAILABLE = 6
} GuiSkillStatus;
typedef struct {
    int skill_status; /* GuiSkillStatus; zero initialization means UNKNOWN, not READY */
    int skill_usable; /* C's authoritative permission; PORTAL_SET may still be usable.
                        UNKNOWN / COOLDOWN / PASSIVE / UNAVAILABLE must use 0.
                        No Q request or action scheduling is implied by this field. */
} GuiPlayerCombatSnapshot;

typedef struct {
    int bomb_count_known; /* 0 = unknown; 1 allows bomb_available to be zero */
    int bomb_available, bomb_capacity; /* local player's free slots and simultaneous placement limit */
} GuiLocalHudSnapshot;

typedef struct {
    int present, ready, character_id; /* character_id: -1 or 0..3 */
    char name[GUI_NAME_CAPACITY];     /* UTF-8, NUL terminated */
    int dead, dizzy;
    int position_known, x, y;        /* authoritative grid coordinates */
    int snap_position;              /* this update is a teleport/resync */
    int can_spectate;               /* host controls observable targets */
    int is_invisible;               /* C supplies active invisibility, not merely character type.
                                      GUI shows an invisible player at half opacity only to self or
                                      an authorized spectator currently following Coral. */
    GuiPlayerCombatSnapshot combat;
    int chaos_affected; /* C-provided direction-confusion state; GUI never remaps keys */
} GuiPlayerSnapshot;

typedef struct { int active, x, y; } GuiBombSnapshot;
typedef struct {
    int active, owner_slot, x, y;
    /* Full persistent state of the one portal this client is allowed to see
       (currently only the owner's PORTAL_PUT_AT). active=0 removes it.
       Do not reconstruct remote portals from moves. */
} GuiPortalSnapshot;

typedef struct {
    int player_id;     /* original room slot, 0..ROOM_MAX_PLAYERS-1 */
    int character_id;  /* saved round character, -1 if not yet known */
    int rank;          /* Server RANK, positive; ties retain identical numbers */
} GuiRankingEntry;
typedef struct {
    int complete; /* set only after the complete Server RANK and final game-end confirmation */
    int count;    /* entries with positive Server rank; omit rank-0/disconnected slots */
    GuiRankingEntry players[ROOM_MAX_PLAYERS];
    /* Preserve these round results independently of current room membership and
       character reset at the return period. Never derive ranks from deaths/lives.
       C queues operations and increments action_revision on an action response
       (success OR rejection). This lets GUI re-enable controls after rejection
       without treating unrelated member snapshots as a retry opportunity. */
    uint64_t action_revision;
    int action_pending;
} GuiResultsSnapshot;

/* One-shot presentation events, produced by C AFTER parsing authoritative events.
   These do not change map/player state or apply damage. No new wire commands.
   CRATE_BREAK: the crate's tile. EXPLOSION_TILE: one tile actually reached by fire.
   COLLISION_SPARK: the contact tile, NOT the final knockback/recoil position.
   Do not infer sparks from dizzy or an unchanged/rejected MOVE. */
typedef enum {
    GUI_EFFECT_CRATE_BREAK = 1,
    GUI_EFFECT_EXPLOSION_TILE = 2,
    GUI_EFFECT_COLLISION_SPARK = 3,
    GUI_EFFECT_TELEPORT_DEPART = 4,
    GUI_EFFECT_TELEPORT_ARRIVE = 5,
    GUI_EFFECT_PASSIVE_TRIGGER = 6 /* ingress prepared; no passive world artwork yet */
} GuiEffectType;
typedef struct {
    uint64_t explosion_id; /* 0 = legacy unknown geometry. Otherwise positive, unique within stage_id;
                             NOT just bomb_id, which can be reused. source_slot remains a PLAYER ID. */
    int origin_x, origin_y; /* original bomb coordinate, captured BEFORE its removal */
    uint32_t connections; /* Optional same-explosion neighbours (1u << up/down/left/right).
                            GUI uses origin and reported tiles to choose the flame shape. */
    int is_center; /* 1 exactly when event x/y equals origin; retain center sprite even if blocked */
    int complete; /* must be 1 for nonzero explosion_id: C has resolved the full group/geometry.
                    Buffer until EXPLODES_END before publishing. Then split >64 tiles over ordered
                    snapshots if needed; repeat this metadata per tile, clear events on ordinary updates.
                    Shared tiles must appear once PER contributing explosion, with distinct event_ids.
                    Wire-level globally deduplicated cells alone cannot recover all source geometry;
                    do not invent missing arms from map collision/range. Use legacy id=0 if unknown. */
} GuiExplosionTile;
typedef struct {
    uint64_t event_id; /* positive; new IDs strictly increase within stage_id */
    int type;         /* GuiEffectType */
    int x, y;         /* authoritative contact/effect tile, 0..mapLength-1 */
    int source_slot, target_slot; /* optional player slots; -1 if unknown/not applicable */
    int direction;    /* common.h direction, or GUI_NO_DIRECTION */
    GuiExplosionTile explosion; /* used only for EXPLOSION_TILE; zero for other effect types */
    uint64_t skill_action_id; /* TELEPORT events: positive unique action ID within stage_id.
                                DEPART/ARRIVE share this ID but use distinct event_ids.
                                source_slot=actor; x/y=depart/arrive tile respectively.
                                Publish only on confirmed authoritative teleport, NOT Q/OK SKILL.
                                Unknown endpoint: omit that endpoint's event, never guess it.
                                C filters invisible/unobservable actors/endpoints before delivery.
                                PASSIVE_TRIGGER: x/y=effect tile, source_slot=beneficiary. */
} GuiEffectEvent;
typedef struct {
    int create_room, join_room, leave_room;
    int ready; /* Permission to change the local player's Lobby ready state in either direction. */
    int preview_character, confirm_character, cancel_character;
    uint32_t confirmable_characters; /* bit 0..3; host decides occupation/rules */
    int move, put_bomb;
    int back_to_room; /* RETURN supported/allowed by C; never means ROOM_JOIN */
} GuiPermissions;

typedef struct {
    uint64_t sequence; /* strictly increasing per gui_run; do not coalesce updates */
    uint64_t stage_id; /* change on new room/round; stable within that stage */
    int screen; /* GuiScreenId, explicitly supplied by C */
    State phase;
    int room_id, local_slot; /* local_slot: -1 if unknown, else 0..3 */
    GuiPlayerSnapshot players[ROOM_MAX_PLAYERS];
    int map_valid;
    TileType map[mapLength][mapLength]; /* [x][y], common.h TileType values */
    GuiBombSnapshot bombs[maxbomb];
    int selection_open; /* host state, independent of the displayed clock */
    int selection_time_known;
    int selection_remaining_ms; /* refreshed by C when next_snapshot returns it */
    GuiPermissions allowed;
    int status_kind, join_error;
    char status[GUI_STATUS_CAPACITY]; /* already interpreted, NUL terminated */
    /* Events are additional to the complete state above, and only for GUI_GAME.
       Order by event_id (duplicates allowed for replay); GUI deduplicates per stage.
       Clear effect_count for ordinary snapshots. A missing event does NOT end FX.
       >64 events: split across ordered snapshots with new sequence values; retain
       the same stage_id and do not truncate. Never replay historical FX on resync.
       WALL_BREAK_AT produces BOTH CRATE_BREAK and EXPLOSION_TILE with distinct IDs.
       EXPLODES_END closes a protocol group, not the visual animation.
       GUI owns cosmetic timing; C still owns collision, damage, and destruction. */
    int effect_count;
    GuiEffectEvent effects[GUI_MAX_EFFECT_EVENTS];
    GuiErrorPopup error;
    GuiResultsSnapshot results;
    GuiPortalSnapshot portal;
    GuiLocalHudSnapshot local_hud;
} GuiSnapshot;

typedef enum {
    GUI_INTENT_CREATE_ROOM = 1, GUI_INTENT_JOIN_ROOM = 2,
    GUI_INTENT_LEAVE_ROOM = 3, GUI_INTENT_READY = 4,
    GUI_INTENT_CONFIRM_CHARACTER = 5, GUI_INTENT_CANCEL_CHARACTER = 6,
    GUI_INTENT_MOVE_INPUT = 7, GUI_INTENT_PUT_BOMB = 8,
    GUI_INTENT_PREVIEW_CHARACTER = 9, GUI_INTENT_WINDOW_CLOSED = 10,
    GUI_INTENT_DISMISS_ERROR = 11,
    GUI_INTENT_BACK_TO_ROOM = 12, /* C maps to existing RETURN; no GUI wire command */
    GUI_INTENT_USE_SKILL = 13, /* one Q press; C validates phase/life/skill and sends the request */
    GUI_INTENT_UNREADY = 14 /* C maps to the existing UNREADY request. */
} GuiIntentType;
typedef struct {
    int type; /* GuiIntentType */
    int room_id, character_id, direction;
    uint32_t held_directions, pressed_directions, released_directions;
    uint64_t error_id; /* DISMISS_ERROR only: ID of the acknowledged popup */
    /* MOVE_INPUT is a per-frame input sample, NOT an instruction to send MOVE.
       It includes neutral/released input even when allowed.move is false.
       C owns repeat timing, phase validation, and all network requests. */
} GuiIntent;

typedef enum {
    GUI_NEXT_IDLE = 0, GUI_NEXT_SNAPSHOT = 1, GUI_NEXT_STOP = 2,
    GUI_NEXT_ERROR = -1
} GuiNextResult;
typedef struct {
    unsigned int abi_version;
    void *context; /* opaque and borrowed; GUI never interprets it */
    /* Nonblocking. C may poll internally, but must return queued copies in order.
       1 fills *out; 0 = currently empty; 2 = owner requests stop; -1 = fatal error.
       Queue one FULL snapshot after EACH parsed movement/collision/map update.
       Report ordinary rejection/disconnection via status/error snapshots.
       To let the user acknowledge a popup, return IDLE while waiting rather than
       immediately returning ERROR/STOP, which ends gui_run and closes the window. */
    int (*next_snapshot)(void *context, GuiSnapshot *out);
    void (*on_intent)(void *context, const GuiIntent *intent);
} GuiHost;

typedef enum {
    GUI_RUN_CLOSED = 0, GUI_RUN_HOST_STOP = 1, GUI_RUN_HOST_ERROR = -1,
    GUI_RUN_SETUP_ERROR = -2, GUI_RUN_BAD_SNAPSHOT = -3
} GuiRunResult;
/* Blocking window loop, called by C main. No connect/close/ClientState ownership.
   Snapshots and intents are copied/consumed synchronously; do not retain pointers. */
int gui_run(const GuiHost *host);

#ifdef __cplusplus
}
#endif
#endif
