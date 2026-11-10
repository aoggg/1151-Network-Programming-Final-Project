/*
 * protocol 模組測試；實作順序：第 2 階段開始，隨對應功能逐步擴充。
 * 1. 合法指令與各參數解析。
 * 2. 未知指令、缺參數、多參數、數值越界與錯誤格式。
 * 3. 輸出訊息格式與容量不足回報；不要求真實網路連線。
 */

#include "protocol.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static ProtocolParseResult parse(const char *input, ProtocolCommand *command)
{
    char buffer[256];
    size_t length = strlen(input);
    assert(length < sizeof(buffer));
    memcpy(buffer, input, length + 1);
    return protocol_parse(buffer, length, command);
}

int main(void)
{
    ProtocolCommand command;
    char output[128];
    int members[] = {1, 3, 4};
    int length;

    assert(parse("ROOM_CREATE", &command) == PROTOCOL_PARSE_OK);
    assert(command.type == PROTOCOL_COMMAND_ROOM_CREATE);
    assert(parse("ROOM_JOIN 0", &command) == PROTOCOL_PARSE_OK);
    assert(command.type == PROTOCOL_COMMAND_ROOM_JOIN && command.room_id == 0);
    assert(parse("ROOM_LEAVE", &command) == PROTOCOL_PARSE_OK);
    assert(command.type == PROTOCOL_COMMAND_ROOM_LEAVE);
    assert(parse("READY", &command) == PROTOCOL_PARSE_OK);
    assert(command.type == PROTOCOL_COMMAND_READY);
    assert(parse("SELECT 2", &command) == PROTOCOL_PARSE_OK);
    assert(command.type == PROTOCOL_COMMAND_SELECT && command.character_id == 2);

    assert(parse("", &command) == PROTOCOL_PARSE_EMPTY);
    assert(parse("UNKNOWN", &command) == PROTOCOL_PARSE_UNKNOWN_COMMAND);
    assert(parse("ROOM_CREATE extra", &command) == PROTOCOL_PARSE_ARGUMENT_COUNT);
    assert(parse("ROOM_JOIN", &command) == PROTOCOL_PARSE_ARGUMENT_COUNT);
    assert(parse("ROOM_JOIN x", &command) == PROTOCOL_PARSE_INVALID_INTEGER);
    assert(parse("ROOM_JOIN 0 extra", &command) == PROTOCOL_PARSE_ARGUMENT_COUNT);
    assert(parse("READY 1", &command) == PROTOCOL_PARSE_ARGUMENT_COUNT);
    assert(parse("SELECT 2abc", &command) == PROTOCOL_PARSE_INVALID_INTEGER);

    length = protocol_format_ok(output, sizeof(output), "ROOM_CREATE", 1, 0);
    assert(length == (int)strlen("OK ROOM_CREATE 0\n"));
    assert(strcmp(output, "OK ROOM_CREATE 0\n") == 0);
    length = protocol_format_error(output, sizeof(output), "ROOM_JOIN", "ROOM_FULL");
    assert(length == (int)strlen("ERROR ROOM_JOIN ROOM_FULL\n"));
    assert(strcmp(output, "ERROR ROOM_JOIN ROOM_FULL\n") == 0);
    length = protocol_format_room_members(output, sizeof(output), 0, members, 3);
    assert(length == (int)strlen("ROOM_MEMBERS 0 3 1 3 4\n"));
    assert(strcmp(output, "ROOM_MEMBERS 0 3 1 3 4\n") == 0);
    assert(protocol_format_ok(output, 4, "ROOM_CREATE", 1, 0) < 0);
    assert(protocol_format_room_members(output, sizeof(output), 0, members, 5) < 0);

    puts("protocol tests passed");
    return 0;
}
