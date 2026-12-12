/*
 * skill.c：四個技能與冷卻
 * 整體實作順序：第 11 階段。
 * 實作本模組的行為。
 * 模組內實作順序：
 * 1. 先與 Client 確認四個技能各自的效果、目標、距離、持續時間與冷卻。
 * 2. 先完成第一個技能的施放驗證、效果與冷卻，再依序完成第二至第四個。
 * 3. 驗證玩家存活、階段、暈眩、目標與冷卻等條件。
 * 4. 使用截止時間管理持續效果及冷卻，回報技能與狀態變化。
 * 5. 處理技能互動、死亡、離線與重開時的效果清理；不直接操作 socket。
 */
//隱形、兩條命、傳送、操作調換
//skill_using, skill_usable;
//inv, change -> 1 when use / 1 when cd end && not using
//life -> 0 / 1 when not dead, 0 when dead once
//teleport -> 1 when portol on field / 1 when (no portal && cd end) || portal on field

#include "skill.h"

const int skill_cd[skilltype_cnt] = {15, 0, 20, 25};
const int skill_lasting[skilltype_cnt] = {8, 0, 0, 10};
static int timespec_reached(const struct timespec *now,
                            const struct timespec *deadline)
{
    if(now->tv_sec != deadline->tv_sec)
        return now->tv_sec > deadline->tv_sec;
    return now->tv_nsec >= deadline->tv_nsec;
}

void skill_init(Game *game, int player_id){
    switch (game->player[player_id].skill_type)
    {
    case invisible:{
        game->player[player_id].skill_using = 0;
        game->player[player_id].skill_usable = 1;
        break;
    }
    case extra_life:{
        game->player[player_id].skill_using = 0;
        game->player[player_id].skill_usable = 1;
        break;
    }
    case teleport:{
        game->player[player_id].skill_using = 0;
        game->player[player_id].skill_usable = 1;
        break;
    }
    case change_direction:{
        game->player[player_id].skill_using = 0;
        game->player[player_id].skill_usable = 1;
        break;
    }
    default:
        game->player[player_id].skill_using = 0;
        game->player[player_id].skill_usable = 0;
    }

    return;
}

int skill_used(Game *game, int player_id, int call_by_user, GameSkillResult *res){
    if(game->player[player_id].skill_usable == 0){
        return Game_ERROR_SKILL_NOT_ENABLE;
    }
    else if(game->player[player_id].skill_using == 1){
        if(game->player[player_id].skill_type != teleport) return Game_ERROR_SKILL_USING;
    }
    if(game->player[player_id].state != normal && call_by_user) return Game_ERROR_INVAILD_STATE;
    res->type = game->player[player_id].skill_type;

    switch (game->player[player_id].skill_type)
    {
    case invisible:{
        if(!call_by_user) return Game_ERROR_NOT_PASSIVE_SKILL;
        if(clock_gettime(CLOCK_MONOTONIC, &(game->player[player_id].skill_lasting_timeout)) < 0)
                return Game_ERROR_CLOCK;
        game->player[player_id].skill_lasting_timeout.tv_sec += skill_lasting[invisible];
        game->player[player_id].skill_using = 1;
        game->player[player_id].skill_usable = 0;
        game->player[player_id].is_invisible = 1;
        break;
    }
    case extra_life:{
        if(call_by_user) return Game_ERROR_NOT_ACTIVE_SKILL;
        if(game->player[player_id].skill_usable == -1) return Game_ERROR_PASSIVE_USED;
        // game->player[player_id].skill_usable = -1;
        // game->player[player_id].skill_using = 0;
        break;
    }
    case teleport:{
        if(!call_by_user) return Game_ERROR_NOT_PASSIVE_SKILL;
        if(game->player[player_id].skill_using == 1){
            if(teleport_move(game, player_id) == 0) return Game_ERROR_SKILL_NOT_ENABLE;
            game->player[player_id].skill_using = 0;
            game->player[player_id].skill_usable = 0;
            res->portal_pos = game->portal_pos;
            game->portal_on_field = 0;
            game->portal_pos.x = -1;
            game->portal_pos.y = -1;
            res->need_teleport = 1;
            break;
        }
        if(clock_gettime(CLOCK_MONOTONIC, &(game->player[player_id].skill_cd_timeout)) < 0)
                return Game_ERROR_CLOCK;
        game->player[player_id].skill_cd_timeout.tv_sec += skill_cd[teleport];
        game->player[player_id].skill_using = 1;
        game->player[player_id].skill_usable = 1;
        game->portal_on_field = 1;
        game->portal_pos.x = game->player[player_id].pos.x;
        game->portal_pos.y = game->player[player_id].pos.y;
        res->portal_pos = game->portal_pos;
        break;
    }
    case change_direction:{
        if(!call_by_user) return Game_ERROR_NOT_PASSIVE_SKILL;
        if(clock_gettime(CLOCK_MONOTONIC, &(game->player[player_id].skill_lasting_timeout)) < 0)
                return Game_ERROR_CLOCK;
        game->player[player_id].skill_lasting_timeout.tv_sec += skill_lasting[change_direction];
        game->player[player_id].skill_using = 1;
        game->player[player_id].skill_usable = 0;
        for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
            if(i != player_id){
                game->player[i].is_random_direction = 1;
                int dir_used[4] = {0};
                for(int j = 0; j < 4; j++){
                    int r;
                    while(1){
                        r = rand() % 4;
                        if(dir_used[r] == 0) break;
                    }
                    game->player[i].random_direction[j] = r;
                    dir_used[r] = 1;
                }
            }
        }
        break;
    }
    default:
        return Game_ERROR_INVALID_SKILL;
    }
    res->is_success = 1;
    return Game_SUCCESS;
}

int skill_timeout_reaching(Game *game, int player_id){

    switch (game->player[player_id].skill_type)
    {
    case invisible:{
        if(game->player[player_id].skill_using == 1){
            if(clock_gettime(CLOCK_MONOTONIC, &(game->player[player_id].skill_cd_timeout)) < 0)
                return Game_ERROR_CLOCK;
            game->player[player_id].skill_cd_timeout.tv_sec += skill_cd[invisible];
            game->player[player_id].skill_using = 0;
            game->player[player_id].is_invisible = 0;
            XY newpos;
            if(find_nearest_road(game, player_id, &newpos) == 1){
                game->player[player_id].pos.x = newpos.x;
                game->player[player_id].pos.y = newpos.y;
            }
        }
        else if(game->player[player_id].skill_usable == 0){
            game->player[player_id].skill_usable = 1;
        }
        break;
    }
    case extra_life:{
        return Game_ERROR_NOT_ACTIVE_SKILL;
    }
    case teleport:{
        if(game->player[player_id].skill_usable == 0){
            game->player[player_id].skill_usable = 1;
        }
        else return Game_ERROR_TIMEOUT_NONEED;
        break;
    }
    case change_direction:{
        if(game->player[player_id].skill_using == 1){
            if(clock_gettime(CLOCK_MONOTONIC, &(game->player[player_id].skill_cd_timeout)) < 0)
                return Game_ERROR_CLOCK;
            game->player[player_id].skill_cd_timeout.tv_sec += skill_cd[change_direction];
            game->player[player_id].skill_using = 0;
            for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
                if(i != player_id) game->player[i].is_random_direction = 0;
            }
        }
        else if(game->player[player_id].skill_usable == 0){
            game->player[player_id].skill_usable = 1;
        }
        break;
    }
    default:
        return Game_ERROR_INVALID_SKILL;
    }

    return Game_SUCCESS;

}

int find_nearest_road(Game *game, int playerid, XY *moveto){
    XY now_pos = game->player[playerid].pos;
    if(map_return_type(game, now_pos) == road){
        int flag  = 0;
        for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
            if(i == playerid || game->player[i].state == not_exist || game->player[i].state == dead) continue;
            if(now_pos.x == game->player[i].pos.x && now_pos.y == game->player[i].pos.y) flag = 1;
        }
        if(flag == 0) return 0;
    }

    int visited[mapLength][mapLength] = {0};
    XY queue[mapLength * mapLength];
    int head = 0, last = 0;
    const int dx[4] = {0, 0, -1, 1};
    const int dy[4] = {-1, 1, 0, 0};

    queue[last] = now_pos;
    last++;
    visited[now_pos.x][now_pos.y] = 1;
    while(head < last){
        XY cur = queue[head++];
        for(int i = 0; i < 4; i++){
            XY next;
            next.x = cur.x + dx[i];
            next.y = cur.y + dy[i];
            if(next.x < 0 || next.y < 0 || next.x >= mapLength || next.y >= mapLength) continue;
            if(visited[next.x][next.y]) continue;
            visited[next.x][next.y] = 1;
            if(map_return_type(game, next) == road){
                int flag  = 0;
                for(int j = 0; j < ROOM_MAX_PLAYERS; j++){
                    if(j == playerid || game->player[j].state == not_exist || game->player[j].state == dead) continue;
                    if(next.x == game->player[j].pos.x && next.y == game->player[j].pos.y) flag = 1;
                }
                if(flag == 0){
                    *moveto = next;
                    return 1;
                }
                queue[last++] = next; 
            } 
        }
    }
    return -1;
}

