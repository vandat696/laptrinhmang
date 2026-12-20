#ifndef LOBBY_H
#define LOBBY_H

#include <stddef.h>
#include <stdint.h>

#define LOBBY_MAX_PLAYERS 128
#define LOBBY_MAX_INVITES 128
#define LOBBY_NAME_SIZE 32

typedef struct {
    int id; /* ID phien phai doi khi dang nhap lai */
    char name[LOBBY_NAME_SIZE];
    int rank; /* vi tri >=1 do account.c cung cap, khong phai diem */
    int online, authenticated, in_game;
} LobbyPlayer;

typedef struct {
    uint64_t id, expires_at, duration_ms;
    int from, to, active;
} LobbyInvite;

typedef struct {
    LobbyInvite invites[LOBBY_MAX_INVITES];
    uint64_t next_id;
} Lobby;

typedef enum {
    LOBBY_OK,
    LOBBY_INVALID,
    LOBBY_UNAVAILABLE,
    LOBBY_RANK_GAP,
    LOBBY_DUPLICATE,
    LOBBY_FULL,
    LOBBY_NOT_FOUND,
    LOBBY_FORBIDDEN,
    LOBBY_EXPIRED,
    LOBBY_CREATE_FAILED
} LobbyResult;

/* Callback game.c: kiem tra lai hai phien, tao mot tran va danh dau
 * ca hai in_game truoc khi tra 1. Tra 0 khong thay doi trang thai.
 * API lobby + callback phai cung event loop hoac cung mutex. */
typedef int (*LobbyCreateGame)(void *context, int white_id, int black_id);
void lobbyInit(Lobby *lobby);
int lobbyReady(const LobbyPlayer *player);
size_t lobbyList(const LobbyPlayer *players, size_t count, int self_id, LobbyPlayer *out,
                  size_t capacity);
void lobbyExpire(Lobby *lobby, uint64_t now);
void lobbyRemovePlayer(Lobby *lobby, int player_id);
LobbyResult lobbyChallenge(Lobby *lobby, const LobbyPlayer *players, size_t count, int from,
                            int to, uint64_t now, uint64_t ttl_ms, uint64_t *id);
/* Thoi luong di cung loi moi, ben nhan khong the doi khi tra loi. */
LobbyResult lobbyChallengeTimed(Lobby *lobby, const LobbyPlayer *players, size_t count, int from,
                                  int to, uint64_t now, uint64_t ttl_ms, uint64_t duration_ms,
                                  uint64_t *id);
const LobbyInvite *lobbyInvite(const Lobby *lobby, uint64_t invite_id);
LobbyResult lobbyCancel(Lobby *lobby, int actor, uint64_t invite_id, uint64_t now);
LobbyResult lobbyReply(Lobby *lobby, const LobbyPlayer *players, size_t count, int actor,
                        uint64_t invite_id, int accept, uint64_t now, LobbyCreateGame createGame,
                        void *context);

#endif
