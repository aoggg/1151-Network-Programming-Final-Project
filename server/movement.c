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
    res->temp_pos = game->player[res->mover_id].pos;
    if(dir == up) res->temp_pos.y -= 1;
    else if(dir == down) res->temp_pos.y += 1;
    else if(dir == left) res->temp_pos.x -= 1;
    else if(dir == right) res->temp_pos.x += 1;
    if(vaild_move(game, res->temp_pos) == 0){
        return Game_ERROR_INVAILD_MOVE;
    }

    if(hit_test(game, res, res->temp_pos) == 1){
        res->mover_pos = game->player[res->mover_id].pos;
        res->mover_state = dizzy;

        XY affect_pos = game->player[res->other_id].pos;
        if(dir == up) affect_pos.y -= 1;
        else if(dir == down) affect_pos.y += 1;
        else if(dir == left) affect_pos.x -= 1;
        else if(dir == right) affect_pos.x += 1;
        if(vaild_move(game, affect_pos))
            res->other_pos = affect_pos;
        else res->other_pos = game->player[res->other_id].pos;

        game->player[res->mover_id].state = dizzy;
        game->player[res->other_id].state = dizzy;
        game->player[res->mover_id].pos = res->mover_pos;
        game->player[res->other_id].pos = res->other_pos;

        return Game_ERROR_HIT;
    }


    game->player[res->mover_id].look = dir;
    game->player[res->mover_id].pos = res->temp_pos;

    res->mover_pos = res->temp_pos;
    res->mover_state = game->player[res->mover_id].state;

    return Game_SUCCESS;
}

int hit_test(Game *game, MoveResult *res, XY newpos){
    for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(i == res->mover_id || game->player[i].state == not_exist) continue;
        if(pos_equal(newpos, game->player[i].pos)){
            res->collided = 1;
            res->other_id = i;
            res->other_state = dizzy;
            return 1;
        }
    }
    res->collided = 0;
    return 0;
}
