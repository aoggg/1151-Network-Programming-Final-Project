/*
 * map.c：地圖資料與查詢
 * 整體實作順序：第 7 階段。
 * 實作本模組的行為。
 * 模組內實作順序：
 * 1. 載入 maps/arena.txt；先確定地圖格式再實作讀取。
 * 2. 驗證地圖尺寸、格子種類與出生點。
 * 3. 查詢邊界、空地、不可破壞牆與可破壞牆。
 * 4. 提供移動與爆炸所需查詢，修改可破壞牆並回報地圖變化。
 * 5. Server 保有權威地圖狀態；每局可從初始地圖重設。
 */
#include "map.h"

int map_init(Game *game, int map_id){
    game->map_length = mapLength;


    char path[512];
    FILE *fp;

    game->map_length = mapLength;
    snprintf(path, sizeof(path), "%s/map%d.txt", MAP_DIR, map_id);
    fp = fopen(path, "r");
    if (fp == NULL)
        return Game_ERROR_MAP;
        
    for(int y = 0; y < mapLength; y++){
        for(int x = 0; x < mapLength; x++){
            char c;
            fscanf(fp, "%c", &c);
            if(c == '0') game->map[x][y] = road;
            else if (c == '1') game->map[x][y] = wall;
            else if (c == '2') game->map[x][y] = weakwall;
            else if (c == '\n') continue;
            else game->map[x][y] = road;
        }
        char c;
        fscanf(fp, "%c", &c);//換行
    }
    fclose(fp);

    return Game_SUCCESS;
}

TileType map_return_type(Game *game, XY pos){
    return game->map[pos.x][pos.y];
}

int map_wall_destory(Game *game, XY pos){
    if(game->map[pos.x][pos.y] == weakwall){
        game->map[pos.x][pos.y] = road;
        return 1;
    }
    else return 0;
}

int player_in_explode(Game *game, XY pos){
    for(int i = 0; i < ROOM_MAX_PLAYERS; i++){
        if(game->player[i].pos.x ==  pos.x && game->player[i].pos.y ==  pos.y){
            if(game->player[i].state != dead  && game->player[i].state != not_exist){
                return i;
            }
        }
    }
    return -1;
}

int vaild_move(Game *game, XY pos, direction dir, int is_invisible){
    switch (dir) {
    case up:    pos.y--; break;
    case down:  pos.y++; break;
    case left:  pos.x--; break;
    case right: pos.x++; break;
    default: return 0;
    }
    if(pos.x < 0 || pos.y < 0 || pos.x >= mapLength || pos.y >= mapLength) return 0;
    if(is_invisible) return (game->map[pos.x][pos.y] == road || game->map[pos.x][pos.y] == bomb);
    else return game->map[pos.x][pos.y] == road;
}