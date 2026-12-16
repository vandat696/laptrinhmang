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
        if (players[i].online && players[i].id == id)
            return &sessions[i];
    return NULL;
}

/* Temporary policy for /lobby only. The production account module
 * supplies ranks for all accounts, including players who are offline. */
static void rank_online(void)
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

static void score(void *context, int id, int delta)
{
    RoomSession *session = room_player(id);
    (void)context;
    if (session) {
        session->score += delta;
        // Keep the final score even if this player leaves or starts another game.
        RoomMatch *match = session->match;
        int side = id == match->game.white_id ? 0 : 1;
        match->after[side] = session->score;
        rank_online();
    }
}

static int deliver(void *context, int id, const ChessGame *game, const char *text, size_t size)
{
    RoomMatch *match = context;
    if (game != &match->game || size >= sizeof(match->log) ||
        (id != game->white_id && id != game->black_id))
        return 0;
    memcpy(match->log, text, size);
    match->log[size] = '\0';
    return 1;
}

static void tick(RoomMatch *match, uint64_t now)
{
    ChessGame *game = &match->game;
    if (!game_is_active(game))
        return;
    int white = game->position.turn == CHESS_WHITE;
    uint64_t *left = &match->remaining[white ? 0 : 1];
    uint64_t elapsed = now - match->updated;
    match->updated = now;
    if (elapsed < *left)
        *left -= elapsed;
    else {
        *left = 0;
        game_timeout(game, white ? game->white_id : game->black_id, now, score, NULL, deliver,
                     match);
    }
}

/* Keep the finished result available to each tab until it returns to the
 * lobby. Reuse the slot only when both sides have released it. */
static void release(RoomSession *session)
{
    if (session->match && --session->match->readers == 0)
        session->match->game.id = 0;
    session->match = NULL;
    session->player->in_game = 0;
}

void room_leave(RoomSession *session, uint64_t now)
{
    int id = session->player->id;
    if (session->match && game_is_active(&session->match->game))
        game_resign(&session->match->game, id, now, score, NULL, deliver, session->match);
    release(session);
    lobby_remove_player(&lobby, id);
    memset(session->player, 0, sizeof(*session->player));
    memset(session, 0, sizeof(*session));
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
        if (games[i].readers)
            tick(&games[i], now);
    for (int i = 0; i < ROOM_SIZE; ++i)
        if (players[i].online && now - sessions[i].seen >= IDLE_MS)
            room_leave(&sessions[i], now);
    for (int i = 0; i < ROOM_SIZE; ++i) {
        if (players[i].online && !strcmp(sessions[i].key, key)) {
            sessions[i].seen = now;
            return &sessions[i];
        }
        if (!players[i].online && slot < 0)
            slot = i;
    }
    if (!join || slot < 0 || next_player == INT_MAX)
        return NULL;
    LobbyPlayer *player = &players[slot];
    RoomSession *session = &sessions[slot];
    player->id = next_player++;
    player->online = player->authenticated = 1;
    snprintf(player->name, sizeof(player->name), "Player_%d", player->id);
    memcpy(session->key, key, sizeof(session->key));
    session->player = player;
    session->score = 42;
    rank_online();
    session->seen = now;
    return session;
}

typedef struct {
    uint64_t now, duration;
} Start;

static int create_match(void *context, int white, int black)
{
    Start *start = context;
    RoomSession *white_session = room_player(white), *black_session = room_player(black);
    if (!white_session || !black_session || !lobby_ready(white_session->player) ||
        !lobby_ready(black_session->player))
        return 0;
    for (int i = 0; i < ROOM_SIZE; ++i) {
        RoomMatch *match = &games[i];
        if (match->readers)
            continue;
        if (!game_create(&match->game, next_match, start->now, white, black,
                         white_session->player->name, black_session->player->name, "127.0.0.1",
                         "127.0.0.1"))
            return 0;
        ++next_match;
        match->game.start_epoch_ms = (uint64_t)time(NULL) * 1000;
        match->updated = start->now;
        match->remaining[0] = match->remaining[1] = match->duration = start->duration;
        match->log[0] = '\0';
        match->readers = 2;
        white_session->match = black_session->match = match;
        white_session->player->in_game = black_session->player->in_game = 1;
        match->before[0] = white_session->score;
        match->before[1] = black_session->score;
        return 1;
    }
    return 0;
}

static void notify(int id, int peer, uint64_t invite, const char *code)
{
    RoomSession *session = room_player(id);
    if (!session)
        return;
    if (session->event_count == LOBBY_MAX_INVITES) {
        --session->event_count;
        memmove(session->events, session->events + 1,
                session->event_count * sizeof(session->events[0]));
    }
    size_t i = session->event_count++;
    session->events[i].code = code;
    session->events[i].id = invite;
    session->events[i].peer = peer;
}

/* Publish before any command can recycle the slot. */
static void expire_invites(uint64_t now)
{
    for (size_t i = 0; i < LOBBY_MAX_INVITES; ++i) {
        const LobbyInvite *invite = &lobby.invites[i];
        if (!invite->active || now < invite->expires_at)
            continue;
        notify(invite->from, invite->to, invite->id, "EXPIRED");
        notify(invite->to, invite->from, invite->id, "EXPIRED");
    }
    lobby_expire(&lobby, now);
}

LobbyResult room_action(RoomSession *session, const char *action, uint64_t id, uint64_t duration,
                        uint64_t now)
{
    int actor = session->player->id;
    const LobbyInvite *prior = lobby_invite(&lobby, id);
    int expired =
        prior && now >= prior->expires_at &&
        ((!strcmp(action, "cancel") && prior->from == actor) ||
         ((!strcmp(action, "accept") || !strcmp(action, "decline")) && prior->to == actor));
    expire_invites(now);
    if (expired)
        return LOBBY_EXPIRED;
    if (!strcmp(action, "join") || !strcmp(action, "list"))
        return LOBBY_OK;
    if (!strcmp(action, "back")) {
        if (session->match &&
            (session->match->game.id != id || game_is_active(&session->match->game)))
            return LOBBY_FORBIDDEN;
        release(session);
        return LOBBY_OK;
    }
    if (!strcmp(action, "send")) {
        uint64_t invite;
        if (id > INT_MAX || duration < 6000 || duration > 10800000)
            return LOBBY_INVALID;
        return lobby_challenge_timed(&lobby, players, ROOM_SIZE, actor, (int)id, now, INVITE_MS,
                                     duration, &invite);
    }
    const LobbyInvite *invite = lobby_invite(&lobby, id);
    if (!invite)
        return LOBBY_NOT_FOUND;
    int cancel = !strcmp(action, "cancel"), accept = !strcmp(action, "accept");
    int other = cancel ? invite->to : invite->from;
    Start start = {now, invite->duration_ms};
    LobbyResult result = cancel ? lobby_cancel(&lobby, actor, id, now)
                                : lobby_reply(&lobby, players, ROOM_SIZE, actor, id, accept, now,
                                              create_match, &start);
    if (result == LOBBY_OK && !accept)
        notify(other, actor, id, cancel ? "CANCELLED" : "DECLINED");
    return result;
}

size_t room_list(RoomSession *session, LobbyPlayer *ready, LobbyInvite *invites, size_t *count,
                 uint64_t now)
{
    int actor = session->player->id;
    expire_invites(now);
    *count = 0;
    for (int i = 0; i < LOBBY_MAX_INVITES; ++i) {
        LobbyInvite invite = lobby.invites[i];
        if (invite.active && (actor == invite.from || actor == invite.to))
            invites[(*count)++] = invite;
    }
    return lobby_list(players, ROOM_SIZE, actor, ready, ROOM_SIZE);
}

const char *room_move(RoomSession *session, const char *action, const char *move, uint64_t now)
{
    RoomMatch *match = session->match;
    ChessGame *game = &match->game;
    if (!game_is_active(game) && (!game->log_saved || !game->white_sent || !game->black_sent))
        game_retry_delivery(game, "logs", deliver, match);
    if (!strcmp(action, "state"))
        return "";
    if (!game_is_active(game))
        return "GAME_OVER";
    if (!strcmp(action, "claim"))
        return game_claim_draw(game, session->player->id, now, score, NULL, deliver, match)
                   ? ""
                   : "NO_CLAIM";
    if (!strcmp(action, "resign"))
        return game_resign(game, session->player->id, now, score, NULL, deliver, match)
                   ? ""
                   : "FORBIDDEN";
    if (game->move_count == GAME_MAX_MOVES)
        return "HISTORY_LIMIT";
    return game_move(game, session->player->id, move, now, score, NULL, deliver, match)
               ? ""
               : "ILLEGAL_MOVE";
}
