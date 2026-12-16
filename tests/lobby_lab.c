/* Local fixtures only. Each tab gets a different key, a server-assigned
 * player and a rank among online test sessions. Calls run on the lab's single event loop. */
#include "lobby_lab.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define INVITE_MS 60000
#define IDLE_MS 120000
static Lobby lobby;
static LobbyPlayer players[ROOM_SIZE];
static RoomSession sessions[ROOM_SIZE];
static RoomMatch games[ROOM_SIZE];
static int next_player = 1;
static uint64_t next_match;

RoomSession *room_player(int id)
{
    for (int i = 0; i < ROOM_SIZE; ++i)
        if (players[i].online && players[i].id == id) return &sessions[i];
    return NULL;
}

/* Temporary policy for /lobby only. The production account module
 * supplies ranks for all accounts, including players who are offline. */
static void rank_online(void)
{
    for (int i = 0; i < ROOM_SIZE; ++i) {
        if (!players[i].online) continue;
        int rank = 1;
        for (int j = 0; j < ROOM_SIZE; ++j) {
            if (!players[j].online) continue;
            if (sessions[j].score > sessions[i].score ||
                (sessions[j].score == sessions[i].score && players[j].id < players[i].id))
                ++rank;
        }
        players[i].rank = rank;
    }
}

static void score(void *ctx, int id, int delta)
{
    RoomSession *s = room_player(id);
    (void)ctx;
    if (s) {
        s->score += delta;
        rank_online();
    }
}

static int deliver(void *ctx, int id, const ChessGame *game, const char *text, size_t size)
{
    RoomMatch *m = ctx;
    if (game != &m->game || size >= sizeof(m->log) ||
        (id != game->white_id && id != game->black_id)) return 0;
    memcpy(m->log,text,size);
    m->log[size] = '\0';
    return 1;
}

static void tick(RoomMatch *m, uint64_t now)
{
    ChessGame *g = &m->game;
    if (!game_is_active(g)) return;
    int white = g->position.turn == CHESS_WHITE;
    uint64_t *left = &m->remaining[white ? 0 : 1];
    uint64_t elapsed = now - m->updated;
    m->updated = now;
    if (elapsed < *left) *left -= elapsed;
    else {
        *left = 0;
        game_timeout(g,white ? g->white_id : g->black_id,now,score,NULL,deliver,m);
    }
}

/* Keep the finished result available to each tab until it returns to the
 * lobby. Reuse the slot only when both sides have released it. */
static void release(RoomSession *s)
{
    if (s->match && --s->match->readers == 0) s->match->game.id = 0;
    s->match = NULL;
    s->player->in_game = 0;
}

void room_leave(RoomSession *s, uint64_t now)
{
    int id = s->player->id;
    if (s->match && game_is_active(&s->match->game))
        game_resign(&s->match->game,id,now,score,NULL,deliver,s->match);
    release(s);
    lobby_remove_player(&lobby,id);
    memset(s->player,0,sizeof(*s->player));
    memset(s,0,sizeof(*s));
    rank_online();
}

RoomSession *room_session(const char *key, int join, uint64_t now)
{
    int slot = -1;
    if (next_player == 1) {
        lobby_init(&lobby);
        next_match = (uint64_t)time(NULL) * 1000;
    }
    for (int i = 0; i < ROOM_SIZE; ++i)
        if (games[i].readers) tick(&games[i],now);
    for (int i = 0; i < ROOM_SIZE; ++i)
        if (players[i].online && now - sessions[i].seen >= IDLE_MS)
            room_leave(&sessions[i],now);
    for (int i = 0; i < ROOM_SIZE; ++i) {
        if (players[i].online && !strcmp(sessions[i].key,key)) {
            sessions[i].seen = now;
            return &sessions[i];
        }
        if (!players[i].online && slot < 0) slot = i;
    }
    if (!join || slot < 0 || next_player == INT_MAX) return NULL;
    LobbyPlayer *p = &players[slot];
    RoomSession *s = &sessions[slot];
    p->id = next_player++;
    p->online = p->authenticated = 1;
    snprintf(p->name,sizeof(p->name),"Player_%d",p->id);
    memcpy(s->key,key,sizeof(s->key));
    s->player = p;
    s->score = 42;
    rank_online();
    s->seen = now;
    return s;
}

typedef struct { uint64_t now, duration; } Start;

static int create_match(void *context, int white, int black)
{
    Start *start = context;
    RoomSession *a = room_player(white), *b = room_player(black);
    if (!a || !b || !lobby_ready(a->player) || !lobby_ready(b->player)) return 0;
    for (int i = 0; i < ROOM_SIZE; ++i) {
        RoomMatch *m = &games[i];
        if (m->readers) continue;
        if (!game_create(&m->game,next_match,start->now,white,black,
                         a->player->name,b->player->name,"127.0.0.1","127.0.0.1")) return 0;
        ++next_match;
        m->game.start_epoch_ms = (uint64_t)time(NULL) * 1000;
        m->updated = start->now;
        m->remaining[0] = m->remaining[1] = m->duration = start->duration;
        m->log[0] = '\0';
        m->readers = 2;
        a->match = b->match = m;
        a->player->in_game = b->player->in_game = 1;
        m->before[0] = a->score;
        m->before[1] = b->score;
        return 1;
    }
    return 0;
}

static void notify(int id, int peer, uint64_t invite, const char *code)
{
    RoomSession *s = room_player(id);
    if (!s) return;
    if (s->event_count == LOBBY_MAX_INVITES) {
        --s->event_count;
        memmove(s->events,s->events+1,s->event_count*sizeof(s->events[0]));
    }
    size_t i = s->event_count++;
    s->events[i].code = code;
    s->events[i].id = invite;
    s->events[i].peer = peer;
}

/* Publish before any command can recycle the slot. */
static void expire_invites(uint64_t now)
{
    for (size_t i = 0; i < LOBBY_MAX_INVITES; ++i) {
        const LobbyInvite *v = &lobby.invites[i];
        if (!v->active || now < v->expires_at) continue;
        notify(v->from,v->to,v->id,"EXPIRED");
        notify(v->to,v->from,v->id,"EXPIRED");
    }
    lobby_expire(&lobby,now);
}

LobbyResult room_action(RoomSession *s, const char *action, uint64_t id,
                        uint64_t duration, uint64_t now)
{
    int actor = s->player->id;
    const LobbyInvite *prior = lobby_invite(&lobby,id);
    int expired = prior && now >= prior->expires_at &&
        ((!strcmp(action,"cancel") && prior->from == actor) ||
         ((!strcmp(action,"accept") || !strcmp(action,"decline")) && prior->to == actor));
    expire_invites(now);
    if (expired) return LOBBY_EXPIRED;
    if (!strcmp(action,"join") || !strcmp(action,"list")) return LOBBY_OK;
    if (!strcmp(action,"back")) {
        if (s->match && (s->match->game.id != id || game_is_active(&s->match->game)))
            return LOBBY_FORBIDDEN;
        release(s);
        return LOBBY_OK;
    }
    if (!strcmp(action,"send")) {
        uint64_t invite;
        if (id > INT_MAX || duration < 6000 || duration > 10800000) return LOBBY_INVALID;
        return lobby_challenge_timed(&lobby,players,ROOM_SIZE,actor,(int)id,now,
                                     INVITE_MS,duration,&invite);
    }
    const LobbyInvite *v = lobby_invite(&lobby,id);
    if (!v) return LOBBY_NOT_FOUND;
    int cancel = !strcmp(action,"cancel"), accept = !strcmp(action,"accept");
    int other = cancel ? v->to : v->from;
    Start start = {now,v->duration_ms};
    LobbyResult result = cancel ? lobby_cancel(&lobby,actor,id,now) :
        lobby_reply(&lobby,players,ROOM_SIZE,actor,id,accept,now,create_match,&start);
    if (result == LOBBY_OK && !accept)
        notify(other,actor,id,cancel ? "CANCELLED" : "DECLINED");
    return result;
}

size_t room_list(RoomSession *s, LobbyPlayer *ready, LobbyInvite *invites,
                 size_t *count, uint64_t now)
{
    int actor = s->player->id;
    expire_invites(now);
    *count = 0;
    for (int i = 0; i < LOBBY_MAX_INVITES; ++i) {
        LobbyInvite v = lobby.invites[i];
        if (v.active && (actor == v.from || actor == v.to)) invites[(*count)++] = v;
    }
    return lobby_list(players,ROOM_SIZE,actor,ready,ROOM_SIZE);
}

const char *room_move(RoomSession *s, const char *action, const char *move, uint64_t now)
{
    RoomMatch *m = s->match;
    ChessGame *g = &m->game;
    if (!game_is_active(g) && (!g->log_saved || !g->white_sent || !g->black_sent))
        game_retry_delivery(g,"logs",deliver,m);
    if (!strcmp(action,"state")) return "";
    if (!game_is_active(g)) return "GAME_OVER";
    if (!strcmp(action,"claim"))
        return game_claim_draw(g,s->player->id,now,score,NULL,deliver,m) ? "" : "NO_CLAIM";
    if (!strcmp(action,"resign"))
        return game_resign(g,s->player->id,now,score,NULL,deliver,m) ? "" : "FORBIDDEN";
    if (g->move_count == GAME_MAX_MOVES) return "HISTORY_LIMIT";
    return game_move(g,s->player->id,move,now,score,NULL,deliver,m) ? "" : "ILLEGAL_MOVE";
}
