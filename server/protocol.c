#include "protocol.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static ProtocolParseResult parse_int(const char *text, int *value)
{
    char *end;
    long parsed;

    errno = 0;
    parsed = strtol(text, &end, 10);
    if (text == end || *end != '\0')
        return PROTOCOL_PARSE_INVALID_INTEGER;
    if (errno == ERANGE || parsed < INT_MIN || parsed > INT_MAX)
        return PROTOCOL_PARSE_OUT_OF_RANGE;
    *value = (int)parsed;
    return PROTOCOL_PARSE_OK;
}

// if new protocal come here
ProtocolParseResult protocol_parse(char *message, size_t length,
                                   ProtocolCommand *command)
{
    char *saveptr = NULL;
    char *name;
    char *argument;
    char *extra;
    ProtocolParseResult result;

    if (message == NULL || command == NULL || length == 0)
        return PROTOCOL_PARSE_EMPTY;
    if (memchr(message, '\0', length) != NULL)
        return PROTOCOL_PARSE_INVALID_INTEGER;

    message[length] = '\0';
    name = strtok_r(message, " \t\r", &saveptr);
    if (name == NULL)
        return PROTOCOL_PARSE_EMPTY;
    argument = strtok_r(NULL, " \t\r", &saveptr);
    extra = strtok_r(NULL, " \t\r", &saveptr);

    if (strcmp(name, "ROOM_CREATE") == 0) {
        if (argument != NULL)
            return PROTOCOL_PARSE_ARGUMENT_COUNT;
        command->type = PROTOCOL_COMMAND_ROOM_CREATE;
        return PROTOCOL_PARSE_OK;
    }
    if (strcmp(name, "ROOM_JOIN") == 0) {
        if (argument == NULL || extra != NULL)
            return PROTOCOL_PARSE_ARGUMENT_COUNT;
        result = parse_int(argument, &command->room_id);
        if (result != PROTOCOL_PARSE_OK)
            return result;
        command->type = PROTOCOL_COMMAND_ROOM_JOIN;
        return PROTOCOL_PARSE_OK;
    }
    if (strcmp(name, "ROOM_LEAVE") == 0) {
        if (argument != NULL)
            return PROTOCOL_PARSE_ARGUMENT_COUNT;
        command->type = PROTOCOL_COMMAND_ROOM_LEAVE;
        return PROTOCOL_PARSE_OK;
    }
    if (strcmp(name, "READY") == 0) {
        if (argument != NULL)
            return PROTOCOL_PARSE_ARGUMENT_COUNT;
        command->type = PROTOCOL_COMMAND_READY;
        return PROTOCOL_PARSE_OK;
    }
    if (strcmp(name, "SELECT") == 0) {
        if (argument == NULL || extra != NULL)
            return PROTOCOL_PARSE_ARGUMENT_COUNT;
        result = parse_int(argument, &command->character_id);
        if (result != PROTOCOL_PARSE_OK)
            return result;
        command->type = PROTOCOL_COMMAND_SELECT;
        return PROTOCOL_PARSE_OK;
    }
    if (strcmp(name, "MOVE") == 0) {
        if (argument == NULL || extra != NULL)
            return PROTOCOL_PARSE_ARGUMENT_COUNT;
        result = parse_int(argument, &command->direction);
        if (result != PROTOCOL_PARSE_OK)
            return result;
        if(command->direction < up || command->direction > right)
            return PROTOCOL_PARSE_INVALID_INTEGER;
        command->type = PROTOCOL_COMMAND_MOVE;
        return PROTOCOL_PARSE_OK;
    }
    if (strcmp(name, "SKILL") == 0) {
        if (argument != NULL)
            return PROTOCOL_PARSE_ARGUMENT_COUNT;
        command->type = PROTOCOL_COMMAND_SKILL;
        return PROTOCOL_PARSE_OK;
    }
    if (strcmp(name, "PUT_BOMB") == 0) {
        if (argument != NULL)
            return PROTOCOL_PARSE_ARGUMENT_COUNT;
        command->type = PROTOCOL_COMMAND_PUT_BOMB;
        return PROTOCOL_PARSE_OK;
    }

    if (strcmp(name, "RETURN") == 0) {
        if (argument != NULL)
            return PROTOCOL_PARSE_ARGUMENT_COUNT;
        command->type = PROTOCOL_COMMAND_RETURN;
        return PROTOCOL_PARSE_OK;
    }
    return PROTOCOL_PARSE_UNKNOWN_COMMAND;
}

const char *protocol_parse_result_name(ProtocolParseResult result)
{
    switch (result) {
    case PROTOCOL_PARSE_OK: return "OK";
    case PROTOCOL_PARSE_EMPTY: return "EMPTY";
    case PROTOCOL_PARSE_UNKNOWN_COMMAND: return "UNKNOWN_COMMAND";
    case PROTOCOL_PARSE_ARGUMENT_COUNT: return "ARGUMENT_COUNT";
    case PROTOCOL_PARSE_INVALID_INTEGER: return "INVALID_INTEGER";
    case PROTOCOL_PARSE_OUT_OF_RANGE: return "OUT_OF_RANGE";
    }
    return "UNKNOWN_PARSE_ERROR";
}

static int finish_format(int written, size_t capacity)
{
    if (written < 0 || (size_t)written >= capacity)
        return -1;
    return written;
}

int protocol_format_ok(char *output, size_t capacity,
                       const char *request, int include_value, int value)
{
    int written;
    if (output == NULL || capacity == 0 || request == NULL)
        return -1;
    if (include_value)
        written = snprintf(output, capacity, "OK %s %d\n", request, value);
    else
        written = snprintf(output, capacity, "OK %s\n", request);
    return finish_format(written, capacity);
}

int protocol_format_room_entered(char *output, size_t capacity,
                                 int room_id, int member_id, const char *command)
{
    int written;

    if(output == NULL || capacity == 0 || command == NULL)
        return -1;
    written = snprintf(output, capacity, "OK %s %d %d\n",
                       command, room_id, member_id);
    return finish_format(written, capacity);
}

int protocol_format_error(char *output, size_t capacity,
                          const char *request, const char *error_code)
{
    int written;
    if (output == NULL || capacity == 0 || request == NULL || error_code == NULL)
        return -1;
    written = snprintf(output, capacity, "ERROR %s %s\n", request, error_code);
    return finish_format(written, capacity);
}

int protocol_format_room_members(char *output, size_t capacity,
                                 int room_id, const int *member_ids,
                                 size_t member_count)
{
    size_t used;
    int written;

    if (output == NULL || capacity == 0 || member_ids == NULL ||
        member_count > PROTOCOL_MAX_MEMBERS)
        return -1;
    written = snprintf(output, capacity, "ROOM_MEMBERS %d %zu", room_id,
                       member_count);
    if (written < 0 || (size_t)written >= capacity)
        return -1;
    used = (size_t)written;
    for (size_t i = 0; i < member_count; i++) {
        written = snprintf(output + used, capacity - used, " %d", member_ids[i]);
        if (written < 0 || (size_t)written >= capacity - used)
            return -1;
        used += (size_t)written;
    }
    written = snprintf(output + used, capacity - used, "\n");
    if (written < 0 || (size_t)written >= capacity - used)
        return -1;
    return (int)(used + (size_t)written);
}

int protocol_format_room_return_members(char *output, size_t capacity,
                                 int room_id, const int *member_ids,
                                 size_t member_count)
{
    size_t used;
    int written;

    if (output == NULL || capacity == 0 || member_ids == NULL ||
        member_count > PROTOCOL_MAX_MEMBERS)
        return -1;
    
    size_t ret_cnt = member_count;
    for (size_t i = 0; i < member_count; i++) {
        if(member_ids[i] == -1) ret_cnt--;
    }

    written = snprintf(output, capacity, "RETURN_MEMBERS %zu", ret_cnt);
    if (written < 0 || (size_t)written >= capacity)
        return -1;
    used = (size_t)written;
    for (size_t i = 0; i < member_count; i++) {
        if(member_ids[i] == -1) continue;
        written = snprintf(output + used, capacity - used, " %d", member_ids[i]);
        if (written < 0 || (size_t)written >= capacity - used)
            return -1;
        used += (size_t)written;
    }
    written = snprintf(output + used, capacity - used, "\n");
    if (written < 0 || (size_t)written >= capacity - used)
        return -1;
    return (int)(used + (size_t)written);
}


int protocol_format_player_ready(char *output, size_t capacity,
                                 int member_id, int ready)
{
    int written;

    if(output == NULL || capacity == 0 || (ready != 0 && ready != 1))
        return -1;
    written = snprintf(output, capacity, "PLAYER_READY %d %d\n",
                       member_id, ready);
    return finish_format(written, capacity);
}

int protocol_format_player_selected(char *output, size_t capacity,
                                    int member_id,
                                    int character_id, int locked)
{
    int written;

    if(output == NULL || capacity == 0 || (locked != 0 && locked != 1))
        return -1;
    written = snprintf(output, capacity, "PLAYER_SELECTED %d %d %d\n",
                       member_id, character_id, locked);
    return finish_format(written, capacity);
}

int protocol_format_player_change_state(char *output, size_t capacity,
                                        int state)
{
    int written;

    if(output == NULL || capacity == 0 || state < Wait_For_Join || state > Game_End)
        return -1;
    written = snprintf(output, capacity, "STATE_CHANGE_TO %d\n",
                       state);
    return finish_format(written, capacity);
}



int protocol_format_player_move(char *output, size_t capacity,
                                int member_id, int posx, int posy)
{
    int written;

    if(output == NULL || capacity == 0 || posx < 0 || posx >= mapLength || posy < 0 || posy >= mapLength)
        return -1;
    written = snprintf(output, capacity, "PLAYER %d MOVE_TO %d %d\n",
                       member_id, posx, posy);
    return finish_format(written, capacity);
}

int protocol_format_bomb_put(char *output, size_t capacity,
                                int member_id, int posx, int posy)
{
    int written;

    if(output == NULL || capacity == 0 || posx < 0 || posx >= mapLength || posy < 0 || posy >= mapLength)
        return -1;
    written = snprintf(output, capacity, "BOMB %d PUT_AT %d %d\n",
                       member_id, posx, posy);
    return finish_format(written, capacity);
}

int protocol_format_bomb_explode(char *output, size_t capacity,
                                int member_id)
{
    int written;

    if(output == NULL || capacity == 0 )
        return -1;
    written = snprintf(output, capacity, "BOMB %d EXPLODES\n",
                       member_id);
    return finish_format(written, capacity);
}

int protocol_format_bomb_explode_end(char *output, size_t capacity,
                                int member_id)
{
    int written;

    if(output == NULL || capacity == 0 )
        return -1;
    written = snprintf(output, capacity, "BOMB %d EXPLODES_END\n",
                       member_id);
    return finish_format(written, capacity);
}

int protocol_format_bomb_explode_at(char *output, size_t capacity, int posx, int posy)
{
    int written;

    if(output == NULL || capacity == 0 || posx < 0 || posx >= mapLength || posy < 0 || posy >= mapLength)
        return -1;
    written = snprintf(output, capacity, "EXPLODES_AT %d %d\n",
                       posx, posy);
    return finish_format(written, capacity);
}

int protocol_format_wall_break(char *output, size_t capacity,
                                int posx, int posy)
{
    int written;

    if(output == NULL || capacity == 0 || posx < 0 || posx >= mapLength || posy < 0 || posy >= mapLength)
        return -1;
    written = snprintf(output, capacity, "WALL_BREAK_AT %d %d\n",
                       posx, posy);
    return finish_format(written, capacity);
}


int protocol_format_player_hit(char *output, size_t capacity,
                                int member_id, int posx, int posy)
{
    int written;

    if(output == NULL || capacity == 0 || posx < 0 || posx >= mapLength || posy < 0 || posy >= mapLength)
        return -1;
    written = snprintf(output, capacity, "PLAYER %d HIT_AND_MOVE_TO %d %d\n",
                       member_id, posx, posy);
    return finish_format(written, capacity);
}

int protocol_format_dizzy_recover(char *output, size_t capacity,
                                int member_id)
{
    int written;

    if(output == NULL || capacity == 0)
        return -1;
    written = snprintf(output, capacity, "PLAYER %d DIZZY_RECOVER\n",
                       member_id);
    return finish_format(written, capacity);
}

int protocol_format_player_die(char *output, size_t capacity,
                                int member_id)
{
    int written;

    if(output == NULL || capacity == 0)
        return -1;
    written = snprintf(output, capacity, "PLAYER %d DIE\n",
                       member_id);
    return finish_format(written, capacity);
}


int protocol_format_player_win(char *output, size_t capacity,
                                int member_id)
{
    int written;

    if(output == NULL || capacity == 0)
        return -1;
    written = snprintf(output, capacity, "PLAYER %d WIN\n",
                       member_id);
    return finish_format(written, capacity);
}

int protocol_format_player_draw(char *output, size_t capacity,
                                int member_cnt, int *member_arr)
{
    int written;

    if(output == NULL || capacity == 0 || member_cnt <= 0 || member_cnt > 4 || member_arr == NULL)
        return -1;

    switch(member_cnt){
        case 2:
            written = snprintf(output, capacity, "DRAW %d PLAYER %d %d\n",member_cnt, member_arr[0], member_arr[1]);
            break;
        case 3:
            written = snprintf(output, capacity, "DRAW %d PLAYER %d %d %d\n",member_cnt, member_arr[0], member_arr[1], member_arr[2]);
            break;
        case 4:
            written = snprintf(output, capacity, "DRAW %d PLAYER %d %d %d %d\n",member_cnt, member_arr[0], member_arr[1], member_arr[2], member_arr[3]);
            break;
            
    }

    return finish_format(written, capacity);
}

int protocol_format_rank(char *output, size_t capacity, int *member_arr)
{
    int written;

    if(output == NULL || capacity == 0 || member_arr == NULL)
        return -1;

    written = snprintf(output, capacity, "RANKING PLAYER 0 RANK %d PLAYER 1 RANK %d PLAYER 2 RANK %d PLAYER 3 RANK %d\n",member_arr[0], member_arr[1], member_arr[2], member_arr[3]);

    
    return finish_format(written, capacity);
}

int protocol_format_kick(char *output, size_t capacity)
{
    int written;

    if(output == NULL || capacity == 0)
        return -1;

    written = snprintf(output, capacity, "KICK\n");

    
    return finish_format(written, capacity);
}