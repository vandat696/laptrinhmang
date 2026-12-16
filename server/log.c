/*
 * Phu trach: Tran Van Duy.
 *
 * Log dung FILE/fopen/fwrite/fclose cua Chapter 2.
 * Noi dung duoc giu dang dong van ban theo giong giao thuc cua Chapter 4:
 * MATCH, START, WHITE, BLACK, MOVES, END, RESULT, REASON.
 */

#include "server.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void append_text(MatchLog *log, const char *text)
{
    size_t n;
    if (!log || !text)
        return;
    n = strlen(text);
    if (log->size + n >= sizeof(log->text))
        n = sizeof(log->text) - log->size - 1;
    if (n == 0)
        return;
    memcpy(log->text + log->size, text, n);
    log->size += n;
    log->text[log->size] = '\0';
}

void log_begin(MatchLog *log, const ChessGame *game)
{
    char line[512];
    if (!log)
        return;
    memset(log, 0, sizeof(*log));
    if (!game)
        return;
    log->move_count = game->move_count;
    snprintf(line, sizeof(line), "MATCH %llu\nSTART %llu\n", (unsigned long long)game->id,
             (unsigned long long)(game->start_epoch_ms ? game->start_epoch_ms : game->start_ms));
    append_text(log, line);
    snprintf(line, sizeof(line), "WHITE %s %s\n", game->white_name, game->white_ip);
    append_text(log, line);
    snprintf(line, sizeof(line), "BLACK %s %s\n", game->black_name, game->black_ip);
    append_text(log, line);
    append_text(log, "MOVES\n");
    for (size_t i = 0; i < game->move_count; ++i) {
        snprintf(line, sizeof(line), "%llu. %s\n", (unsigned long long)(i + 1), game->moves[i]);
        append_text(log, line);
    }
}

void log_append_move(MatchLog *log, const char *move_text)
{
    char line[32];
    if (!log || !move_text)
        return;
    ++log->move_count;
    snprintf(line, sizeof(line), "%llu. %s\n", (unsigned long long)log->move_count, move_text);
    append_text(log, line);
}

void log_finish(MatchLog *log, const ChessGame *game)
{
    char line[128];
    if (!log || !game)
        return;
    snprintf(line, sizeof(line), "END %llu\n",
             (unsigned long long)(game->start_epoch_ms
                                      ? game->start_epoch_ms + (game->end_ms - game->start_ms)
                                      : game->end_ms));
    append_text(log, line);
    append_text(log, game->winner == GAME_WIN_WHITE   ? "RESULT 1-0\n"
                     : game->winner == GAME_WIN_BLACK ? "RESULT 0-1\n"
                                                      : "RESULT 1/2-1/2\n");
    snprintf(line, sizeof(line), "REASON %s\n", game->reason);
    append_text(log, line);
}

int log_write(MatchLog *log, const char *directory)
{
    FILE *file;
    char id_text[32];
    unsigned long long match_id = 0;
    if (!log)
        return 0;
    if (sscanf(log->text, "MATCH %31s", id_text) == 1)
        match_id = strtoull(id_text, NULL, 10);
    snprintf(log->path, sizeof(log->path), "%s/match_%llu.log",
             directory && *directory ? directory : ".", match_id);

    file = fopen(log->path, "wb");
    if (!file)
        return 0;
    if (fwrite(log->text, 1, log->size, file) != log->size) {
        fclose(file);
        return 0;
    }
    if (fclose(file) != 0)
        return 0;
    return 1;
}

int log_send(const MatchLog *log, const ChessGame *game, GameSendResult send_result,
             void *send_context)
{
    int sent = 1;
    if (!log || !game)
        return 0;
    if (!send_result)
        return 1;
    if (!send_result(send_context, game->white_id, game, log->text, log->size))
        sent = 0;
    if (!send_result(send_context, game->black_id, game, log->text, log->size))
        sent = 0;
    return sent;
}
