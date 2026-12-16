#ifndef COMMON_H
#define COMMON_H

#include <stddef.h>
#include <time.h>

// room 
#define Max_room 100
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
#define skilltype_cnt 4

// // lasting time :  8 / X /  X / 10
// // cd           : 15 / X / 20 / 25
// extern const int skill_cd[skilltype_cnt] = {15, 0, 20, 25};
// extern const int skill_lasting[skilltype_cnt] = {8, 0, 0, 10};
typedef enum {
    invisible,
    extra_life, 
    teleport,
    change_direction, 
    non = -1 //for not exist player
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
    struct timespec skill_lasting_timeout, dizzy_timeout, skill_cd_timeout;
    int bomb_used, id, skill_using, skill_usable, is_invisible, is_random_direction, random_direction[4];
    direction look;
    PlayerState state;
    SkillType skill_type;
}GamePlayer;



#define mapLength 20

#endif 