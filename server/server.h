#ifndef CHESS_SERVER_H
#define CHESS_SERVER_H

/*
 * Tong hop: Van Thanh Dat; ca nhom thong nhat truoc khi thay doi.
 * Cac phan duoi day la API duoc Tran Van Duy phu trach cho vong doi
 * tran dau, ket qua va file log.
 */

#include "minh.h"
#include <stddef.h>
#include <stdint.h>

/* From the initial board at most 16*6 pawn moves and 30 captures
 * reset the 150-ply counter. One more interval covers the final draw. */
#define GAME_MAX_MOVES ((16 * 6 + 30 + 1) * 150)
#define GAME_MOVE_SIZE 6
#define GAME_NAME_SIZE 32
#define GAME_IP_SIZE 64
#define GAME_REASON_SIZE 24
#define GAME_LOG_SIZE (GAME_MAX_MOVES * 13 + 1024)
#define GAME_LOG_PATH_SIZE 260

typedef enum {
    GAME_PLAYING = 0,
    GAME_FINISHED = 1,
    GAME_IDLE = 2
} GameState;

typedef enum {
    GAME_WIN_WHITE = 1,
    GAME_DRAW = 0,
    GAME_WIN_BLACK = -1
} GameWinner;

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
    size_t move_count;
    int state;
    int winner;
    char reason[GAME_REASON_SIZE];
    int score_applied;
    int log_saved, white_sent, black_sent;
    uint64_t start_epoch_ms; /* optional wall time for the log only */
} ChessGame;

typedef struct {
    char text[GAME_LOG_SIZE];
    size_t size;
    size_t move_count;
    char path[GAME_LOG_PATH_SIZE];
} MatchLog;

typedef void (*GameScoreUpdate)(void *context, int player_id, int delta);
typedef int (*GameSendResult)(void *context, int player_id,
                              const ChessGame *game,
                              const char *log_text, size_t log_size);

void game_init(ChessGame *game);
int game_create(ChessGame *game, uint64_t id, uint64_t now,
                int white_id, int black_id,
                const char *white_name, const char *black_name,
                const char *white_ip, const char *black_ip);
int game_is_active(const ChessGame *game);
int game_move(ChessGame *game, int player_id, const char *move_text,
              uint64_t now, GameScoreUpdate score_update, void *score_context,
              GameSendResult send_result, void *send_context);
int game_claim_draw(ChessGame *game, int player_id, uint64_t now,
                    GameScoreUpdate score_update, void *score_context,
                    GameSendResult send_result, void *send_context);
int game_resign(ChessGame *game, int player_id, uint64_t now,
                GameScoreUpdate score_update, void *score_context,
                GameSendResult send_result, void *send_context);
int game_timeout(ChessGame *game, int timed_out_player_id, uint64_t now,
                 GameScoreUpdate score_update, void *score_context,
                 GameSendResult send_result, void *send_context);

/* Retry only failed outputs. State and scores remain final. */
int game_retry_delivery(ChessGame *game, const char *directory,
                        GameSendResult send_result, void *send_context);

void log_begin(MatchLog *log, const ChessGame *game);
void log_append_move(MatchLog *log, const char *move_text);
void log_finish(MatchLog *log, const ChessGame *game);
int log_write(MatchLog *log, const char *directory);
int log_send(const MatchLog *log, const ChessGame *game,
             GameSendResult send_result, void *send_context);

#endif /* CHESS_SERVER_H */
