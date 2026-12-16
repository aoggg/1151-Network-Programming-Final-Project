/*
 * protocol.h：通訊協定解析與編碼
 * 整體實作順序：第 2 階段。
 * 宣告本模組對外資料型別、函式介面與回傳結果；不放全域變數定義。
 * 模組內實作順序：
 * 1. 依 docs/protocol.md 將完整一行轉為指令類型與參數。V
 * 2. 檢查未知指令、參數數量、型別與值域；區分解析成功與格式錯誤。V
 * 3. 將房間、玩家與遊戲結果編碼為 Server 訊息。V
 * 4. 只處理訊息格式；不操作 socket、不決定移動是否合法、不信任 Client 自報的玩家身分。V
 */
#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stddef.h>
#include"room.h"
#define PROTOCOL_MAX_MEMBERS 4

typedef enum {
    PROTOCOL_COMMAND_ROOM_CREATE,
    PROTOCOL_COMMAND_ROOM_JOIN,
    PROTOCOL_COMMAND_ROOM_LEAVE,
    PROTOCOL_COMMAND_ROOM_CREATE_ACK,
    PROTOCOL_COMMAND_ROOM_JOIN_ACK,
    PROTOCOL_COMMAND_ROOM_LEAVE_ACK,
    PROTOCOL_COMMAND_ROOM_CREATE_FAIL,
    PROTOCOL_COMMAND_ROOM_JOIN_FAIL,
    PROTOCOL_COMMAND_ROOM_LEAVE_FAIL,
    PROTOCOL_COMMAND_READY,
    PROTOCOL_COMMAND_SELECT, 
    PROTOCOL_COMMAND_DEAD,
    PROTOCOL_COMMAND_MOVE,
    PROTOCOL_COMMAND_PUT_BOMB, 
    PROTOCOL_COMMAND_SKILL,
    PROTOCOL_COMMAND_RETURN,
    PROTOCOL_COMMAND_UNREADY,
    PROTOCOL_COMMAND_UNSELECT, 
    PROTOCOL_COMMAND_SERVER_ROOM_ID,
    PROTOCOL_COMMAND_CLIENT_DISCONNECT,
    PROTOCOL_COMMAND_ROOM_CLOSED
} ProtocolCommandType;

typedef enum {
    PROTOCOL_PARSE_OK = 0,
    PROTOCOL_PARSE_EMPTY = -1,
    PROTOCOL_PARSE_UNKNOWN_COMMAND = -2,
    PROTOCOL_PARSE_ARGUMENT_COUNT = -3,
    PROTOCOL_PARSE_INVALID_INTEGER = -4,
    PROTOCOL_PARSE_OUT_OF_RANGE = -5
} ProtocolParseResult;

typedef struct {
    ProtocolCommandType type;
    int room_id;
    int character_id;
    int direction;
    int fd;
    int slot;
} ProtocolCommand;

ProtocolParseResult protocol_parse(char *message, size_t length,
                                   ProtocolCommand *command);
const char *protocol_parse_result_name(ProtocolParseResult result);
int protocol_format_ok(char *output, size_t capacity,
                       const char *request, int include_value, int value);
int protocol_format_room_entered(char *output, size_t capacity,
                                 int room_id, int member_id, const char *command);
int protocol_format_error(char *output, size_t capacity,
                          const char *request, const char *error_code);
int protocol_format_room_members(char *output, size_t capacity,
                                 int room_id, const int *member_ids);
int protocol_format_room_return_members(char *output, size_t capacity, const int *member_ids);
int protocol_format_player_ready(char *output, size_t capacity,
                                 int member_id, int ready);
int protocol_format_player_selected(char *output, size_t capacity,
                                    int member_id,
                                    int character_id, int locked);
int protocol_format_player_change_state(char *output, size_t capacity,
                                        int state);
int protocol_format_player_move(char *output, size_t capacity,
                                int member_id, int posx, int posy);
int protocol_format_player_hit(char *output, size_t capacity,
                                int member_id, int posx, int posy);
int protocol_format_dizzy_recover(char *output, size_t capacity,
                                int member_id);
int protocol_format_bomb_put(char *output, size_t capacity,
                                int member_id, int posx, int posy);
int protocol_format_wall_break(char *output, size_t capacity,
                                int posx, int posy);
int protocol_format_player_die(char *output, size_t capacity,
                                int member_id);
int protocol_format_bomb_explode(char *output, size_t capacity,
                                int member_id);
int protocol_format_bomb_explode_at(char *output, size_t capacity, int posx, int posy);
int protocol_format_bomb_explode_end(char *output, size_t capacity,
                                int member_id);
int protocol_format_player_win(char *output, size_t capacity,
                                int member_id);
int protocol_format_player_draw(char *output, size_t capacity,
                                int member_cnt, int *member_arr);
int protocol_format_rank(char *output, size_t capacity, int *member_arr);
int protocol_format_kick(char *output, size_t capacity);
int protocol_format_passive_skill_use(char *output, size_t capacity);
int protocol_format_other_player_skill_use(char *output, size_t capacity, int member_id, SkillType type);
int protocol_format_other_player_skill_end(char *output, size_t capacity, int member_id, SkillType type);
int protocol_format_skill_end(char *output, size_t capacity);
int protocol_format_skill_cd_end(char *output, size_t capacity);
int protocol_format_skill_affected(char *output, size_t capacity, SkillType type);
int protocol_format_skill_affected_end(char *output, size_t capacity, SkillType type);
int protocol_format_portal_put(char *output, size_t capacity, int posx, int posy);
int protocol_format_room_join_for_server(char *output, size_t capacity, int roomid, int slot);
int protocol_format_room_create_for_server(char *output, size_t capacity, int roomid, int slot);
int protocol_format_room_create_ack_for_server(char *output, size_t capacity, int slot);
int protocol_format_room_join_ack_for_server(char *output, size_t capacity, int slot);
int protocol_format_room_leave_for_server(char *output, size_t capacity, int slot);
int protocol_format_room_leave_ack_for_server(char *output, size_t capacity, int slot);
int protocol_format_room_leave_fail_for_server(char *output, size_t capacity);
int protocol_format_room_create_fail_for_server(char *output, size_t capacity, int slot);
int protocol_format_room_join_fail_for_server(char *output, size_t capacity, int slot);
int protocol_format_client_disconnect_for_server(char *output, size_t capacity);
int protocol_format_map_id(char *output, size_t capacity, int mapid);
int protocol_format_room_closed_for_server(char *output, size_t capacity);

#endif
