/*
 * movement.c：移動、碰撞與暈眩
 * 整體實作順序：第 8 階段。
 * 實作本模組的行為。
 * 模組內實作順序：
 * 1. 先定義座標單位、移動速度與輸入頻率規則。
 * 2. 驗證玩家存活、暈眩狀態、地圖邊界、牆與炸彈阻擋。
 * 3. 更新合法位置；處理玩家相撞及暈眩期限。
 * 4. 定義同時移動、交換位置與出生重疊等邊界規則。
 * 5. 回報位置與狀態變化，不直接傳送網路訊息。
 */

#include "movement.h"

static int pos_equal(XY a, XY b){
    if(a.x == b.x) 
        if(a.y == b.y)
            return 1;
    return 0;
}

int move(Game *game, direction dir, MoveResult *res){
    res->direction_pos = game->player[res->mover_id].pos;
    res->affect_num = 0;
    if(vaild_move(game, res->direction_pos, dir, game->player[res->mover_id].is_invisible) == 0){
        return Game_ERROR_INVAILD_MOVE;
    }
    
    if(dir == up){
        res->direction_pos.y -= 1;
    }
    else if(dir == down){
        res->direction_pos.y += 1;
    }
    else if(dir == left){
        res->direction_pos.x -= 1;
    }
    else if(dir == right){
        res->direction_pos.x += 1;
    }

    game->player[res->mover_id].look = dir;
    res->temp_pos = res->direction_pos;

    while(hit_test(game, res, res->temp_pos) == 1){
        if(res->affect_num == 0){
            res->mover_pos = game->player[res->mover_id].pos;
            res->mover_state = dizzy;
        }

        XY affect_pos = game->player[res->other_id[res->affect_num]].pos;


        if(vaild_move(game, affect_pos, dir, game->player[res->other_id[res->affect_num]].is_invisible)){
            if(dir == up) affect_pos.y -= 1;
            else if(dir == down) affect_pos.y += 1;
            else if(dir == left) affect_pos.x -= 1;
            else if(dir == right) affect_pos.x += 1;
            res->other_pos[res->affect_num] = affect_pos;
        }
        else{
            for(int i = 0; i <= res->affect_num; i++)
                res->other_pos[i] = game->player[res->other_id[i]].pos;
        }
        
        res->temp_pos = res->other_pos[res->affect_num];
        res->affect_num += 1;
    }
    if(res->affect_num > 0) {
        game->player[res->mover_id].state = dizzy;
        clock_gettime(CLOCK_MONOTONIC, &(game->player[res->mover_id].dizzy_timeout));   
        game->player[res->mover_id].dizzy_timeout.tv_sec += 1;  
        game->player[res->mover_id].pos = res->mover_pos;
        for(int i = 0; i < res->affect_num; i++){
            if(game->player[res->other_id[i]].state != dizzy){ 
                clock_gettime(CLOCK_MONOTONIC, &(game->player[res->other_id[i]].dizzy_timeout));          
                game->player[res->other_id[i]].state = dizzy;
                game->player[res->other_id[i]].dizzy_timeout.tv_sec += 1;
            }
            game->player[res->other_id[i]].pos = res->other_pos[i];
        }
        return Game_ERROR_HIT;
    }

    game->player[res->mover_id].pos = res->direction_pos;
    res->mover_pos = res->direction_pos;
    res->mover_state = game->player[res->mover_id].state;

    return Game_SUCCESS;
}

int hit_test(Game *game, MoveResult *res, XY newpos){
    if(res->affect_num == 0 && game->player[res->mover_id].is_invisible) return 0;
    int id = res->affect_num == 0 ? res->mover_id : res->other_id[res->affect_num - 1];
    for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(i == id || game->player[i].state == not_exist || game->player[i].state == dead || game->player[i].is_invisible == 1) continue;
        if(pos_equal(newpos, game->player[i].pos)){
            res->collided = 1;
            res->other_id[res->affect_num] = i;
            return 1;
        }
    }
    res->collided = 0;
    return 0;
}

int teleport_move(Game *game, int player_id){
    if(game->player[player_id].skill_type != teleport) return 0;
    if(game->portal_on_field == 0) return 0;
    if(map_return_type(game, game->portal_pos) == road){
        for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
            if(game->player[i].state == not_exist || game->player[i].state == dead || i == player_id) continue;
            if(game->player[i].id >= 0){
                if(pos_equal(game->player[i].pos, game->portal_pos)) return 0;
            }
        }
        game->player[player_id].pos.x = game->portal_pos.x;
        game->player[player_id].pos.y = game->portal_pos.y;

        return 1;
    }
    return 0;
}
