/*
 * Phu trach: Tran Van Duy.
 *
 * room.c updates the scores and prepares each player's result.
 * network.c serves the saved log on a separate HTTP request.
 *
 * The game tracks each callback so retries skip completed work.
 */

#include "server.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copyText(char *dest, size_t cap, const char *src)
{
    if (!dest || cap == 0)
        return;
    dest[0] = '\0';
    if (src) {
        size_t n = strlen(src);
        if (n >= cap)
            n = cap - 1;
        memcpy(dest, src, n);
        dest[n] = '\0';
    }
}

void gameInit(ChessGame *game)
{
    if (!game)
        return;
    memset(game, 0, sizeof(*game));
    game->state = GAME_IDLE;
    game->winner = GAME_DRAW;
}

int gameCreate(ChessGame *game, uint64_t id, uint64_t now, int white_id, int black_id,
                const char *white_name, const char *black_name, const char *white_ip,
                const char *black_ip)
{
    if (!game || white_id == black_id)
        return 0;
    gameInit(game);
    game->state = GAME_PLAYING;
    game->id = id;
    game->start_ms = now;
    game->white_id = white_id;
    game->black_id = black_id;
    copyText(game->white_name, sizeof(game->white_name), white_name);
    copyText(game->black_name, sizeof(game->black_name), black_name);
    copyText(game->white_ip, sizeof(game->white_ip), white_ip);
    copyText(game->black_ip, sizeof(game->black_ip), black_ip);
    chessInit(&game->position);
    chessRecord(&game->history, &game->position);
    return 1;
}

int gameIsActive(const ChessGame *game)
{
    return game && game->state == GAME_PLAYING;
}

int gamePrepareResults(ChessGame *game, const char *directory, GamePrepareResult prepareResult,
                        void *result_context)
{
    if (!game || game->state != GAME_FINISHED)
        return 0;
    if (game->log_saved && game->white_result_ready && game->black_result_ready)
        return 1;
    MatchLog *log = malloc(sizeof(*log));
    if (!log)
        return 0;
    logBegin(log, game);
    logFinish(log, game);
    if (!game->log_saved)
        game->log_saved = logWrite(log, directory);
    if (prepareResult && !game->white_result_ready)
        game->white_result_ready =
            prepareResult(result_context, game->white_id, game, log->text, log->size);
    if (prepareResult && !game->black_result_ready)
        game->black_result_ready =
            prepareResult(result_context, game->black_id, game, log->text, log->size);
    free(log);
    return game->log_saved && game->white_result_ready && game->black_result_ready;
}

int gameWhiteDelta(int winner)
{
    if (winner == GAME_WIN_WHITE)
        return 3;
    if (winner == GAME_WIN_BLACK)
        return -3;
    return 0;
}

static void finishGame(ChessGame *game, int winner, const char *reason, uint64_t now,
                        GameScoreUpdate scoreUpdate, void *score_context,
                        GamePrepareResult prepareResult, void *result_context)
{
    if (!game || !gameIsActive(game))
        return;
    game->state = GAME_FINISHED;
    game->winner = winner;
    game->end_ms = now;
    copyText(game->reason, sizeof(game->reason), reason);

    if (scoreUpdate && !game->score_applied) {
        int white_delta = gameWhiteDelta(winner);
        int black_delta = -white_delta;
        scoreUpdate(score_context, game->white_id, white_delta);
        scoreUpdate(score_context, game->black_id, black_delta);
        game->score_applied = 1;
    }
    gamePrepareResults(game, "logs", prepareResult, result_context);
}

int gameMove(ChessGame *game, int player_id, const char *move_text, uint64_t now,
              GameScoreUpdate scoreUpdate, void *score_context, GamePrepareResult prepareResult,
              void *result_context)
{
    ChessMove move;
    ChessStatus status;
    int expected;

    if (!game || !gameIsActive(game) || !move_text)
        return 0;
    expected = game->position.turn == CHESS_WHITE ? game->white_id : game->black_id;
    if (player_id != expected)
        return 0;
    if (!chessParseMove(move_text, &move))
        return 0;
    if (game->move_count >= GAME_MAX_MOVES)
        return 0;
    ChessPosition before = game->position;
    if (!chessPlay(&game->position, move))
        return 0;
    chessSan(&before, move, &game->position, game->san[game->move_count]);
    copyText(game->moves[game->move_count], GAME_MOVE_SIZE, move_text);
    ++game->move_count;

    chessRecord(&game->history, &game->position);
    status = chessHistoryStatus(&game->position, &game->history);
    if (status == CHESS_WHITE_WINS)
        finishGame(game, GAME_WIN_WHITE, "CHECKMATE", now, scoreUpdate, score_context,
                    prepareResult, result_context);
    else if (status == CHESS_BLACK_WINS)
        finishGame(game, GAME_WIN_BLACK, "CHECKMATE", now, scoreUpdate, score_context,
                    prepareResult, result_context);
    else if (status == CHESS_DRAW_STALEMATE)
        finishGame(game, GAME_DRAW, "STALEMATE", now, scoreUpdate, score_context, prepareResult,
                    result_context);
    else if (status == CHESS_DRAW_MATERIAL)
        finishGame(game, GAME_DRAW, "MATERIAL", now, scoreUpdate, score_context, prepareResult,
                    result_context);
    else if (status == CHESS_DRAW_FIVEFOLD)
        finishGame(game, GAME_DRAW, "FIVEFOLD", now, scoreUpdate, score_context, prepareResult,
                    result_context);
    else if (status == CHESS_DRAW_75_MOVES)
        finishGame(game, GAME_DRAW, "SEVENTYFIVE", now, scoreUpdate, score_context, prepareResult,
                    result_context);
    return 1;
}

int gameClaimDraw(ChessGame *game, int player_id, uint64_t now, GameScoreUpdate scoreUpdate,
                    void *score_context, GamePrepareResult prepareResult, void *result_context)
{
    if (!gameIsActive(game))
        return 0;
    int expected = game->position.turn == CHESS_WHITE ? game->white_id : game->black_id;
    const char *reason = chessClaimReason(&game->position, &game->history);
    if (expected != player_id || !reason)
        return 0;
    finishGame(game, GAME_DRAW, reason, now, scoreUpdate, score_context, prepareResult,
                result_context);
    return 1;
}

int gameResign(ChessGame *game, int player_id, uint64_t now, GameScoreUpdate scoreUpdate,
                void *score_context, GamePrepareResult prepareResult, void *result_context)
{
    int winner;
    if (!gameIsActive(game))
        return 0;
    if (player_id == game->white_id)
        winner = GAME_WIN_BLACK;
    else if (player_id == game->black_id)
        winner = GAME_WIN_WHITE;
    else
        return 0;
    finishGame(game, winner, "RESIGNED", now, scoreUpdate, score_context, prepareResult,
                result_context);
    return 1;
}

int gameTimeout(ChessGame *game, int timed_out_player_id, uint64_t now,
                 GameScoreUpdate scoreUpdate, void *score_context, GamePrepareResult prepareResult,
                 void *result_context)
{
    int winner;
    if (!gameIsActive(game))
        return 0;
    if (timed_out_player_id == game->white_id)
        winner = GAME_WIN_BLACK;
    else if (timed_out_player_id == game->black_id)
        winner = GAME_WIN_WHITE;
    else
        return 0;
    finishGame(game, winner, "TIMEOUT", now, scoreUpdate, score_context, prepareResult,
                result_context);
    return 1;
}
