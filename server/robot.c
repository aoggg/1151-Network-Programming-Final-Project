#include "robot.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ROBOT_BLAST_RADIUS 2
#define ROBOT_BOMB_FUSE_MS 5000
#define ROBOT_STEP_MS 300
#define ROBOT_MARGIN_MS 150
#define ROBOT_SAFE INT_MAX

static const int DX[4] = {0, 0, -1, 1};
static const int DY[4] = {-1, 1, 0, 0};

typedef struct {
    XY pos;
    int ms;
} RobotBomb;

static int in_map(int x, int y)
{
    return x >= 0 && x < mapLength && y >= 0 && y < mapLength;
}

static int alive(const GamePlayer *p)
{
    return p->state != not_exist && p->state != dead;
}

static int occupied(const Game *game, int x, int y, int self)
{
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
        if (i == self || !alive(&game->player[i]))
            continue;
        if (game->player[i].pos.x == x && game->player[i].pos.y == y)
            return 1;
    }
    return 0;
}

static int walkable(const Game *game, int x, int y, int self)
{
    return in_map(x, y) && game->map[x][y] == road && !occupied(game, x, y, self);
}

static void mark_blast(const Game *game, int bx, int by, int ms,
                       int blast[mapLength][mapLength])
{
    if (ms < blast[bx][by])
        blast[bx][by] = ms;
    for (int d = 0; d < 4; d++) {
        for (int j = 1; j <= ROBOT_BLAST_RADIUS; j++) {
            int x = bx + DX[d] * j;
            int y = by + DY[d] * j;
            if (!in_map(x, y) || game->map[x][y] == wall)
                break;
            if (ms < blast[x][y])
                blast[x][y] = ms;
            if (game->map[x][y] == weakwall)
                break;
        }
    }
}

static int remaining_ms(const struct timespec *deadline, const struct timespec *now)
{
    long long ms = (long long)(deadline->tv_sec - now->tv_sec) * 1000 +
                   (deadline->tv_nsec - now->tv_nsec) / 1000000;
    if (ms < 0)
        return 0;
    if (ms > ROBOT_BOMB_FUSE_MS)
        return ROBOT_BOMB_FUSE_MS;
    return (int)ms;
}

static void build_blast(const Game *game, const XY *extra,
                        int blast[mapLength][mapLength])
{
    RobotBomb bombs[maxbomb + 1];
    int n = 0;
    struct timespec now;

    clock_gettime(CLOCK_MONOTONIC, &now);
    for (int i = 0; i < maxbomb; i++) {
        if (!game->bomb[i].used)
            continue;
        bombs[n].pos = game->bomb[i].pos;
        bombs[n].ms = remaining_ms(&game->bomb[i].timeout, &now);
        n++;
    }
    if (extra != NULL) {
        bombs[n].pos = *extra;
        bombs[n].ms = ROBOT_BOMB_FUSE_MS;
        n++;
    }

    int changed = 1;
    while (changed) {
        changed = 0;
        for (int x = 0; x < mapLength; x++)
            for (int y = 0; y < mapLength; y++)
                blast[x][y] = ROBOT_SAFE;
        for (int i = 0; i < n; i++)
            mark_blast(game, bombs[i].pos.x, bombs[i].pos.y, bombs[i].ms, blast);
        for (int i = 0; i < n; i++) {
            int t = blast[bombs[i].pos.x][bombs[i].pos.y];
            if (t < bombs[i].ms) {
                bombs[i].ms = t;
                changed = 1;
            }
        }
    }
}

static int tile_ok_at_step(int blast_ms, int step)
{
    int arrive = step * ROBOT_STEP_MS;
    int leave = (step + 1) * ROBOT_STEP_MS;

    if (blast_ms == ROBOT_SAFE)
        return 1;
    return blast_ms < arrive - ROBOT_MARGIN_MS || blast_ms > leave + ROBOT_MARGIN_MS;
}

static int escape_dir(const Game *game, int self,
                      int blast[mapLength][mapLength])
{
    int first[mapLength][mapLength];
    int step[mapLength][mapLength];
    int seen[mapLength][mapLength];
    XY queue[mapLength * mapLength];
    int head = 0, tail = 0;
    XY me = game->player[self].pos;

    memset(seen, 0, sizeof(seen));
    seen[me.x][me.y] = 1;
    step[me.x][me.y] = 0;
    queue[tail++] = me;

    while (head < tail) {
        XY cur = queue[head++];
        int is_start = (cur.x == me.x && cur.y == me.y);

        if (!is_start && blast[cur.x][cur.y] == ROBOT_SAFE)
            return first[cur.x][cur.y];

        for (int d = 0; d < 4; d++) {
            int x = cur.x + DX[d];
            int y = cur.y + DY[d];
            int k = step[cur.x][cur.y] + 1;
            if (!in_map(x, y) || seen[x][y] || !walkable(game, x, y, self))
                continue;
            if (!tile_ok_at_step(blast[x][y], k))
                continue;
            seen[x][y] = 1;
            step[x][y] = k;
            first[x][y] = is_start ? d : first[cur.x][cur.y];
            queue[tail].x = x;
            queue[tail].y = y;
            tail++;
        }
    }
    return -1;
}

static int want_bomb_at(const Game *game, int self, int px, int py)
{
    int reach[mapLength][mapLength];

    for (int d = 0; d < 4; d++) {
        int x = px + DX[d];
        int y = py + DY[d];
        if (in_map(x, y) && game->map[x][y] == weakwall)
            return 1;
    }

    for (int x = 0; x < mapLength; x++)
        for (int y = 0; y < mapLength; y++)
            reach[x][y] = ROBOT_SAFE;
    mark_blast(game, px, py, 0, reach);
    for (int i = 0; i < ROOM_MAX_PLAYERS; i++) {
        if (i == self || !alive(&game->player[i]))
            continue;
        if (reach[game->player[i].pos.x][game->player[i].pos.y] != ROBOT_SAFE)
            return 1;
    }
    return 0;
}

static int seek_dir(const Game *game, int self,
                    int blast[mapLength][mapLength])
{
    int first[mapLength][mapLength];
    int seen[mapLength][mapLength];
    XY queue[mapLength * mapLength];
    int head = 0, tail = 0;
    XY me = game->player[self].pos;

    memset(seen, 0, sizeof(seen));
    seen[me.x][me.y] = 1;
    queue[tail++] = me;

    while (head < tail) {
        XY cur = queue[head++];
        int is_start = (cur.x == me.x && cur.y == me.y);

        if (!is_start && want_bomb_at(game, self, cur.x, cur.y))
            return first[cur.x][cur.y];

        for (int d = 0; d < 4; d++) {
            int x = cur.x + DX[d];
            int y = cur.y + DY[d];
            if (!in_map(x, y) || seen[x][y] || blast[x][y] != ROBOT_SAFE ||
                !walkable(game, x, y, self))
                continue;
            seen[x][y] = 1;
            first[x][y] = is_start ? d : first[cur.x][cur.y];
            queue[tail].x = x;
            queue[tail].y = y;
            tail++;
        }
    }
    return -1;
}

int robot_decide(const Game *game, int self, int *dir)
{
    int blast[mapLength][mapLength];
    const GamePlayer *me;
    int d;

    if (game == NULL || dir == NULL || self < 0 || self >= ROOM_MAX_PLAYERS)
        return ROBOT_IDLE;
    me = &game->player[self];
    if (me->state != normal)
        return ROBOT_IDLE;

    build_blast(game, NULL, blast);

    if (blast[me->pos.x][me->pos.y] != ROBOT_SAFE) {
        d = escape_dir(game, self, blast);
        if (d < 0)
            return ROBOT_IDLE;
        *dir = d;
        return ROBOT_MOVE;
    }

    if (me->bomb_used < maxbomb4player &&
        want_bomb_at(game, self, me->pos.x, me->pos.y)) {
        int after[mapLength][mapLength];
        build_blast(game, &me->pos, after);
        if (escape_dir(game, self, after) >= 0)
            return ROBOT_PUT_BOMB;
    }

    d = seek_dir(game, self, blast);
    if (d >= 0) {
        *dir = d;
        return ROBOT_MOVE;
    }

    int options[4], n = 0;
    for (d = 0; d < 4; d++) {
        int x = me->pos.x + DX[d];
        int y = me->pos.y + DY[d];
        if (walkable(game, x, y, self) && blast[x][y] == ROBOT_SAFE)
            options[n++] = d;
    }
    if (n == 0)
        return ROBOT_IDLE;
    *dir = options[rand() % n];
    return ROBOT_MOVE;
}
