/* Regression cases with injected monotonic times. Run from build with logs/. */
#include "lobby_lab.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_expiry(void)
{
    RoomSession *a = room_session("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",1,10);
    RoomSession *b = room_session("bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",1,10);
    RoomSession *c = room_session("cccccccccccccccccccccccccccccccc",1,10);
    LobbyPlayer players[ROOM_SIZE];
    LobbyInvite invites[LOBBY_MAX_INVITES];
    size_t n;
    assert(a && b && c);
    assert(room_action(a,"send",b->player->id,1200000,10) == LOBBY_OK);
    room_list(b,players,invites,&n,60009);
    assert(n == 1);
    uint64_t old = invites[0].id;
    assert(room_action(c,"send",b->player->id,1200000,60010) == LOBBY_OK);
    room_list(b,players,invites,&n,60010);
    assert(n == 1 && invites[0].id != old && invites[0].from == c->player->id);
    assert(a->event_count == 1 && b->event_count == 1);
    assert(b->events[0].id == old && !strcmp(b->events[0].code,"EXPIRED"));
    assert(room_action(b,"accept",invites[0].id,0,120010) == LOBBY_EXPIRED);
    assert(b->event_count == 2 && b->events[1].id == invites[0].id);
    assert(!b->match && !c->match);
}
static int attempts[3];
static int delivery(void *ctx, int id, const ChessGame *game, const char *log, size_t size)
{
    (void)ctx;
    assert(game->state == GAME_FINISHED && strlen(log) == size);
    ++attempts[id];
    return id == 1 || attempts[id] > 1;
}

static void test_long_game(void)
{
    static ChessGame g;
    static MatchLog log;
    game_init(&g);
    assert(!game_is_active(&g));
    assert(game_create(&g,9001,0,1,2,"A","B","local","local"));
    /* Inject the history prefix at the storage boundary. */
    for (size_t i=0; i<512; ++i) strcpy(g.moves[i],"g1f3");
    g.move_count = 512;
    assert(game_move(&g,1,"e2e4",1,NULL,NULL,NULL,NULL));
    assert(g.move_count == 513 && !strcmp(g.moves[512],"e2e4"));
    for (size_t i=g.move_count; i<GAME_MAX_MOVES; ++i) strcpy(g.moves[i],"a7a8q");
    g.move_count = GAME_MAX_MOVES;
    ChessPosition before = g.position;
    assert(!game_move(&g,2,"e7e5",2,NULL,NULL,NULL,NULL));
    assert(!memcmp(&before,&g.position,sizeof(before)));
    assert(game_resign(&g,1,3,NULL,NULL,delivery,NULL));
    assert(!g.score_applied && g.white_sent && !g.black_sent);
    assert(game_retry_delivery(&g,".",delivery,NULL));
    assert(game_retry_delivery(&g,".",delivery,NULL));
    assert(attempts[1] == 1 && attempts[2] == 2);
    log_begin(&log,&g);
    log_finish(&log,&g);
    assert(strstr(log.text,"513. e2e4\n") && strstr(log.text,"19050. a7a8q\nEND "));
    assert(strstr(log.text,"REASON RESIGNED\n"));
    assert(!log_write(&log,"missing-directory/absent"));
}

int main(void)
{
    test_expiry();
    test_long_game();
    puts("PASS integration: expiry, long history, log failures and selective retry");
    return 0;
}
