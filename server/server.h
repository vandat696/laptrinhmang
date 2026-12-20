#ifndef CHESS_SERVER_H
#define CHESS_SERVER_H

/*
 * Tong hop: Van Thanh Dat; ca nhom thong nhat truoc khi thay doi.
 * Khai bao chung cho may chu, phien, van dau, ket qua va file log.
 */

#include "chess.h"
#include "lobby.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* From the initial board at most 16*6 pawn moves and 30 captures
 * reset the 150-ply counter. One more interval covers the final draw. */
#define GAME_MAX_MOVES ((16 * 6 + 30 + 1) * 150)
#define GAME_MOVE_SIZE 6
#define GAME_NAME_SIZE 32
#define GAME_IP_SIZE 64
#define GAME_REASON_SIZE 24
#define GAME_LOG_SIZE (GAME_MAX_MOVES * (SAN_SIZE + 3) + 1024)
#define GAME_LOG_PATH_SIZE 260

typedef enum { GAME_PLAYING = 0, GAME_FINISHED = 1, GAME_IDLE = 2 } GameState;

typedef enum { GAME_WIN_WHITE = 1, GAME_DRAW = 0, GAME_WIN_BLACK = -1 } GameWinner;

typedef struct {
    uint64_t id;
    uint64_t start_ms;
    uint64_t end_ms;
    int white_id;
    int black_id;
    char white_name[GAME_NAME_SIZE];
    char black_name[GAME_NAME_SIZE];
    char white_ip[GAME_IP_SIZE];
    char black_ip[GAME_IP_SIZE];
    ChessPosition position;
    ChessHistory history;
    char moves[GAME_MAX_MOVES][GAME_MOVE_SIZE];
    char san[GAME_MAX_MOVES][SAN_SIZE];
    size_t move_count;
    int state;
    int winner;
    char reason[GAME_REASON_SIZE];
    int score_applied;
    int log_saved;
    /* Result callbacks completed locally. HTTP downloads are independent. */
    int white_result_ready, black_result_ready;
    uint64_t start_epoch_ms; /* optional wall time for the log only */
} ChessGame;

typedef struct {
    uint64_t id;
    char text[GAME_LOG_SIZE];
    size_t size;
    char path[GAME_LOG_PATH_SIZE];
} MatchLog;

typedef void (*GameScoreUpdate)(void *context, int player_id, int delta);
typedef int (*GamePrepareResult)(void *context, int player_id, const ChessGame *game,
                              const char *log_text, size_t log_size);

int gameWhiteDelta(int winner);
void gameInit(ChessGame *game);
int gameCreate(ChessGame *game, uint64_t id, uint64_t now, int white_id, int black_id,
                const char *white_name, const char *black_name, const char *white_ip,
                const char *black_ip);
int gameIsActive(const ChessGame *game);
int gameMove(ChessGame *game, int player_id, const char *move_text, uint64_t now,
              GameScoreUpdate scoreUpdate, void *score_context, GamePrepareResult prepareResult,
              void *result_context);
int gameClaimDraw(ChessGame *game, int player_id, uint64_t now, GameScoreUpdate scoreUpdate,
                    void *score_context, GamePrepareResult prepareResult, void *result_context);
int gameResign(ChessGame *game, int player_id, uint64_t now, GameScoreUpdate scoreUpdate,
                void *score_context, GamePrepareResult prepareResult, void *result_context);
int gameTimeout(ChessGame *game, int timed_out_player_id, uint64_t now,
                 GameScoreUpdate scoreUpdate, void *score_context, GamePrepareResult prepareResult,
                 void *result_context);

/* Retry only failed outputs. State and scores remain final. */
int gamePrepareResults(ChessGame *game, const char *directory, GamePrepareResult prepareResult,
                        void *result_context);

void logBegin(MatchLog *log, const ChessGame *game);
void logFinish(MatchLog *log, const ChessGame *game);
int logWrite(MatchLog *log, const char *directory);

/* Sessions and online games */
#define ROOM_SIZE 16

typedef struct {
    ChessGame game;
    uint64_t duration, remaining[2], updated;
    int readers, before[2], after[2];
    char log[GAME_LOG_SIZE];
} RoomMatch;

typedef struct {
    char key[33], ip[GAME_IP_SIZE];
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

RoomSession *roomPlayer(int id);
void roomLeave(RoomSession *session, uint64_t now);
LobbyResult roomAction(RoomSession *session, const char *action, uint64_t id, uint64_t duration,
                        uint64_t now);
size_t roomList(RoomSession *session, LobbyPlayer *ready, LobbyInvite *invites, size_t *count,
                 uint64_t now);
const char *roomMove(RoomSession *session, const char *action, const char *move, uint64_t now);
void roomTick(uint64_t now);
int roomFull(void);
RoomSession *roomFind(const char *key, uint64_t now);
RoomSession *roomOpen(const char *key, const char *name, const char *ip, int points, uint64_t now);
void refreshAccounts(RoomSession sessions[], LobbyPlayer players[]);

/* HTTP and JSON */
typedef struct {
    const ChessPosition *position;
    const ChessHistory *history;
    char (*moves)[GAME_MOVE_SIZE];
    char (*san)[SAN_SIZE];
    size_t played;
    uint64_t id, duration, white_ms, black_ms;
    int start_turn, ended, winner;
    const char *reason;
} GameView;

int append(char *out, size_t cap, size_t *used, const char *format, ...);
int checkedKing(const ChessPosition *position);
int appendLegal(char *out, size_t cap, size_t *used, const ChessPosition *position, int ended);
int gameJson(const GameView *view, const char *error, char *out, size_t cap);
int appendSan(char *out, size_t cap, size_t *used, char san[][SAN_SIZE], size_t count);
int queryValue(const char *query, const char *key, char *out, size_t capacity);
int unsignedValue(const char *text, uint64_t *out);
int roomJson(RoomSession *session, LobbyResult result, uint64_t now, char *out, size_t cap);
int matchJson(RoomMatch *match, int inline_log, const char *error, char *out, size_t cap);

int accountsLoad(void);
int historyReadLog(FILE *file, uint64_t id, const char *name);
int historyJson(const char *name, uint64_t id, uint64_t offset, char *out, size_t cap);
int accountsFlush(void);
int appendStandings(char *json, size_t cap);
int authenticate(int signup, char *body, const char *ip, uint64_t now, char *json, size_t cap);
int serverRun(const char *address, int port);
#endif /* CHESS_SERVER_H */
