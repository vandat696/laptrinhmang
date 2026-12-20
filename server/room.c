/* Shared by the online server and the two-tab lab. */
#include "server.h"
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
static uint64_t epoch_at_start, tick_at_start;

RoomSession *roomPlayer(int id)
{
    for (int i = 0; i < ROOM_SIZE; ++i)
        if (players[i].online && players[i].id == id)
            return &sessions[i];
    return NULL;
}

static void score(void *context, int id, int delta)
{
    RoomSession *session = roomPlayer(id);
    (void)context;
    if (session) {
        session->score += delta;
        // Keep the final score even if this player leaves or starts another game.
        RoomMatch *match = session->match;
        int side = id == match->game.white_id ? 0 : 1;
        match->after[side] = session->score;
        refreshAccounts(sessions, players);
    }
}

static int cacheMatchLog(void *context, int id, const ChessGame *game, const char *text, size_t size)
{
    RoomMatch *match = context;
    if (game != &match->game || size >= sizeof(match->log) ||
        (id != game->white_id && id != game->black_id))
        return 0;
    /* Both players read the same immutable result. */
    if (match->log[0])
        return 1;
    memcpy(match->log, text, size);
    match->log[size] = '\0';
    return 1;
}

static void tick(RoomMatch *match, uint64_t now)
{
    ChessGame *game = &match->game;
    if (!gameIsActive(game))
        return;
    int white = game->position.turn == CHESS_WHITE;
    uint64_t *left = &match->remaining[white ? 0 : 1];
    uint64_t elapsed = now - match->updated;
    match->updated = now;
    if (elapsed < *left)
        *left -= elapsed;
    else {
        *left = 0;
        gameTimeout(game, white ? game->white_id : game->black_id, now, score, NULL, cacheMatchLog,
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

void roomLeave(RoomSession *session, uint64_t now)
{
    int id = session->player->id;
    if (session->match && gameIsActive(&session->match->game))
        gameResign(&session->match->game, id, now, score, NULL, cacheMatchLog, session->match);
    release(session);
    lobbyRemovePlayer(&lobby, id);
    memset(session->player, 0, sizeof(*session->player));
    memset(session, 0, sizeof(*session));
    refreshAccounts(sessions, players);
}

void roomTick(uint64_t now)
{
    if (!next_match) {
        lobbyInit(&lobby);
        /* Use one epoch reference for all games. Rounding each start to seconds
         * can make a later, shorter game appear to finish before an earlier game. */
        epoch_at_start = (uint64_t)time(NULL) * 1000;
        tick_at_start = now;
        next_match = epoch_at_start;
    }
    for (int i = 0; i < ROOM_SIZE; ++i)
        if (games[i].readers)
            tick(&games[i], now);
    for (int i = 0; i < ROOM_SIZE; ++i)
        if (players[i].online && now - sessions[i].seen >= IDLE_MS)
            roomLeave(&sessions[i], now);
}

RoomSession *roomFind(const char *key, uint64_t now)
{
    for (int i = 0; i < ROOM_SIZE; ++i) {
        if (players[i].online && !strcmp(sessions[i].key, key)) {
            sessions[i].seen = now;
            return &sessions[i];
        }
    }
    return NULL;
}

static int freeSlot(void)
{
    int slot = 0;
    while (slot < ROOM_SIZE && players[slot].online)
        ++slot;
    return slot;
}

int roomFull(void)
{
    return freeSlot() == ROOM_SIZE || next_player == INT_MAX;
}

RoomSession *roomOpen(const char *key, const char *name, const char *ip, int points, uint64_t now)
{
    if (roomFull() || strlen(key) != 32 || (name && strlen(name) >= LOBBY_NAME_SIZE))
        return NULL;
    int slot = freeSlot();
    LobbyPlayer *player = &players[slot];
    RoomSession *session = &sessions[slot];
    player->id = next_player++;
    player->online = player->authenticated = 1;
    snprintf(session->ip, sizeof(session->ip), "%s", ip);
    if (name)
        strcpy(player->name, name);
    else
        snprintf(player->name, sizeof(player->name), "Player_%d", player->id);
    memcpy(session->key, key, sizeof(session->key));
    session->player = player;
    session->score = points;
    refreshAccounts(sessions, players);
    session->seen = now;
    return session;
}

typedef struct {
    uint64_t now, duration;
} Start;

/* Có thể khởi động lại server trong cùng giây với ván trước. */
static int existingLog(uint64_t id)
{
    char path[GAME_LOG_PATH_SIZE];
    snprintf(path, sizeof(path), "logs/match_%llu.log", (unsigned long long)id);
    FILE *file = fopen(path, "rb");
    if (!file)
        return 0;
    fclose(file);
    return 1;
}

static int createMatch(void *context, int white, int black)
{
    Start *start = context;
    RoomSession *white_session = roomPlayer(white), *black_session = roomPlayer(black);
    if (!white_session || !black_session || !lobbyReady(white_session->player) ||
        !lobbyReady(black_session->player))
        return 0;
    for (int i = 0; i < ROOM_SIZE; ++i) {
        RoomMatch *match = &games[i];
        if (match->readers)
            continue;
        while (existingLog(next_match))
            ++next_match;
        if (!gameCreate(&match->game, next_match, start->now, white, black,
                         white_session->player->name, black_session->player->name, white_session->ip,
                         black_session->ip))
            return 0;
        ++next_match;
        match->game.start_epoch_ms = epoch_at_start + (start->now - tick_at_start);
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
    RoomSession *session = roomPlayer(id);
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
static void expireInvites(uint64_t now)
{
    for (size_t i = 0; i < LOBBY_MAX_INVITES; ++i) {
        const LobbyInvite *invite = &lobby.invites[i];
        if (!invite->active || now < invite->expires_at)
            continue;
        notify(invite->from, invite->to, invite->id, "EXPIRED");
        notify(invite->to, invite->from, invite->id, "EXPIRED");
    }
    lobbyExpire(&lobby, now);
}

LobbyResult roomAction(RoomSession *session, const char *action, uint64_t id, uint64_t duration,
                        uint64_t now)
{
    int actor = session->player->id;
    const LobbyInvite *prior = lobbyInvite(&lobby, id);
    int expired =
        prior && now >= prior->expires_at &&
        ((!strcmp(action, "cancel") && prior->from == actor) ||
         ((!strcmp(action, "accept") || !strcmp(action, "decline")) && prior->to == actor));
    expireInvites(now);
    if (expired)
        return LOBBY_EXPIRED;
    if (!strcmp(action, "join") || !strcmp(action, "list"))
        return LOBBY_OK;
    if (!strcmp(action, "back")) {
        if (session->match &&
            (session->match->game.id != id || gameIsActive(&session->match->game)))
            return LOBBY_FORBIDDEN;
        release(session);
        return LOBBY_OK;
    }
    if (!strcmp(action, "send")) {
        uint64_t invite;
        if (id > INT_MAX || duration < 6000 || duration > 10800000)
            return LOBBY_INVALID;
        return lobbyChallengeTimed(&lobby, players, ROOM_SIZE, actor, (int)id, now, INVITE_MS,
                                     duration, &invite);
    }
    const LobbyInvite *invite = lobbyInvite(&lobby, id);
    if (!invite)
        return LOBBY_NOT_FOUND;
    int cancel = !strcmp(action, "cancel"), accept = !strcmp(action, "accept");
    int other = cancel ? invite->to : invite->from;
    Start start = {now, invite->duration_ms};
    LobbyResult result = cancel ? lobbyCancel(&lobby, actor, id, now)
                                : lobbyReply(&lobby, players, ROOM_SIZE, actor, id, accept, now,
                                              createMatch, &start);
    if (result == LOBBY_OK && !accept)
        notify(other, actor, id, cancel ? "CANCELLED" : "DECLINED");
    return result;
}

size_t roomList(RoomSession *session, LobbyPlayer *ready, LobbyInvite *invites, size_t *count,
                 uint64_t now)
{
    int actor = session->player->id;
    expireInvites(now);
    *count = 0;
    for (int i = 0; i < LOBBY_MAX_INVITES; ++i) {
        LobbyInvite invite = lobby.invites[i];
        if (invite.active && (actor == invite.from || actor == invite.to))
            invites[(*count)++] = invite;
    }
    return lobbyList(players, ROOM_SIZE, actor, ready, ROOM_SIZE);
}

const char *roomMove(RoomSession *session, const char *action, const char *move, uint64_t now)
{
    RoomMatch *match = session->match;
    ChessGame *game = &match->game;
    if (!gameIsActive(game) && (!game->log_saved || !game->white_result_ready || !game->black_result_ready))
        gamePrepareResults(game, "logs", cacheMatchLog, match);
    if (!strcmp(action, "state"))
        return "";
    if (!gameIsActive(game))
        return "GAME_OVER";
    if (!strcmp(action, "claim"))
        return gameClaimDraw(game, session->player->id, now, score, NULL, cacheMatchLog, match)
                   ? ""
                   : "NO_CLAIM";
    if (!strcmp(action, "resign"))
        return gameResign(game, session->player->id, now, score, NULL, cacheMatchLog, match)
                   ? ""
                   : "FORBIDDEN";
    if (game->move_count == GAME_MAX_MOVES)
        return "HISTORY_LIMIT";
    return gameMove(game, session->player->id, move, now, score, NULL, cacheMatchLog, match)
               ? ""
               : "ILLEGAL_MOVE";
}
