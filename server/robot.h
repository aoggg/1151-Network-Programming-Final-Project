#ifndef ROBOT_H
#define ROBOT_H

#include "game_types.h"

typedef enum {
    ROBOT_IDLE = 0,
    ROBOT_MOVE = 1,
    ROBOT_PUT_BOMB = 2
} RobotAction;

int robot_decide(const Game *game, int self, int *dir);

#endif
