#include "server.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <errno.h>

int append(char *out, size_t cap, size_t *used, const char *format, ...)
{
    int n;
    va_list args;
    if (*used >= cap)
        return 0;
    va_start(args, format);
    n = vsnprintf(out + *used, cap - *used, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= cap - *used)
        return 0;
    *used += (size_t)n;
    return 1;
}

int checkedKing(const ChessPosition *position)
{
    if (!chessInCheck(position, position->turn))
        return -1;
    char king = position->turn == CHESS_WHITE ? 'K' : 'k';
    const char *square = memchr(position->board, king, sizeof(position->board));
    return square ? (int)(square - position->board) : -1;
}

/* Both JSON formats end with the same UCI move array. */
int appendLegal(char *out, size_t cap, size_t *used, const ChessPosition *position,
                        int ended)
{
    ChessMove moves[256];
    const size_t capacity = sizeof(moves) / sizeof(moves[0]);
    size_t count = ended ? 0 : chessLegalMoves(position, moves, capacity);
    if (count > capacity || !append(out, cap, used, ",\"legal\":["))
        return 0;
    for (size_t i = 0; i < count; ++i) {
        ChessMove m = moves[i];
        if (!append(out, cap, used, "%s\"%c%c%c%c", i ? "," : "", 'a' + m.from % 8,
                    '1' + m.from / 8, 'a' + m.to % 8, '1' + m.to / 8))
            return 0;
        if (m.promotion && !append(out, cap, used, "%c", m.promotion))
            return 0;
        if (!append(out, cap, used, "\""))
            return 0;
    }
    return append(out, cap, used, "]}");
}

int appendSan(char *out, size_t cap, size_t *used, char san[][SAN_SIZE], size_t count)
{
    if (!append(out, cap, used, ",\"san\":["))
        return 0;
    for (size_t i = 0; i < count; ++i)
        if (!append(out, cap, used, "%s\"%s\"", i ? "," : "", san[i]))
            return 0;
    return append(out, cap, used, "]");
}

int gameJson(const GameView *view, const char *error, char *out, size_t cap)
{
    size_t used = 0;
    const ChessPosition *p = view->position;
    ChessStatus status = chessHistoryStatus(p, view->history);
    const char *claim = view->ended ? NULL : chessClaimReason(p, view->history);
    if (!append(out, cap, &used,
                "{\"id\":%llu,\"valid\":%s,\"error\":\"%s\",\"played\":%lu,"
                "\"turn\":%d,\"startTurn\":%d,\"status\":%d,\"checkSquare\":%d,"
                "\"halfmove\":%u,\"ended\":%s,\"winner\":%d,\"whiteDelta\":%d,\"reason\":\"%s\","
                "\"durationMs\":%llu,\"whiteMs\":%llu,\"blackMs\":%llu,"
                "\"board\":\"%.64s\",\"claim\":\"%s\",\"moves\":[",
                (unsigned long long)view->id, *error ? "false" : "true", error,
                (unsigned long)view->played, p->turn, view->start_turn, (int)status,
                checkedKing(p), p->halfmove, view->ended ? "true" : "false", view->winner,
                gameWhiteDelta(view->winner), view->reason, (unsigned long long)view->duration,
                (unsigned long long)view->white_ms, (unsigned long long)view->black_ms, p->board,
                claim ? claim : ""))
        return 0;
    for (size_t i = 0; i < view->played; ++i)
        if (!append(out, cap, &used, "%s\"%s\"", i ? "," : "", view->moves[i]))
            return 0;
    return append(out, cap, &used, "]") &&
           appendSan(out, cap, &used, view->san, view->played) &&
           appendLegal(out, cap, &used, p, view->ended);
}

/* Query values are bounded ASCII identifiers/numbers/UCI; no URL decoding needed. */
int queryValue(const char *query, const char *key, char *out, size_t capacity)
{
    size_t key_length = strlen(key);
    const char *p = query;
    while (p && *p) {
        const char *end = strchr(p, '&');
        size_t length = end ? (size_t)(end - p) : strlen(p);
        if (length > key_length && p[key_length] == '=' && strncmp(p, key, key_length) == 0) {
            size_t value_length = length - key_length - 1;
            if (value_length >= capacity)
                return -1;
            memcpy(out, p + key_length + 1, value_length);
            out[value_length] = '\0';
            return 1;
        }
        p = end ? end + 1 : NULL;
    }
    return 0;
}

int unsignedValue(const char *text, uint64_t *out)
{
    char *end;
    unsigned long long value;
    if (!*text || *text < '0' || *text > '9')
        return 0;
    errno = 0;
    value = strtoull(text, &end, 10);
    if (errno || *end)
        return 0;
    *out = (uint64_t)value;
    return 1;
}

int roomJson(RoomSession *session, LobbyResult result, uint64_t now, char *out, size_t cap)
{
    static const char *errors[] = {"",     "INVALID",   "UNAVAILABLE", "RANK_GAP", "DUPLICATE",
                                   "FULL", "NOT_FOUND", "FORBIDDEN",   "EXPIRED",  "CREATE_FAILED"};
    LobbyPlayer ready[ROOM_SIZE];
    LobbyInvite invites[LOBBY_MAX_INVITES];
    size_t used = 0, invite_count,
           ready_count = roomList(session, ready, invites, &invite_count, now);
    LobbyPlayer *player = session->player;
    if (!append(out, cap, &used,
                "{\"error\":\"%s\",\"notice\":\"%s\","
                "\"self\":{\"id\":%d,\"name\":\"%s\",\"rank\":%d,\"score\":%d},\"players\":[",
                errors[result],
                session->event_count ? session->events[session->event_count - 1].code : "",
                player->id, player->name, player->rank, session->score))
        return 0;
    for (size_t i = 0; i < ready_count; ++i) {
        LobbyPlayer *peer = &ready[i];
        if (!append(out, cap, &used, "%s{\"id\":%d,\"name\":\"%s\",\"rank\":%d,\"score\":%d}",
                    i ? "," : "", peer->id, peer->name, peer->rank, roomPlayer(peer->id)->score))
            return 0;
    }
    if (!append(out, cap, &used, "],\"invites\":["))
        return 0;
    for (size_t i = 0; i < invite_count; ++i) {
        LobbyInvite *invite = &invites[i];
        if (!append(out, cap, &used,
                    "%s{\"id\":\"%llu\",\"from\":%d,\"to\":%d,"
                    "\"durationMs\":%llu,\"expiresInMs\":%llu}",
                    i ? "," : "", (unsigned long long)invite->id, invite->from, invite->to,
                    (unsigned long long)invite->duration_ms,
                    (unsigned long long)(invite->expires_at - now)))
            return 0;
    }
    if (!append(out, cap, &used, "]"))
        return 0;
    if (session->match) {
        RoomMatch *match = session->match;
        ChessGame *game = &match->game;
        int white = player->id == game->white_id;
        if (!append(out, cap, &used,
                    ",\"match\":{\"id\":\"%llu\",\"side\":%d,"
                    "\"durationMs\":%llu,\"before\":%d,\"opponent\":{\"id\":%d,"
                    "\"name\":\"%s\",\"score\":%d}}",
                    (unsigned long long)game->id, white ? 1 : -1,
                    (unsigned long long)match->duration, match->before[white ? 0 : 1],
                    white ? game->black_id : game->white_id,
                    white ? game->black_name : game->white_name, match->before[white ? 1 : 0]))
            return 0;
    }
    if (!append(out, cap, &used, ",\"events\":["))
        return 0;
    for (size_t i = 0; i < session->event_count; ++i)
        if (!append(out, cap, &used, "%s{\"id\":\"%llu\",\"peer\":%d,\"code\":\"%s\"}",
                    i ? "," : "", (unsigned long long)session->events[i].id,
                    session->events[i].peer, session->events[i].code))
            return 0;
    if (!append(out, cap, &used, "]"))
        return 0;
    session->event_count = 0;
    return append(out, cap, &used, "}");
}

int matchJson(RoomMatch *match, int inline_log, const char *error, char *out, size_t cap)
{
    ChessGame *game = &match->game;
    GameView view = {.position = &game->position,
                     .history = &game->history,
                     .moves = game->moves,
                     .san = game->san,
                     .played = game->move_count,
                     .id = game->id,
                     .duration = match->duration,
                     .white_ms = match->remaining[0],
                     .black_ms = match->remaining[1],
                     .start_turn = CHESS_WHITE,
                     .ended = !gameIsActive(game),
                     .winner = game->winner,
                     .reason = game->reason};
    if (!gameJson(&view, error, out, cap))
        return 0;
    if (!view.ended)
        return 1;
    size_t used = strlen(out) - 1;
    if (!append(out, cap, &used,
                ",\"scores\":{\"white\":{\"before\":%d,\"after\":%d},"
                "\"black\":{\"before\":%d,\"after\":%d}}",
                match->before[0], match->after[0], match->before[1], match->after[1]))
        return 0;
    if (!inline_log && game->log_saved)
        return append(out, cap, &used, ",\"logSaved\":true,\"logSize\":%zu}",
                      strlen(match->log));
    if (!append(out, cap, &used, ",\"logSaved\":%s,\"logSize\":%lu,\"log\":\"",
                game->log_saved ? "true" : "false", (unsigned long)strlen(match->log)))
        return 0;
    for (const char *cursor = match->log; *cursor; ++cursor) {
        if (*cursor == '\n') {
            if (!append(out, cap, &used, "\\n"))
                return 0;
        } else if (*cursor == '"' || *cursor == '\\' || (unsigned char)*cursor < 32 ||
                   !append(out, cap, &used, "%c", *cursor))
            return 0;
    }
    return append(out, cap, &used, "\"}");
}
