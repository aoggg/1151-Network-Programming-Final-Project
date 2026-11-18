#ifndef COMMON_H
#define COMMON_H

// protocol
typedef enum {
    ROOM_SUCCESS = 1,
    ROOM_ALL_READY = 2,
    ROOM_ALL_SELECT = 3,
    ROOM_ERROR_NOT_FOUND = -1,
    ROOM_ERROR_INVALID_STATE = -2,
    ROOM_ERROR_INVALID_ID = -3,
    ROOM_ERROR_ALREADY_LOCKED = -4,
    ROOM_ERROR_INVALID_CHARACTER = -5,
    ROOM_ERROR_CHARACTER_TAKEN = -6,
    ROOM_ERROR_CLOCK = -7,
    ROOM_ERROR_NOT_MEMBER = -8,
    ROOM_ERROR_FULL = -9,
    ROOM_ERROR_ALREADY_MEMBER = -10,
    ROOM_ERROR_NO_SLOT = -11,
    ROOM_ERROR_INVALID_ARGUMENT = -12,
    ROOM_ERROR_ALLOCATION = -13,
    ROOM_ERROR_ALREADY_READY = -14
} RoomResult;

typedef enum {
    ROOM_TIMEOUT_PENDING = 0,
    ROOM_TIMEOUT_EXPIRED = 1
} RoomTimeoutResult;

typedef enum {
    Game_SUCCESS = 1,
    Game_SUCCESS_NO_MORE_BOMB = -5,
    Game_ERROR = -1,
    Game_ERROR_NO_PLAYER = -2,
    Game_ERROR_MAP_CREATE_ERROR = -3,
    Game_ERROR_INVAILD_PLAYER = -4,
    Game_ERROR_INVAILD_STATE = -6,
    Game_ERROR_INVAILD_MOVE = -7,
} GameResult;


// network setting
#define MaxClinet 4
#define BufferSize 1000
typedef struct
{
    char recv_buffer[BufferSize];
    size_t recvlen;
}ClientMessage;


// in game parameter
typedef enum{
    Select_Charater = 1,
    Game_start = 2,
    Game_end = 3,
    Wait_for_join = 0
}State;//ROOM State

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
}BombState;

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
    int powerful;
    BombState state;
}Bomb;

#define mapLength 20

#endif