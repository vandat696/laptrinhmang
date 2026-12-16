#include "lobby_lab.h"

/* Temporary policy for /lobby only. The production account module
 * supplies ranks for all accounts, including players who are offline. */
void refreshAccounts(RoomSession sessions[], LobbyPlayer players[])
{
    for (int i = 0; i < ROOM_SIZE; ++i) {
        if (!players[i].online)
            continue;
        int rank = 1;
        for (int j = 0; j < ROOM_SIZE; ++j) {
            if (!players[j].online)
                continue;
            if (sessions[j].score > sessions[i].score ||
                (sessions[j].score == sessions[i].score && players[j].id < players[i].id))
                ++rank;
        }
        players[i].rank = rank;
    }
}

RoomSession *roomSession(const char *key, int join, uint64_t now)
{
    roomTick(now);
    RoomSession *session = roomFind(key, now);
    if (!session && join)
        session = roomOpen(key, NULL, "127.0.0.1", 42, now);
    return session;
}
