/* Local C HTTP harness for server/chess.c; not the team's production server.
 * /api/state is the stateless rule fixture; /api/game owns timed per-tab
 * sessions in memory. /api/room pairs local test tabs without accounts. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET LabSocket;
#define LAB_INVALID INVALID_SOCKET
#define lab_close closesocket
#else
#define _POSIX_C_SOURCE 200809L
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
typedef int LabSocket;
#define LAB_INVALID (-1)
#define lab_close close
#endif
#include "lobby_lab.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <limits.h>
#define REQUEST_SIZE 16384
#define MAX_PLIES GAME_MAX_MOVES
#define JSON_SIZE (MAX_PLIES * (8 + SAN_SIZE + 3) + 16384)

static int sendAll(LabSocket sock, const char *bytes, size_t length)
{
    while (length) {
        int n = send(sock, bytes, (int)(length > INT_MAX ? INT_MAX : length), 0);
        if (n <= 0) {
#ifdef _WIN32
            if (n < 0 && WSAGetLastError() == WSAEINTR)
                continue;
#else
            if (n < 0 && errno == EINTR)
                continue;
#endif
            return 0;
        }
        bytes += n;
        length -= (size_t)n;
    }
    return 1;
}

static void respond(LabSocket sock, int code, const char *type, const char *body, size_t length)
{
    char header[512];
    const char *reason = code == 200   ? "OK"
                         : code == 400 ? "Bad Request"
                         : code == 404 ? "Not Found"
                         : code == 405 ? "Method Not Allowed"
                         : code == 431 ? "Request Header Fields Too Large"
                         : code == 503 ? "Service Unavailable"
                                       : "Internal Server Error";
    int n = snprintf(
        header, sizeof(header),
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\n"
        "Content-Length: %lu\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
        "Connection: close\r\n\r\n",
        code, reason, type, (unsigned long)length);
    if (n > 0 && (size_t)n < sizeof(header) && sendAll(sock, header, (size_t)n))
        (void)sendAll(sock, body, length);
}

static void textError(LabSocket sock, int code, const char *message)
{
    respond(sock, code, "text/plain; charset=utf-8", message, strlen(message));
}

/* Parses only trusted built-in ranks, never FEN supplied over HTTP. */
static ChessPosition position(const char *ranks, int turn, unsigned rights, int ep,
                              unsigned halfmove)
{
    ChessPosition p;
    int rank = 7, file = 0;
    memset(&p, 0, sizeof(p));
    memset(p.board, '.', 64);
    p.turn = turn;
    p.castling = rights;
    p.en_passant = ep;
    p.halfmove = halfmove;
    while (*ranks) {
        char c = *ranks++;
        if (c == '/') {
            --rank;
            file = 0;
        } else if (c >= '1' && c <= '8')
            file += c - '0';
        else {
            if (rank < 0 || rank > 7 || file < 0 || file > 7) {
                fputs("Invalid built-in position\n", stderr);
                exit(1);
            }
            p.board[rank * 8 + file++] = c;
        }
    }
    return p;
}

static int preset(const char *name, ChessPosition *p)
{
    if (strcmp(name, "initial") == 0)
        chessInit(p);
    else if (strcmp(name, "castle") == 0)
        *p = position("r3k2r/8/8/8/8/8/8/R3K2R", 1, 15, -1, 0);
    else if (strcmp(name, "enpassant") == 0)
        *p = position("4k3/8/8/3pP3/8/8/8/4K3", 1, 0, 43, 0);
    else if (strcmp(name, "promotion") == 0)
        *p = position("4k3/P7/8/8/8/8/8/4K3", 1, 0, -1, 0);
    else if (strcmp(name, "pin") == 0)
        *p = position("4r1k1/8/8/8/8/8/4R3/4K3", 1, 0, -1, 0);
    else if (strcmp(name, "mate") == 0)
        *p = position("7k/8/5KQ1/8/8/8/8/8", 1, 0, -1, 0);
    else if (strcmp(name, "stalemate") == 0)
        *p = position("7k/5Q2/6K1/8/8/8/8/8", -1, 0, -1, 0);
    else if (strcmp(name, "seventyfive") == 0)
        *p = position("7k/8/6K1/8/8/8/8/R7", 1, 0, -1, 149);
    else
        return 0;
    return 1;
}

static int stateJson(const char *scenario, char *history, char *out, size_t capacity)
{
    ChessPosition p;
    ChessStatus status;
    int start_turn, played = 0, valid = 1;
    const char *error = "";
    size_t used = 0;
    char *current = history;
    if (!preset(scenario, &p))
        return 0;
    ChessHistory seen = {0};
    chessRecord(&seen, &p);
    start_turn = p.turn;
    while (current && *current) {
        char *comma = strchr(current, ',');
        ChessMove move;
        if (comma)
            *comma = '\0';
        if (played >= MAX_PLIES) {
            valid = 0;
            error = "HISTORY_LIMIT";
            break;
        }
        status = chessHistoryStatus(&p, &seen);
        if (status != CHESS_PLAYING && status != CHESS_CHECK) {
            valid = 0;
            error = "GAME_OVER";
            break;
        }
        if (!chessParseMove(current, &move) || !chessPlay(&p, move)) {
            valid = 0;
            error = "ILLEGAL_MOVE";
            break;
        }
        chessRecord(&seen, &p);
        ++played;
        if (comma && !comma[1]) {
            valid = 0;
            error = "BAD_MOVES";
            break;
        }
        current = comma ? comma + 1 : NULL;
    }
    status = chessHistoryStatus(&p, &seen);
    if (!append(out, capacity, &used,
                "{\"valid\":%s,\"error\":\"%s\",\"played\":%d,"
                "\"turn\":%d,\"startTurn\":%d,\"status\":%d,\"checkSquare\":%d,"
                "\"halfmove\":%u,\"board\":\"%.64s\"",
                valid ? "true" : "false", error, played, p.turn, start_turn, (int)status,
                checkedKing(&p), p.halfmove, p.board))
        return 0;
    return appendLegal(out, capacity, &used, &p, status != CHESS_PLAYING && status != CHESS_CHECK);
}

/* Timed local games. The monotonic server clock is authoritative. */
#define LAB_MAX_GAMES 64
#define LAB_MIN_TIME_MS UINT64_C(1000)
#define LAB_MAX_TIME_MS UINT64_C(10800000)

typedef struct {
    uint64_t id, duration_ms, remaining[2], turn_started, touched;
    ChessPosition board;
    ChessHistory history;
    char scenario[32], moves[MAX_PLIES][GAME_MOVE_SIZE];
    char san[MAX_PLIES][SAN_SIZE];
    uint64_t before_move[MAX_PLIES][2];
    size_t played;
    int start_turn, ended, winner;
    const char *reason;
} LabGame;

static LabGame lab_games[LAB_MAX_GAMES];
static uint64_t next_game_id = 1;

static uint64_t monotonicMs(void)
{
#ifdef _WIN32
    return (uint64_t)GetTickCount64();
#else
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        fputs("Monotonic clock unavailable\n", stderr);
        exit(1);
    }
    return (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
#endif
}

static size_t sideIndex(int side)
{
    return side == CHESS_WHITE ? 0u : 1u;
}

static uint64_t elapsedMs(uint64_t now, uint64_t start)
{
    return now >= start ? now - start : 0;
}

static void finishFromBoard(LabGame *game)
{
    ChessStatus status = chessHistoryStatus(&game->board, &game->history);
    game->ended = status != CHESS_PLAYING && status != CHESS_CHECK;
    game->winner = status == CHESS_WHITE_WINS   ? CHESS_WHITE
                   : status == CHESS_BLACK_WINS ? CHESS_BLACK
                                                : 0;
    game->reason = status == CHESS_WHITE_WINS || status == CHESS_BLACK_WINS ? "CHECKMATE"
                   : status == CHESS_DRAW_STALEMATE                         ? "STALEMATE"
                   : status == CHESS_DRAW_MATERIAL                          ? "MATERIAL"
                   : status == CHESS_DRAW_75_MOVES                          ? "SEVENTYFIVE"
                   : status == CHESS_DRAW_FIVEFOLD                          ? "FIVEFOLD"
                                                                            : "";
}

static void expireGame(LabGame *game, uint64_t now)
{
    size_t active = sideIndex(game->board.turn);
    if (!game->ended && elapsedMs(now, game->turn_started) >= game->remaining[active]) {
        game->remaining[active] = 0;
        game->ended = 1;
        game->winner = -game->board.turn;
        game->reason = "TIMEOUT";
    }
}

static LabGame *findGame(uint64_t id)
{
    size_t i;
    for (i = 0; i < LAB_MAX_GAMES; ++i)
        if (lab_games[i].id == id && id)
            return &lab_games[i];
    return NULL;
}

static LabGame *startGame(const char *scenario, uint64_t duration, uint64_t replace_id,
                           uint64_t now)
{
    size_t i;
    ChessPosition board;
    LabGame *game = findGame(replace_id);
    if (!preset(scenario, &board) || duration < LAB_MIN_TIME_MS || duration > LAB_MAX_TIME_MS ||
        !next_game_id)
        return NULL;
    if (!game) {
        for (i = 0; i < LAB_MAX_GAMES; ++i) {
            if (!lab_games[i].id) {
                game = &lab_games[i];
                break;
            }
        }
    }
    if (!game) {
        for (i = 0; i < LAB_MAX_GAMES; ++i) {
            expireGame(&lab_games[i], now);
            if (lab_games[i].ended && (!game || lab_games[i].touched < game->touched))
                game = &lab_games[i];
        }
    }
    if (!game)
        return NULL;
    memset(game, 0, sizeof(*game));
    game->id = next_game_id++;
    game->duration_ms = duration;
    game->remaining[0] = game->remaining[1] = duration;
    game->turn_started = game->touched = now;
    game->board = board;
    game->start_turn = board.turn;
    (void)snprintf(game->scenario, sizeof(game->scenario), "%s", scenario);
    chessRecord(&game->history, &board);
    finishFromBoard(game);
    return game;
}

static const char *timedMove(LabGame *game, const char *text, uint64_t now)
{
    ChessMove move;
    ChessPosition next;
    size_t active = sideIndex(game->board.turn);
    expireGame(game, now);
    if (game->ended)
        return "GAME_OVER";
    if (game->played >= MAX_PLIES)
        return "HISTORY_LIMIT";
    next = game->board;
    if (!chessParseMove(text, &move) || !chessPlay(&next, move))
        return "ILLEGAL_MOVE";
    /* Undo restores the time available at the START of the reverted turn. */
    game->before_move[game->played][0] = game->remaining[0];
    game->before_move[game->played][1] = game->remaining[1];
    game->remaining[active] -= elapsedMs(now, game->turn_started);
    (void)snprintf(game->moves[game->played], sizeof(game->moves[0]), "%s", text);
    chessSan(&game->board, move, &next, game->san[game->played]);
    chessRecord(&game->history, &next);
    ++game->played;
    game->board = next;
    game->turn_started = now;
    finishFromBoard(game);
    return "";
}

static const char *claimGame(LabGame *game, uint64_t now)
{
    expireGame(game, now);
    if (game->ended)
        return "GAME_OVER";
    const char *reason = chessClaimReason(&game->board, &game->history);
    if (!reason)
        return "NO_CLAIM";
    game->remaining[sideIndex(game->board.turn)] -= elapsedMs(now, game->turn_started);
    game->ended = 1;
    game->winner = 0;
    game->reason = reason;
    return "";
}

static const char *resignGame(LabGame *game, uint64_t now)
{
    size_t active = sideIndex(game->board.turn);
    expireGame(game, now);
    if (game->ended)
        return "GAME_OVER";
    game->remaining[active] -= elapsedMs(now, game->turn_started);
    game->ended = 1;
    game->winner = -game->board.turn;
    game->reason = "RESIGNED";
    return "";
}

static const char *undoGame(LabGame *game, uint64_t now)
{
    size_t i;
    ChessPosition board;
    if (!game->played) {
        expireGame(game, now);
        return "NO_MOVES";
    }
    if (!preset(game->scenario, &board))
        return "INVALID_STATE";
    ChessHistory seen = {0};
    chessRecord(&seen, &board);
    for (i = 0; i + 1 < game->played; ++i) {
        ChessMove move;
        if (!chessParseMove(game->moves[i], &move) || !chessPlay(&board, move))
            return "INVALID_STATE";
        chessRecord(&seen, &board);
    }
    game->history = seen;
    --game->played;
    game->board = board;
    game->remaining[0] = game->before_move[game->played][0];
    game->remaining[1] = game->before_move[game->played][1];
    game->turn_started = now;
    finishFromBoard(game);
    return "";
}

/* Borrow the board and move list. Rendering never mutates the clocks. */
static int practiceJson(LabGame *game, const char *error, uint64_t now, char *out, size_t cap)
{
    expireGame(game, now);
    game->touched = now;
    uint64_t left[2] = {game->remaining[0], game->remaining[1]};
    if (!game->ended)
        left[sideIndex(game->board.turn)] -= elapsedMs(now, game->turn_started);
    GameView view = {.position = &game->board,
                     .history = &game->history,
                     .moves = game->moves,
                     .san = game->san,
                     .played = game->played,
                     .id = game->id,
                     .duration = game->duration_ms,
                     .white_ms = left[0],
                     .black_ms = left[1],
                     .start_turn = game->start_turn,
                     .ended = game->ended,
                     .winner = game->winner,
                     .reason = game->reason};
    return gameJson(&view, error, out, cap);
}

static void timedApi(LabSocket sock, const char *action, const char *query)
{
    char id_text[32] = "0", duration_text[32] = "1200000", replace_text[32] = "0";
    char scenario[32] = "initial", move[8] = "", json[JSON_SIZE];
    uint64_t id, duration, replace_id, now = monotonicMs();
    LabGame *game;
    const char *error = "";
    if (queryValue(query, "id", id_text, sizeof(id_text)) < 0 ||
        queryValue(query, "durationMs", duration_text, sizeof(duration_text)) < 0 ||
        queryValue(query, "replace", replace_text, sizeof(replace_text)) < 0 ||
        queryValue(query, "scenario", scenario, sizeof(scenario)) < 0 ||
        queryValue(query, "move", move, sizeof(move)) < 0 || !unsignedValue(id_text, &id) ||
        !unsignedValue(duration_text, &duration) || !unsignedValue(replace_text, &replace_id)) {
        textError(sock, 400, "Invalid game parameters");
        return;
    }
    if (strcmp(action, "start") == 0) {
        ChessPosition check;
        if (duration < LAB_MIN_TIME_MS || duration > LAB_MAX_TIME_MS || !preset(scenario, &check)) {
            textError(sock, 400, "Invalid duration or scenario");
            return;
        }
        game = startGame(scenario, duration, replace_id, now);
        if (!game) {
            textError(sock, 503, "Too many active test games");
            return;
        }
    } else {
        game = findGame(id);
        if (!game) {
            textError(sock, 404, "Game not found; start a new game");
            return;
        }
        if (strcmp(action, "move") == 0)
            error = timedMove(game, move, now);
        else if (strcmp(action, "undo") == 0)
            error = undoGame(game, now);
        else if (strcmp(action, "claim") == 0)
            error = claimGame(game, now);
        else if (strcmp(action, "resign") == 0)
            error = resignGame(game, now);
    }
    if (!practiceJson(game, error, now, json, sizeof(json))) {
        textError(sock, 500, "Game response too large");
        return;
    }
    respond(sock, 200, "application/json; charset=utf-8", json, strlen(json));
}

/* Local two-tab mode. Names and reason codes are generated by C. Only the
 * newline in the ASCII log needs escaping. The tab key never appears in URLs. */
static void roomApi(LabSocket sock, char *action, const char *request)
{
    char *query = strchr(action, '?');
    if (query)
        *query++ = '\0';
    static const char *actions[] = {"join",   "list",   "leave",   "back",   "send",
                                    "accept", "ping",   "decline", "cancel", "state",
                                    "move",   "resign", "claim"};
    size_t i;
    for (i = 0; i < sizeof(actions) / sizeof(*actions); ++i)
        if (!strcmp(action, actions[i]))
            break;
    if (i == sizeof(actions) / sizeof(*actions)) {
        textError(sock, 404, "Unknown action");
        return;
    }

    char key[33] = "", id_text[32] = "0", duration_text[32] = "1200000", move[8] = "";
    const char *line = request;
    while ((line = strstr(line, "\r\n")) != NULL) {
        line += 2;
        if (!strncmp(line, "\r\n", 2))
            break;
        if (!strncmp(line, "X-Lab-Key: ", 11) || !strncmp(line, "x-lab-key: ", 11)) {
            line += 11;
            if (strspn(line, "0123456789abcdef") == 32 && !strncmp(line + 32, "\r\n", 2))
                memcpy(key, line, 32);
            break;
        }
    }
    uint64_t id, duration, now = monotonicMs();
    if (!*key || queryValue(query, "id", id_text, sizeof(id_text)) < 0 ||
        queryValue(query, "durationMs", duration_text, sizeof(duration_text)) < 0 ||
        queryValue(query, "move", move, sizeof(move)) < 0 || !unsignedValue(id_text, &id) ||
        !unsignedValue(duration_text, &duration)) {
        textError(sock, 400, "Invalid tab key or parameters");
        return;
    }
    int join = !strcmp(action, "join");
    RoomSession *session = roomSession(key, join, now);
    if (!session) {
        textError(sock, join ? 503 : 404, join ? "Lobby full" : "Session expired");
        return;
    }
    static char json[JSON_SIZE + GAME_LOG_SIZE + MAX_PLIES];
    int ok;
    if (!strcmp(action, "leave") || !strcmp(action, "ping")) {
        if (!strcmp(action, "leave"))
            roomLeave(session, now);
        strcpy(json, "{}");
        ok = 1;
    } else if (!strcmp(action, "move") || !strcmp(action, "claim") || !strcmp(action, "state") ||
               !strcmp(action, "resign")) {
        if (!session->match || session->match->game.id != id) {
            textError(sock, 404, "No such match");
            return;
        }
        const char *error = roomMove(session, action, move, now);
        ok = matchJson(session->match, 1, error, json, sizeof(json));
    } else {
        LobbyResult result = roomAction(session, action, id, duration, now);
        ok = roomJson(session, result, now, json, sizeof(json));
    }
    if (!ok) {
        textError(sock, 500, "Room response too large");
        return;
    }
    respond(sock, 200, "application/json; charset=utf-8", json, strlen(json));
}

static void api(LabSocket sock, char *query)
{
    const char *scenario = "initial";
    char *history = NULL, *parameter = query;
    char json[JSON_SIZE];
    while (parameter && *parameter) {
        char *next = strchr(parameter, '&');
        if (next)
            *next = '\0';
        if (strncmp(parameter, "scenario=", 9) == 0)
            scenario = parameter + 9;
        else if (strncmp(parameter, "moves=", 6) == 0)
            history = parameter + 6;
        else {
            textError(sock, 400, "Unknown query parameter");
            return;
        }
        parameter = next ? next + 1 : NULL;
    }
    if (!stateJson(scenario, history, json, sizeof(json))) {
        textError(sock, 400, "Unknown scenario or invalid state");
        return;
    }
    respond(sock, 200, "application/json; charset=utf-8", json, strlen(json));
}

static void staticFile(LabSocket sock, const char *path)
{
    static const char *piece_paths[] = {
        "/res/icons/logo_main.png", "/res/icons/profile.png",
        "/res/icons/home.png", "/res/icons/history.png", "/res/icons/notifications.png",
        "/res/icons/clock.png", "/res/icons/mail.png", "/res/icons/back.png", "/res/icons/top1.png",
        "/res/pieces/white/white-pawn.png",   "/res/pieces/white/white-rook.png",
        "/res/pieces/white/white-knight.png", "/res/pieces/white/white-bishop.png",
        "/res/pieces/white/white-queen.png",  "/res/pieces/white/white-king.png",
        "/res/pieces/black/black-pawn.png",   "/res/pieces/black/black-rook.png",
        "/res/pieces/black/black-knight.png", "/res/pieces/black/black-bishop.png",
        "/res/pieces/black/black-queen.png",  "/res/pieces/black/black-king.png"};
    const char *filename = NULL, *type = NULL;
    FILE *file;
    long length;
    char *body;
    if (strcmp(path, "/") == 0 || strcmp(path, "/lobby") == 0 || strcmp(path, "/index.html") == 0) {
        filename = "client/index.html";
        type = "text/html; charset=utf-8";
    } else if (strcmp(path, "/app.css") == 0) {
        filename = "client/app.css";
        type = "text/css; charset=utf-8";
    } else if (!strcmp(path, "/history.js")) {
        filename = "client/history.js";
        type = "text/javascript; charset=utf-8";
    } else if (strcmp(path, "/app.js") == 0 || strcmp(path, "/auth.js") == 0 ||
               strcmp(path, "/lobby.js") == 0 || strcmp(path, "/board.js") == 0 ||
               strcmp(path, "/result.js") == 0 || strcmp(path, "/network.js") == 0) {
        filename = strcmp(path, "/app.js") == 0      ? "client/app.js"
                   : strcmp(path, "/auth.js") == 0   ? "client/auth.js"
                   : strcmp(path, "/lobby.js") == 0  ? "client/lobby.js"
                   : strcmp(path, "/board.js") == 0  ? "client/board.js"
                   : strcmp(path, "/result.js") == 0 ? "client/result.js"
                                                     : "client/network.js";
        type = "text/javascript; charset=utf-8";
    } else if (strcmp(path, "/lab") == 0 || strcmp(path, "/chess-lab.html") == 0) {
        filename = "client/chess-lab.html";
        type = "text/html; charset=utf-8";
    } else if (strcmp(path, "/chess-lab.css") == 0) {
        filename = "client/chess-lab.css";
        type = "text/css; charset=utf-8";
    } else if (strcmp(path, "/chess-lab.js") == 0) {
        filename = "client/chess-lab.js";
        type = "text/javascript; charset=utf-8";
    } else if (strcmp(path, "/pieces.js") == 0 || strcmp(path, "/client/pieces.js") == 0) {
        filename = "client/pieces.js";
        type = "text/javascript; charset=utf-8";
    } else if (strcmp(path, "/preview") == 0 || strcmp(path, "/chess-desktop-preview.html") == 0) {
        filename = "output/chess-desktop-preview.html";
        type = "text/html; charset=utf-8";
    } else {
        size_t i;
        for (i = 0; i < sizeof(piece_paths) / sizeof(piece_paths[0]); ++i)
            if (strcmp(path, piece_paths[i]) == 0) {
                filename = piece_paths[i] + 1;
                type = "image/png";
                break;
            }
        if (!filename) {
            textError(sock, 404, "Not found");
            return;
        }
    }
    file = fopen(filename, "rb");
    if (!file) {
        textError(sock, 500, "Run this program from the repository root");
        return;
    }
    if (fseek(file, 0, SEEK_END) != 0 || (length = ftell(file)) < 0 || length > 1024 * 1024 ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        textError(sock, 500, "Could not read file");
        return;
    }
    body = malloc((size_t)length + 1);
    if (!body) {
        fclose(file);
        textError(sock, 500, "Out of memory");
        return;
    }
    if (fread(body, 1, (size_t)length, file) != (size_t)length) {
        fclose(file);
        free(body);
        textError(sock, 500, "Could not read file");
        return;
    }
    fclose(file);
    respond(sock, 200, type, body, (size_t)length);
    free(body);
}

static void handle(LabSocket sock, const char *request)
{
    char method[8], target[8192], version[16];
    if (sscanf(request, "%7s %8191s %15s", method, target, version) != 3 ||
        (strcmp(version, "HTTP/1.1") && strcmp(version, "HTTP/1.0"))) {
        textError(sock, 400, "Invalid HTTP request");
        return;
    }
    if (strncmp(target, "/api/room/", 10) == 0) {
        if (strcmp(method, "POST")) {
            textError(sock, 405, "POST required");
            return;
        }
        roomApi(sock, target + 10, request);
        return;
    }
    if (strncmp(target, "/api/game", 9) == 0 &&
        (target[9] == '/' || target[9] == '?' || target[9] == '\0')) {
        char *query = strchr(target, '?');
        const char *action;
        if (query)
            *query++ = '\0';
        action = strcmp(target, "/api/game/start") == 0    ? "start"
                 : strcmp(target, "/api/game/move") == 0   ? "move"
                 : strcmp(target, "/api/game/undo") == 0   ? "undo"
                 : strcmp(target, "/api/game/claim") == 0  ? "claim"
                 : strcmp(target, "/api/game/resign") == 0 ? "resign"
                 : strcmp(target, "/api/game") == 0        ? "state"
                                                           : NULL;
        if (!action) {
            textError(sock, 404, "Unknown game action");
            return;
        }
        if (strcmp(method, strcmp(action, "state") == 0 ? "GET" : "POST")) {
            textError(sock, 405, "Wrong method for game action");
            return;
        }
        timedApi(sock, action, query);
        return;
    }
    if (strcmp(method, "GET")) {
        textError(sock, 405, "Only GET is supported");
        return;
    }
    if (strncmp(target, "/api/state?", 11) == 0)
        api(sock, target + 11);
    else if (strcmp(target, "/api/state") == 0)
        api(sock, NULL);
    else
        staticFile(sock, target);
}

/* Incomplete HTTP headers must not block clocks or other clients.
 * One request per socket, all game state mutations stay on this thread. */
#define MAX_PENDING 32

typedef struct {
    LabSocket sock;
    uint64_t started;
    size_t used;
    char request[REQUEST_SIZE];
} Pending;

static int receiveHeader(Pending *client)
{
    size_t space = sizeof(client->request) - 1 - client->used;
    int received = recv(client->sock, client->request + client->used, (int)space, 0);
    if (received <= 0)
        return 1;
    client->used += (size_t)received;
    client->request[client->used] = '\0';
    if (strstr(client->request, "\r\n\r\n"))
        handle(client->sock, client->request);
    else if (client->used == sizeof(client->request) - 1)
        textError(client->sock, 431, "Request too large");
    else
        return 0;
    return 1;
}

static void serve(LabSocket listener)
{
    static Pending pending[MAX_PENDING];
    size_t count = 0;
#ifndef _WIN32
    if (listener >= FD_SETSIZE)
        return;
#endif
    for (;;) {
        fd_set reads;
        LabSocket high = listener;
        struct timeval wait = {0, 250000};
        FD_ZERO(&reads);
        FD_SET(listener, &reads);
        for (size_t i = 0; i < count; ++i) {
            FD_SET(pending[i].sock, &reads);
            if (pending[i].sock > high)
                high = pending[i].sock;
        }
        if (select((int)high + 1, &reads, NULL, NULL, &wait) < 0) {
#ifndef _WIN32
            if (errno == EINTR)
                continue;
#endif
            break;
        }
        uint64_t now = monotonicMs();
        for (size_t i = count; i > 0; --i) {
            Pending *client = &pending[i - 1];
            if (now - client->started < 3000 &&
                (!FD_ISSET(client->sock, &reads) || !receiveHeader(client)))
                continue;
            lab_close(client->sock);
            --count;
            if (i - 1 != count)
                *client = pending[count];
        }
        if (!FD_ISSET(listener, &reads))
            continue;
        LabSocket sock = accept(listener, NULL, NULL);
        if (sock == LAB_INVALID)
            continue;
#ifdef _WIN32
        DWORD timeout = 3000;
#else
        if (sock >= FD_SETSIZE) {
            lab_close(sock);
            continue;
        }
        struct timeval timeout = {3, 0};
#endif
        (void)setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char *)&timeout, sizeof(timeout));
        if (count == MAX_PENDING) {
            textError(sock, 503, "Too many pending requests");
            lab_close(sock);
            continue;
        }
        pending[count].sock = sock;
        pending[count].started = monotonicMs();
        pending[count++].used = 0;
    }
    while (count)
        lab_close(pending[--count].sock);
}

static void cleanupNetwork(void)
{
#ifdef _WIN32
    WSACleanup();
#endif
}

int main(int argc, char **argv)
{
    LabSocket listener;
    struct sockaddr_in address;
    long port = 8020;
    char *end = NULL;
    if (argc > 2) {
        fputs("Usage: chess_lab_server [port]\n", stderr);
        return 1;
    }
    if (argc == 2) {
        port = strtol(argv[1], &end, 10);
        if (!argv[1][0] || *end || port < 1024 || port > 65535) {
            fputs("Port must be 1024..65535\n", stderr);
            return 1;
        }
    }
#ifdef _WIN32
    {
        WSADATA data;
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
            return 1;
    }
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == LAB_INVALID) {
        fputs("socket failed\n", stderr);
        cleanupNetwork();
        return 1;
    }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons((unsigned short)port);
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) != 0 ||
        listen(listener, 16) != 0) {
        fputs("Cannot listen; port may be busy.\n", stderr);
        lab_close(listener);
        cleanupNetwork();
        return 1;
    }
    printf("Chess C rule lab: http://127.0.0.1:%ld/\n", port);
    fflush(stdout);
    serve(listener);
    lab_close(listener);
    cleanupNetwork();
    return 0;
}
