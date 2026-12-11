/*
 * game.c：單局遊戲協調
 * 整體實作順序：第 6 階段。
 * 實作本模組的行為。
 * 模組內實作順序：
 * 1. 初始化本局玩家、出生點、地圖、炸彈與技能狀態。
 * 2. 依玩家身分驗證並分派操作，統一呼叫 movement、bomb、skill。
 * 3. 依時間更新本局狀態，統一套用傷害、死亡與狀態效果。
 * 4. 判斷剩一人生還的勝利與零人生還的平手，回報 room。
 * 5. 清理並重設本局資料；不重建既有網路連線，不直接操作 socket。
 */

#include "game.h"

static int timespec_reached(const struct timespec *now,
                            const struct timespec *deadline)
{
    if(now->tv_sec != deadline->tv_sec)
        return now->tv_sec > deadline->tv_sec;
    return now->tv_nsec >= deadline->tv_nsec;
}


int game_init(Game *game, int player_cnt, int *playerid){
    if(player_cnt <= 0)
        return Game_ERROR_NO_PLAYER;

    map_init(game, 0);
    game->player_cnt = player_cnt;
    for(int i = 0; i < 4; i++){
        game->player[i].state = not_exist;
        game->rank[i] = 0;
    }
    for(int i = 0; i < 4; i++){
        if(playerid[i] < 0){
            continue;
        }
        game->player[playerid[i]].bomb_used = 0;
        game->player[playerid[i]].id = i;
        game->player[playerid[i]].look = down;
        game->player[playerid[i]].state = normal;
        game->player[playerid[i]].pos.x = (game->map_length - 1) * (i % 2);
        game->player[playerid[i]].pos.y = (game->map_length - 1) * (i / 2);  
   }

   for(int i = 0; i < maxbomb; i++) game->bomb[i].used = 0;
   
   return Game_SUCCESS;
}


int game_player_move(Game *game, direction dir, int player_id, MoveResult *res){
    if(player_id >= 4 || player_id < 0 || game->player[player_id].state == not_exist)
        return Game_ERROR_INVAILD_PLAYER;
    
    if(game->player[player_id].state == dead || game->player[player_id].state == dizzy)
        return Game_ERROR_INVAILD_STATE;

    int result = move(game, dir, res) ;
    if(result < 0) return result;

    return Game_SUCCESS;
}


int game_bomb_put(Game *game, int player_id, MoveResult *res){
    if(player_id >= 4 || player_id < 0 || game->player[player_id].state == not_exist)
        return Game_ERROR_INVAILD_PLAYER;
    
    if(game->player[player_id].state == dead || game->player[player_id].state == dizzy)
        return Game_ERROR_INVAILD_STATE;

    if(game->player[player_id].bomb_used == maxbomb4player)
        return Game_ERROR_NO_MORE_BOMB;

    return bomb_put(game, player_id, res);
}

int game_skill_use(Game *game, int player_id){
    if(player_id >= 4 || player_id < 0 || game->player[player_id].state == not_exist)
        return Game_ERROR_INVAILD_PLAYER;
    
    if(game->player[player_id].state == dead || game->player[player_id].state == dizzy)
        return Game_ERROR_INVAILD_STATE;
    
    //use skill

    return Game_SUCCESS;
}

int game_timeout(Game *game, GameTimeoutResult *res, struct timespec *now){
    for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(game->player[i].state == dizzy){
            if(timespec_reached(now, &(game->player[i].dizzy_timeout))){
                res->is_dizzy_recover = 1;
                res->dizzy_recover_arr[i] = 1;
                game->player[i].state = normal;
            }
        }
    }
    int i, dead_now[4] = {0};
    for(i = 0; i < maxbomb; i++){
        if(game->bomb[i].used){
            if(timespec_reached(now, &(game->bomb[i].timeout))){
                int ret = bomb_explode(game, i, &(res->bomb_explode_res[i]));
                if(ret < 0) return ret;

                if(res->bomb_explode_res[i].is_player_dead){
                    for(int j = 0; j < ROOM_MAX_PLAYERS; j++){
                        if(res->bomb_explode_res[i].player_dead[j]){
                            game->player[j].state = dead;
                            for(int k = 0; k < ROOM_MAX_PLAYERS; k++){
                                if(game->player[k].state == dead && dead_now[k] == 0) game->rank[k]++;
                            }
                            dead_now[j] = 1;
                        }
                    }
                }
                res->bomb_explode_arr[i] = 1;
                res->bomb_explode_num++;
                if(ret == Game_SUCCESS_OTHER_BOMB_EXPLODE) i = -1;
            }
        }
    }
    int player_cnt = ROOM_MAX_PLAYERS;
    for(int k = 0; k < ROOM_MAX_PLAYERS; k++){
        if(game->player[k].state == dead || game->player[k].state ==  not_exist)
            player_cnt--;
        else res->alive_id = k;
        
    }
    if(player_cnt == 0) res->player_all_dead = 1;
    else if(player_cnt == 1) res->player_win = 1;
    
    
    return Game_SUCCESS;
}

int game_get_position(Game *game, int player_id, int *posx, int *posy){
    if(player_id >= 4 || player_id < 0 || game->player[player_id].state == not_exist)
    return Game_ERROR_INVAILD_PLAYER;
    
    *posx = game->player[player_id].pos.x;
    *posy = game->player[player_id].pos.y;

    return Game_SUCCESS;
}

int game_end(Game *game, int *rank){

    int player_cnt = ROOM_MAX_PLAYERS;
    for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(game->player[i].state == dead || game->player[i].state == not_exist) player_cnt--;
    }
    if(player_cnt == 1){
        for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
            if(game->player[i].state != not_exist) game->rank[i]++;
        }
    }
    memcpy(rank, game->rank, sizeof(int) * ROOM_MAX_PLAYERS);
    return (player_cnt <= 1);
}

void game_disconnect(Game *game, int player_id){
    if(player_id >= 4 || player_id < 0) return;
    
    // if(game->player[player_id].state == dead){
    //     for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
    //         if(game->player[i].state != not_exist && game->player[i].state == dead ) game->rank[i]--;
    //     }
    // }
    game->player[player_id].state = not_exist;
    game->rank[player_id] = 0;
    return;
}

