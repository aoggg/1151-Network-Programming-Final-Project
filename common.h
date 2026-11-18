#ifndef COMMON_H
#define COMMON_H

#include <stddef.h>
#include <time.h>

// room 
#define Max_room 1
#define ROOM_MAX_PLAYERS 4
#define ROOM_CHARACTER_COUNT 4 // 總共多少角色可選

typedef enum{
    Select_Charater = 1,
    Game_start = 2,
    Game_end = 3,
    Wait_for_join = 0
}State;//ROOM State

// game 
#define maxbomb4player 15

typedef enum {
    
    todo
} SkillType;

typedef enum{
    up,
    down,
    left,
    right
}direction ;

typedef enum{
    road,
    wall,
    weakwall
}TileType;

typedef enum{
    dead,
    normal, 
    skill_used,
    dizzy, 
    not_exist
}PlayerState;

typedef enum{
    used,
    unused
}BombState;//on field or not

typedef struct xy{
    int x, y;
}XY;

typedef struct gameplayer{
    XY pos;
    struct timespec skill_timeout;
    int bomb_used, id;
    direction look;
    PlayerState state;
}GamePlayer;

typedef struct bomb{
    XY pos;
    struct timespec timeout;
    int powerful;// for skill
    BombState state;
}Bomb;

#define mapLength 20

#endif