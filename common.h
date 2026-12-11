#ifndef COMMON_H
#define COMMON_H

#include <stddef.h>
#include <time.h>

// room 
#define Max_room 1
#define ROOM_MAX_PLAYERS 4
#define ROOM_CHARACTER_COUNT 4 // 總共多少角色可選

typedef enum{
    Select_Character = 1,
    Select_Character_Countdown = 2,
    Game_Start_Countdown = 3,
    Game_Start = 4,
    Game_End_Countdown = 5,
    Game_End = 6,
    Wait_For_Join = 0
}State;//ROOM State

// game 
#define maxbomb4player 15
#define maxbomb 60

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
    weakwall,
    bomb
}TileType;

typedef enum{
    dead,
    normal,
    dizzy, 
    not_exist
}PlayerState;

typedef struct xy{
    int x, y;
}XY;

typedef struct gameplayer{
    XY pos;
    struct timespec skill_timeout, dizzy_timeout;
    int bomb_used, id, skill_using;
    direction look;
    PlayerState state;
}GamePlayer;



#define mapLength 20

#endif 