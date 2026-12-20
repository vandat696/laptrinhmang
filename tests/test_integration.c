/* Regression cases with injected monotonic times. Run from build with logs/. */
#include "lobby_lab.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void testExpiry(void)
{
    RoomSession *a = roomSession("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 1, 10);
    RoomSession *b = roomSession("bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", 1, 10);
    RoomSession *c = roomSession("cccccccccccccccccccccccccccccccc", 1, 10);
    LobbyPlayer players[ROOM_SIZE];
    LobbyInvite invites[LOBBY_MAX_INVITES];
    size_t n;
    assert(a && b && c);
    assert(roomAction(a, "send", b->player->id, 1200000, 10) == LOBBY_OK);
    roomList(b, players, invites, &n, 60009);
    assert(n == 1);
    uint64_t old = invites[0].id;
    assert(roomAction(c, "send", b->player->id, 1200000, 60010) == LOBBY_OK);
    roomList(b, players, invites, &n, 60010);
    assert(n == 1 && invites[0].id != old && invites[0].from == c->player->id);
    assert(a->event_count == 1 && b->event_count == 1);
    assert(b->events[0].id == old && !strcmp(b->events[0].code, "EXPIRED"));
    assert(roomAction(b, "accept", invites[0].id, 0, 120010) == LOBBY_EXPIRED);
    assert(b->event_count == 2 && b->events[1].id == invites[0].id);
    assert(!b->match && !c->match);
}

static void testIdleSession(void)
{
    const char *white_key = "dddddddddddddddddddddddddddddddd";
    const char *black_key = "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee";
    const uint64_t start = 200000;
    RoomSession *white = roomSession(white_key, 1, start);
    RoomSession *black = roomSession(black_key, 1, start);
    LobbyPlayer players[ROOM_SIZE];
    LobbyInvite invites[LOBBY_MAX_INVITES];
    size_t count;
    assert(white && black);
    assert(roomAction(white, "send", black->player->id, 1200000, start) == LOBBY_OK);
    roomList(black, players, invites, &count, start);
    assert(count == 1);
    assert(roomAction(black, "accept", invites[0].id, 0, start) == LOBBY_OK);

    // Black keeps polling while White is offline.
    assert(roomSession(black_key, 0, start + 119999) == black);
    assert(gameIsActive(&black->match->game));
    assert(roomSession(white_key, 0, start + 120000) == NULL);
    assert(black->match->game.winner == GAME_WIN_BLACK);
    assert(black->match->after[0] == 39 && black->match->after[1] == 45);
    assert(roomSession(black_key, 0, start + 120001)->score == 45);
    roomLeave(black, start + 120001);
}

/* Millisecond start times must survive when both games begin in the same second. */
static void testMatchTimes(void)
{
    RoomSession *a = roomSession("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 1, 400000);
    RoomSession *b = roomSession("bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", 1, 400000);
    LobbyPlayer players[ROOM_SIZE];
    LobbyInvite invites[LOBBY_MAX_INVITES];
    uint64_t first = 0;
    assert(a && b);
    for (int i = 0; i < 2; ++i) {
        const uint64_t start = 400000 + i * 137;
        const uint64_t end = start + (i ? 1 : 120);
        size_t count;
        assert(roomAction(a, "send", b->player->id, 300000, start) == LOBBY_OK);
        roomList(b, players, invites, &count, start);
        assert(count == 1);
        assert(roomAction(b, "accept", invites[0].id, 0, start) == LOBBY_OK);
        const ChessGame *game = &a->match->game;
        if (!i)
            first = game->start_epoch_ms;
        else
            assert(game->start_epoch_ms == first + 137);
        uint64_t id = game->id;
        assert(!*roomMove(b, "resign", NULL, end));
        assert(roomAction(a, "back", id, 0, end) == LOBBY_OK);
        assert(roomAction(b, "back", id, 0, end) == LOBBY_OK);
    }
}

static int attempts[3];

static int delivery(void *ctx, int id, const ChessGame *game, const char *log, size_t size)
{
    (void)ctx;
    assert(game->state == GAME_FINISHED && strlen(log) == size);
    ++attempts[id];
    return id == 1 || attempts[id] > 1;
}

static void testLongGame(void)
{
    static ChessGame g;
    static MatchLog log;
    gameInit(&g);
    assert(!gameIsActive(&g));
    assert(gameCreate(&g, 9001, 0, 1, 2, "A", "B", "local", "local"));
    /* Inject the history prefix at the storage boundary. */
    for (size_t i = 0; i < 512; ++i)
        strcpy(g.san[i], "Nf3");
    g.move_count = 512;
    assert(gameMove(&g, 1, "e2e4", 1, NULL, NULL, NULL, NULL));
    assert(g.move_count == 513 && !strcmp(g.moves[512], "e2e4"));
    for (size_t i = g.move_count; i < GAME_MAX_MOVES; ++i)
        strcpy(g.san[i], "a8=Q");
    g.move_count = GAME_MAX_MOVES;
    ChessPosition before = g.position;
    assert(!gameMove(&g, 2, "e7e5", 2, NULL, NULL, NULL, NULL));
    assert(!memcmp(&before, &g.position, sizeof(before)));
    assert(gameResign(&g, 1, 3, NULL, NULL, delivery, NULL));
    assert(!g.score_applied && g.white_result_ready && !g.black_result_ready);
    assert(gamePrepareResults(&g, ".", delivery, NULL));
    assert(gamePrepareResults(&g, ".", delivery, NULL));
    assert(attempts[1] == 1 && attempts[2] == 2);
    logBegin(&log, &g);
    logFinish(&log, &g);
    assert(strstr(log.text, "257. e4 a8=Q\n") && strstr(log.text, "9525. a8=Q a8=Q\nRESULT "));
    assert(strstr(log.text, "REASON RESIGNED\n"));
    assert(!logWrite(&log, "missing-directory/absent"));
}

int main(void)
{
    testExpiry();
    testIdleSession();
    testMatchTimes();
    testLongGame();
    puts("PASS integration: expiry, millisecond ordering, long history, log failures and selective retry");
    return 0;
}
