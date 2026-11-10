/*
 * room 模組測試；實作順序：第 4 階段開始，隨對應功能逐步擴充。
 * 1. 加入、離開、ready 與階段合法性。
 * 2. 選角、鎖定、全員鎖定開始、倒數到期自動選角。
 * 3. 以可控制時間測試倒數，不使用真實 sleep。
 * 4. 結算、回大廳、再來一局及各階段離線。
 */

#include "room.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    int clients[4];
    int room_id = room_init(10);
    int count;

    assert(room_id == 0);
    count = room_get_clients(room_id, clients);
    assert(count == 1 && clients[0] == 10);

    assert(room_join(room_id, 11) == room_id);
    assert(room_join(room_id, 12) == room_id);
    count = room_get_clients(room_id, clients);
    assert(count == 3);
    assert(clients[0] == 10 && clients[1] == 11 && clients[2] == 12);

    assert(room_leave(room_id, 11) > 0);
    count = room_get_clients(room_id, clients);
    assert(count == 2 && clients[0] == 10 && clients[1] == 12);

    assert(room_leave(room_id, 10) > 0);
    count = room_get_clients(room_id, clients);
    assert(count == 1 && clients[0] == 12);

    assert(room_leave(room_id, 12) > 0);
    assert(room_get_clients(room_id, clients) < 0);
    assert(room_get_clients(-1, clients) < 0);
    assert(room_get_clients(0, NULL) < 0);

    puts("room tests passed");
    return 0;
}
