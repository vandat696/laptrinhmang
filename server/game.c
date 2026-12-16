/*
 * Phu trach: Tran Van Duy.
 *
 * Vien to chuc dung struct, mang va ham C de giu code co the doc.
 * Khi ket thuc tran, ham goi diem va ham truyen ket qua; do la 2 callback
 * C co ban de lien ket voi module account.c va network.c ma khong viet lai
 * logic cung cua cac module do.
 */

#include "server.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_text(char *dest, size_t cap, const char *src)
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

void game_init(ChessGame *game)
{
    if (!game)
        return;
    memset(game, 0, sizeof(*game));
    game->state = GAME_IDLE;
    game->winner = GAME_DRAW;
}

int game_create(ChessGame *game, uint64_t id, uint64_t now, int white_id, int black_id,
                const char *white_name, const char *black_name, const char *white_ip,
                const char *black_ip)
{
    if (!game || white_id == black_id)
        return 0;
    game_init(game);
    game->state = GAME_PLAYING;
    game->id = id;
    game->start_ms = now;
    game->white_id = white_id;
    game->black_id = black_id;
    copy_text(game->white_name, sizeof(game->white_name), white_name);
    copy_text(game->black_name, sizeof(game->black_name), black_name);
    copy_text(game->white_ip, sizeof(game->white_ip), white_ip);
    copy_text(game->black_ip, sizeof(game->black_ip), black_ip);
    chess_init(&game->position);
    chess_record(&game->history, &game->position);
    return 1;
}

int game_is_active(const ChessGame *game)
{
    return game && game->state == GAME_PLAYING;
}

int game_retry_delivery(ChessGame *game, const char *directory, GameSendResult send_result,
                        void *send_context)
{
    if (!game || game->state != GAME_FINISHED)
        return 0;
    if (game->log_saved && game->white_sent && game->black_sent)
        return 1;
    MatchLog *log = malloc(sizeof(*log));
    if (!log)
        return 0;
    log_begin(log, game);
    log_finish(log, game);
    if (!game->log_saved)
        game->log_saved = log_write(log, directory);
    if (send_result && !game->white_sent)
        game->white_sent = send_result(send_context, game->white_id, game, log->text, log->size);
    if (send_result && !game->black_sent)
        game->black_sent = send_result(send_context, game->black_id, game, log->text, log->size);
    free(log);
    return game->log_saved && game->white_sent && game->black_sent;
}

int game_white_delta(int winner)
{
    if (winner == GAME_WIN_WHITE)
        return 3;
    if (winner == GAME_WIN_BLACK)
        return -3;
    return 0;
}

static void finish_game(ChessGame *game, int winner, const char *reason, uint64_t now,
                        GameScoreUpdate score_update, void *score_context,
                        GameSendResult send_result, void *send_context)
{
    if (!game || !game_is_active(game))
        return;
    game->state = GAME_FINISHED;
    game->winner = winner;
    game->end_ms = now;
    copy_text(game->reason, sizeof(game->reason), reason);

    if (score_update && !game->score_applied) {
        int white_delta = game_white_delta(winner);
        int black_delta = -white_delta;
        score_update(score_context, game->white_id, white_delta);
        score_update(score_context, game->black_id, black_delta);
        game->score_applied = 1;
    }
    game_retry_delivery(game, "logs", send_result, send_context);
}

int game_move(ChessGame *game, int player_id, const char *move_text, uint64_t now,
              GameScoreUpdate score_update, void *score_context, GameSendResult send_result,
              void *send_context)
{
    ChessMove move;
    ChessStatus status;
    int expected;

    if (!game || !game_is_active(game) || !move_text)
        return 0;
    expected = game->position.turn == CHESS_WHITE ? game->white_id : game->black_id;
    if (player_id != expected)
        return 0;
    if (!chess_parse_move(move_text, &move))
        return 0;
    if (game->move_count >= GAME_MAX_MOVES)
        return 0;
    if (!chess_play(&game->position, move))
        return 0;
    copy_text(game->moves[game->move_count], GAME_MOVE_SIZE, move_text);
    ++game->move_count;

    chess_record(&game->history, &game->position);
    status = chess_history_status(&game->position, &game->history);
    if (status == CHESS_WHITE_WINS)
        finish_game(game, GAME_WIN_WHITE, "CHECKMATE", now, score_update, score_context,
                    send_result, send_context);
    else if (status == CHESS_BLACK_WINS)
        finish_game(game, GAME_WIN_BLACK, "CHECKMATE", now, score_update, score_context,
                    send_result, send_context);
    else if (status == CHESS_DRAW_STALEMATE)
        finish_game(game, GAME_DRAW, "STALEMATE", now, score_update, score_context, send_result,
                    send_context);
    else if (status == CHESS_DRAW_MATERIAL)
        finish_game(game, GAME_DRAW, "MATERIAL", now, score_update, score_context, send_result,
                    send_context);
    else if (status == CHESS_DRAW_FIVEFOLD)
        finish_game(game, GAME_DRAW, "FIVEFOLD", now, score_update, score_context, send_result,
                    send_context);
    else if (status == CHESS_DRAW_75_MOVES)
        finish_game(game, GAME_DRAW, "SEVENTYFIVE", now, score_update, score_context, send_result,
                    send_context);
    return 1;
}

int game_claim_draw(ChessGame *game, int player_id, uint64_t now, GameScoreUpdate score_update,
                    void *score_context, GameSendResult send_result, void *send_context)
{
    if (!game_is_active(game))
        return 0;
    int expected = game->position.turn == CHESS_WHITE ? game->white_id : game->black_id;
    const char *reason = chess_claim_reason(&game->position, &game->history);
    if (expected != player_id || !reason)
        return 0;
    finish_game(game, GAME_DRAW, reason, now, score_update, score_context, send_result,
                send_context);
    return 1;
}

int game_resign(ChessGame *game, int player_id, uint64_t now, GameScoreUpdate score_update,
                void *score_context, GameSendResult send_result, void *send_context)
{
    int winner;
    if (!game_is_active(game))
        return 0;
    if (player_id == game->white_id)
        winner = GAME_WIN_BLACK;
    else if (player_id == game->black_id)
        winner = GAME_WIN_WHITE;
    else
        return 0;
    finish_game(game, winner, "RESIGNED", now, score_update, score_context, send_result,
                send_context);
    return 1;
}

int game_timeout(ChessGame *game, int timed_out_player_id, uint64_t now,
                 GameScoreUpdate score_update, void *score_context, GameSendResult send_result,
                 void *send_context)
{
    int winner;
    if (!game_is_active(game))
        return 0;
    if (timed_out_player_id == game->white_id)
        winner = GAME_WIN_BLACK;
    else if (timed_out_player_id == game->black_id)
        winner = GAME_WIN_WHITE;
    else
        return 0;
    finish_game(game, winner, "TIMEOUT", now, score_update, score_context, send_result,
                send_context);
    return 1;
}
