#ifndef LOBBY_LAB_H
#define LOBBY_LAB_H
#include "../server/server.h"

#define ROOM_SIZE 16

typedef struct {
    ChessGame game;
    uint64_t duration, remaining[2], updated;
    int readers, before[2], after[2];
    char log[GAME_LOG_SIZE];
} RoomMatch;

typedef struct {
    char key[33];
    LobbyPlayer *player;
    RoomMatch *match;
    uint64_t seen;
    int score;

    struct {
        uint64_t id;
        int peer;
        const char *code;
    } events[LOBBY_MAX_INVITES];

    size_t event_count;
} RoomSession;

RoomSession *room_player(int id);
RoomSession *room_session(const char *key, int join, uint64_t now);
void room_leave(RoomSession *session, uint64_t now);
LobbyResult room_action(RoomSession *session, const char *action, uint64_t id, uint64_t duration,
                        uint64_t now);
size_t room_list(RoomSession *session, LobbyPlayer *ready, LobbyInvite *invites, size_t *count,
                 uint64_t now);
const char *room_move(RoomSession *session, const char *action, const char *move, uint64_t now);
#endif
