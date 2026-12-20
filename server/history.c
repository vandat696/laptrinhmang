/* Đọc log đã lưu. Chỉ hai tài khoản tham gia được xem lại trận. */
#define _GNU_SOURCE
#include <time.h>
#include "server.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned long long id, start, end;
    char white[32], black[32], reason[24];
    int count, winner;
} Record;

static int safeName(const char *s)
{
    for (; *s; ++s)
        if ((unsigned char)*s < 32 || *s == '"' || *s == '\\')
            return 0;
    return 1;
}

/* Match SAN against legal moves, including castling and promotion. */
static int resolveSan(const ChessPosition *position, const char *text, ChessMove *move)
{
    ChessMove legal[256];
    size_t count = chessLegalMoves(position, legal, 256);
    if (count > 256)
        return 0;
    size_t end = strcspn(text, "=+#");
    if (end < 2)
        return 0;
    for (size_t i = 0; i < count; ++i) {
        int to = legal[i].to;
        if (*text != 'O' && (text[end - 2] != 'a' + to % 8 || text[end - 1] != '1' + to / 8))
            continue;
        ChessPosition after = *position;
        char san[SAN_SIZE];
        if (!chessPlay(&after, legal[i]))
            continue;
        chessSan(position, legal[i], &after, san);
        if (!strcmp(text, san)) {
            *move = legal[i];
            return 1;
        }
    }
    return 0;
}

static int vietnamTime(const char *text, unsigned long long *ms)
{
    struct tm date = {0};
    char *end = strptime(text, "%Y-%m-%d %H:%M:%S", &date);
    if (!end || *end)
        return 0;
    time_t utc = timegm(&date) - 7 * 3600;
    if (utc < 0)
        return 0;
    *ms = (unsigned long long)utc * 1000;
    return 1;
}

static int readTimes(FILE *file, Record *r)
{
    char start[32], end[32];
    return fscanf(file, " START_TIME %31[^\r\n] END_TIME %31[^\r\n] ",
                  start, end) == 2 &&
           vietnamTime(start, &r->start) && vietnamTime(end, &r->end);
}

static int readRecord(FILE *file, Record *r, const char *name, char *out, size_t cap)
{
    unsigned long long id;
    int old = fscanf(file, "MATCH %llu START %llu ", &id, &r->start);
    if ((old && (old != 2 || id != r->id)) ||
        fscanf(file, "WHITE %31s %*63s BLACK %31s %*63s ", r->white, r->black) != 2 ||
        (strcmp(name, r->white) && strcmp(name, r->black)) ||
        !safeName(r->white) || !safeName(r->black))
        return 0;

    char line[128], result[16];
    if (!fgets(line, sizeof(line), file))
        return 0;
    int headerTimes = !old && !strcmp(line, "TIME_ZONE UTC+07:00\n");
    if (headerTimes && (!readTimes(file, r) || !fgets(line, sizeof(line), file)))
        return 0;
    if (strcmp(line, "MOVES\n"))
        return 0;
    ChessPosition position;
    static char san[GAME_MAX_MOVES][SAN_SIZE];
    size_t used = 0;
    if (out) {
        chessInit(&position);
        if (!append(out, cap, &used, "{\"initial\":\"%.64s\",\"steps\":[", position.board))
            return 0;
    }
    int legacy = 0;
    while (fgets(line, sizeof(line), file)) {
        if ((old && sscanf(line, "END %llu", &r->end) == 1) ||
            (!old && sscanf(line, "RESULT %15s", result) == 1))
            break;
        int number;
        char tokens[2][SAN_SIZE], extra;
        int fields = sscanf(line, "%d. %11s %11s %c", &number, tokens[0], tokens[1], &extra);
        if (fields < 2 || fields > 3 || r->count + fields - 1 > GAME_MAX_MOVES)
            return 0;
        ChessMove move;
        if (!r->count)
            legacy = chessParseMove(tokens[0], &move);
        if (legacy) {
            if (number != r->count + 1 || fields != 2 || !chessParseMove(tokens[0], &move))
                return 0;
        } else if (r->count % 2 || number != r->count / 2 + 1) {
            return 0;
        }
        for (int k = 0; k < fields - 1; ++k) {
            int index = r->count++;
            if (!out)
                continue;
            if (!legacy && !resolveSan(&position, tokens[k], &move))
                return 0;
            ChessPosition before = position;
            if (!chessPlay(&position, move))
                return 0;
            char coord[] = {'a' + move.from % 8, '1' + move.from / 8,
                            'a' + move.to % 8, '1' + move.to / 8, move.promotion, 0};
            if (!append(out, cap, &used, "%s[\"%s\"", index ? "," : "", coord))
                return 0;
            chessSan(&before, move, &position, san[index]);
            for (int i = 0; i < 64; ++i)
                if (before.board[i] != position.board[i] &&
                    !append(out, cap, &used, ",%d,\"%c\"", i, position.board[i]))
                    return 0;
            if (!append(out, cap, &used, "]"))
                return 0;
        }
    }
    if (feof(file) || ferror(file))
        return 0;
    if (old) {
        if (!r->end || fscanf(file, "RESULT %15s ", result) != 1)
            return 0;
    }
    if (fscanf(file, "REASON %23[A-Z0-9_] ", r->reason) != 1)
        return 0;
    /* Earlier logs put the Vietnam time block after REASON. */
    if (!old && !headerTimes &&
        (!fgets(line, sizeof(line), file) || strcmp(line, "TIME_ZONE UTC+07:00\n") ||
         !readTimes(file, r)))
        return 0;
    if (r->end < r->start)
        return 0;
    if (!strcmp(result, "1-0"))
        r->winner = 1;
    else if (!strcmp(result, "0-1"))
        r->winner = -1;
    else if (strcmp(result, "1/2-1/2"))
        return 0;
    return !out || (append(out, cap, &used, "]") &&
                    appendSan(out, cap, &used, san, r->count) &&
                    append(out, cap, &used, "}"));
}

int historyReadLog(FILE *file, uint64_t id, const char *name)
{
    Record record = {.id = id};
    return readRecord(file, &record, name, NULL, 0);
}

static int newestFirst(const void *a, const void *b)
{
    const Record *x = a, *y = b;
    if (x->end != y->end)
        return x->end < y->end ? 1 : -1;
    return (x->id < y->id) - (x->id > y->id);
}

int historyJson(const char *name, uint64_t id, uint64_t offset, char *out, size_t cap)
{
    char path[96];
    if (id) {
        Record record = {.id = id};
        snprintf(path, sizeof(path), "logs/match_%llu.log", record.id);
        FILE *file = fopen(path, "r");
        if (!file)
            return 404;
        int ok = readRecord(file, &record, name, out, cap);
        fclose(file);
        return ok ? 200 : 404;
    }
    DIR *dir = opendir("logs");
    if (!dir)
        return 500;
    struct dirent *entry;
    Record *rows = NULL;
    size_t count = 0, used = 0;
    while ((entry = readdir(dir))) {
        Record record = {0};
        int length = 0;
        if (sscanf(entry->d_name, "match_%llu.log%n", &record.id, &length) != 1 ||
            !length || entry->d_name[length] || !record.id)
            continue;
        snprintf(path, sizeof(path), "logs/match_%llu.log", record.id);
        FILE *file = fopen(path, "r");
        if (!file)
            continue;
        int ok = readRecord(file, &record, name, NULL, 0);
        fclose(file);
        if (!ok)
            continue;
        if (count % 32 == 0) {
            Record *more = realloc(rows, (count + 32) * sizeof(*rows));
            if (!more) {
                free(rows);
                closedir(dir);
                return 500;
            }
            rows = more;
        }
        rows[count++] = record;
    }
    closedir(dir);
    if (count > 1)
        qsort(rows, count, sizeof(*rows), newestFirst);
    int ok = append(out, cap, &used, "{\"total\":%zu,\"games\":[", count);
    for (size_t i = offset; ok && i < count && i - offset < 20; ++i) {
        Record *r = &rows[i];
        ok = append(out, cap, &used,
                    "%s{\"id\":\"%llu\",\"white\":\"%s\",\"black\":\"%s\","
                    "\"start\":%llu,\"end\":%llu,\"winner\":%d,\"reason\":\"%s\",\"count\":%d}",
                    i == offset ? "" : ",", r->id, r->white, r->black, r->start, r->end,
                    r->winner, r->reason, r->count);
    }
    free(rows);
    return ok && append(out, cap, &used, "]}") ? 200 : 500;
}
