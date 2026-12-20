/*
 * Phu trach: Tran Van Duy.
 *
 * Log dung FILE/fopen/fwrite/fclose cua Chapter 2.
 * Noi dung duoc giu dang dong van ban theo giong giao thuc cua Chapter 4:
 * WHITE, BLACK, TIME_ZONE, START_TIME, END_TIME, MOVES, RESULT, REASON.
 */

#include "server.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void appendText(MatchLog *log, const char *text)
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

static void appendTimes(MatchLog *log, const ChessGame *game)
{
    char line[128];
    uint64_t end_ms = game->start_epoch_ms
                          ? game->start_epoch_ms + (game->end_ms - game->start_ms)
                          : game->end_ms;
    uint64_t start_ms = game->start_epoch_ms ? game->start_epoch_ms : game->start_ms;
    time_t start = (time_t)(start_ms / 1000 + 7 * 3600);
    time_t end = (time_t)(end_ms / 1000 + 7 * 3600);
    char start_text[32], end_text[32];
    struct tm *date = gmtime(&start);
    if (!date || !strftime(start_text, sizeof(start_text), "%Y-%m-%d %H:%M:%S", date))
        return;
    date = gmtime(&end);
    if (!date || !strftime(end_text, sizeof(end_text), "%Y-%m-%d %H:%M:%S", date))
        return;
    snprintf(line, sizeof(line), "TIME_ZONE UTC+07:00\nSTART_TIME %s\nEND_TIME   %s\n",
             start_text, end_text);
    appendText(log, line);
}

void logBegin(MatchLog *log, const ChessGame *game)
{
    char line[512];
    if (!log)
        return;
    memset(log, 0, sizeof(*log));
    if (!game)
        return;
    log->id = game->id;
    snprintf(line, sizeof(line), "WHITE %s %s\n", game->white_name, game->white_ip);
    appendText(log, line);
    snprintf(line, sizeof(line), "BLACK %s %s\n", game->black_name, game->black_ip);
    appendText(log, line);
    appendTimes(log, game);
    appendText(log, "MOVES\n");
    for (size_t i = 0; i < game->move_count; i += 2) {
        const char *black = i + 1 < game->move_count ? game->san[i + 1] : "";
        snprintf(line, sizeof(line), "%zu. %s%s%s\n", i / 2 + 1,
                 game->san[i], *black ? " " : "", black);
        appendText(log, line);
    }
}

void logFinish(MatchLog *log, const ChessGame *game)
{
    char line[128];
    if (!log || !game)
        return;
    appendText(log, game->winner == GAME_WIN_WHITE   ? "RESULT 1-0\n"
                     : game->winner == GAME_WIN_BLACK ? "RESULT 0-1\n"
                                                      : "RESULT 1/2-1/2\n");
    snprintf(line, sizeof(line), "REASON %s\n", game->reason);
    appendText(log, line);
}

int logWrite(MatchLog *log, const char *directory)
{
    FILE *file;
    if (!log)
        return 0;
    snprintf(log->path, sizeof(log->path), "%s/match_%llu.log",
             directory && *directory ? directory : ".", (unsigned long long)log->id);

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
