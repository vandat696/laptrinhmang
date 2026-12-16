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
int main(void)
{
    test_expiry();
    puts("PASS integration: expiry before replacement and late accept");
    return 0;
}
