#include "skill_protocol.h"
#include "output.h"
#include <string.h>
#include <stdio.h>

void handle_skill_end(ClientState *client) {
    if (client->skill_using == 0) {
        output_error("SKILL END: not using skill");
        return;
    }
    client->skill_using = 0;

    int player_id = client->player_id;
    int character = client->character_id[player_id];
    if (character == invisible)
        client->visible_player |= 1 << player_id;
}

void handle_skill_cd_end(ClientState *client) {
    if (client->skill_available) {
        output_error("SKILL CD END: not in cd");
        return;
    }
    client->skill_available = 1;
}

void handle_player_skill_use(const char *msg, ClientState *client) {
    char skill[32];
    int id = 0;
    if (sscanf(msg, "PLAYER_SKILL_USE %d %31s", &id, skill) != 2) {
        output_error("SKILL USE: wrong message format");
        return;
    }
    if (!valid_id(id, client)) return;
    int character = client->character_id[id];
    if (character != invisible) {
        output_error("cannot use this skill");
        return;
    }
    if (strcmp(skill, "INVISIBLE")) {
        output_error("is there other skill?");
        return;
    }
    if (client->visible_player & (1 << id)) {
        client->visible_player &= ~(1 << id);
    }
    else {
        output_error("player already invisible");
        return;
    }
}

void handle_player_skill_end(const char *msg, ClientState *client) {
    int id = 0;
    char skill[32];
    if (sscanf(msg, "PLAYER_SKILL_END %d %31s", &id, skill) != 2) {
        output_error("SKILL END: wrong message format");
        return;
    }
    if (!valid_id(id, client)) return;
    int character = client->character_id[id];
    if (character != invisible) {
        output_error("don't have this skill");
        return;
    }
    if (strcmp(skill, "INVISIBLE")) {
        output_error("wrong skill");
        return;
    }
    if (client->visible_player & (1 << id)) {
        output_error("player not invisible");
        return;
    }
    else {
        client->visible_player |= (1 << id);
    }
}

void handle_skill_affected(const char *msg, ClientState *client) {
    char skill[32];
    if (sscanf(msg, "SKILL_AFFECTED %31s", skill) != 1) {
        output_error("SKILL AFFECT: wrong message format");
        return;
    }
    if (strcmp(skill, "CHANGE_DIRECTION") != 0) {
        output_error("wrong skill");
        return;
    }
    if (client->chaos_key) {
        output_error("already affected");
        return;
    }
    else {
        client->chaos_key = 1;
    }
}

void handle_skill_affected_end(const char *msg, ClientState *client) {
    char skill[32];
    if (sscanf(msg, "SKILL_AFFECTED_END %31s", skill) != 1) {
        output_error("SKILL AFFECTED END: wrong message format");
        return;
    }
    if (strcmp(skill, "CHANGE_DIRECTION") != 0) {
        output_error("wrong skill");
        return;
    }
    if (client->chaos_key) {
        client->chaos_key = 0;
    }
    else {
        output_error("not affected now");
        return;
    }
}

void handle_passive_skill_use(ClientState *client) {
    int player_id = client->player_id;
    int character = client->character_id[player_id];
    if (character == extra_life && client->extra_life) {
        client->extra_life = 0;
    }
    else {
        output_error("no passive skill can use");
        return;
    }
}

void handle_portal_put_at(const char *msg, ClientState *client) {
    int player_id = client->player_id;
    int character = client->character_id[player_id];
    if (character != teleport) {
        output_error("cannot put portal");
        return;
    }
    if (client->portal_put) {
        output_error("already put portal");
        return;
    }

    int x, y;
    if (sscanf(msg, "PORTAL_PUT_AT %d %d", &x, &y) != 2) {
        output_error("PORTAL_PUT_AT: wrong message format");
        return;
    }
    if (!valid_address(x, y)) return;
    client->portal = (XY){
        .x = x,
        .y = y
    };
    client->portal_put = 1;
}