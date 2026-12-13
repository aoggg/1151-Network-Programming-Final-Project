/*
 * bomb.c：炸彈與爆炸
 * 整體實作順序：第 9 階段。
 * 實作本模組的行為。
 * 模組內實作順序：
 * 1. 驗證放置位置、玩家狀態與可用炸彈數量。
 * 2. 放置後扣除數量，記錄擁有者與爆炸截止時間。
 * 3. 時間到時計算爆炸範圍、牆壁阻擋與可破壞牆影響。
 * 4. 回報受影響玩家，由 game 統一處理死亡；回收炸彈數量。
 * 5. 定義是否連鎖引爆、爆炸持續時間與擁有者離線後的處理。
 */


#include "bomb.h"

static XY pos_addition(XY position, int x, int y){
    position.x += x;
    position.y += y;

    return position;
}

int bomb_put(Game *game, int player_id, MoveResult *res){
    if(game->player[player_id].bomb_used >= maxbomb4player){
        return Game_ERROR_MAX_BOMB_FOR_PLAYER;
    }
    if(map_return_type(game, game->player[player_id].pos) == bomb){
        return Game_ERROR_BOMB_EXIST;
    }
    if(game->player[player_id].state != normal) return Game_ERROR_INVAILD_STATE;

    for(int i = 0; i < maxbomb; i++){
        if(!game->bomb[i].used){
            game->bomb[i].owner = player_id;
            game->bomb[i].pos = game->player[player_id].pos;
            game->bomb[i].used = 1;
            if(clock_gettime(CLOCK_MONOTONIC, &(game->bomb[i].timeout)) < 0)
                return Game_ERROR_CLOCK;
            game->bomb[i].timeout.tv_sec += 5;
            res->mover_pos = game->bomb[i].pos;
            res->mover_id = i;
            game->map[game->player[player_id].pos.x][game->player[player_id].pos.y] = bomb;
            game->player[player_id].bomb_used += 1;
            res->bomb_id = i;
            return Game_SUCCESS;
        }
    }

    return Game_ERROR_MAX_BOMB;
}

int bomb_explode(Game *game, int bomb_id, GameExplodeResult *res){
    if(game->bomb[bomb_id].used == 0) return Game_ERROR_INVAILD_BOMB;
    res->bomb_pos.x = game->bomb[bomb_id].pos.x;
    res->bomb_pos.y = game->bomb[bomb_id].pos.y;
    
    int explode_radius = 2;
    
    res->explode_area[game->bomb[bomb_id].pos.x][game->bomb[bomb_id].pos.y] = 1;

    int ret = player_in_explode(game, game->bomb[bomb_id].pos);
    if(ret != -1){
        res->player_dead[ret] = 1;
        res->is_player_dead = 1;
    }
    int other_bomb = 0;
    for(int i = 0; i < 4; i++){
        for(int j = 1; j <= explode_radius; j++){
            XY temp;
            temp.x = game->bomb[bomb_id].pos.x;
            temp.y = game->bomb[bomb_id].pos.y;
            if(i == 0) temp.x += j;
            else if(i == 1) temp.x -= j;
            else if(i == 2) temp.y += j;
            else if(i == 3) temp.y -= j;
            if(temp.x < 0 || temp.x >= mapLength || temp.y < 0 || temp.y >= mapLength)
                break;
            if(map_return_type(game, temp) == wall){
                break;
            }
            
            if(map_wall_destory(game, temp) == 1){
                res->explode_area[temp.x][temp.y] = 2;
                break;
            }
            else res->explode_area[temp.x][temp.y] = 1;
            if(map_return_type(game, temp) ==  bomb){
                other_bomb = 1;
                for(int k = 0; k < maxbomb; k++){
                    if(!game->bomb[k].used) continue;
                    if(game->bomb[k].pos.x == temp.x && game->bomb[k].pos.y == temp.y){
                        game->bomb[k].timeout.tv_nsec = 0;
                        game->bomb[k].timeout.tv_sec = 0;
                    }
                }
            }
            int ret = player_in_explode(game, temp);
            if(ret != -1){
                res->player_dead[ret] = 1;
                res->is_player_dead = 1;
            }
        }
    }
    game->map[game->bomb[bomb_id].pos.x][game->bomb[bomb_id].pos.y] = road;
    game->bomb[bomb_id].used = 0;
    game->player[game->bomb[bomb_id].owner].bomb_used -=1;
    if(!other_bomb) return Game_SUCCESS;
    else return Game_SUCCESS_OTHER_BOMB_EXPLODE;
}
