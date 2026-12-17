/* Đọc log đã lưu. Chỉ hai tài khoản tham gia được xem lại trận. */
#define _POSIX_C_SOURCE 200809L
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

static int readRecord(FILE *file, Record *r, const char *name, char *out, size_t cap)
{
    unsigned long long id;
    if (fscanf(file, "MATCH %llu START %llu WHITE %31s %*63s BLACK %31s %*63s ",
               &id, &r->start, r->white, r->black) != 4 || id != r->id ||
        (strcmp(name, r->white) && strcmp(name, r->black)) ||
        !safeName(r->white) || !safeName(r->black))
        return 0;

    char line[128], result[16];
    if (!fgets(line, sizeof(line), file) || strcmp(line, "MOVES\n"))
        return 0;
    ChessPosition position;
    static char san[GAME_MAX_MOVES][SAN_SIZE];
    size_t used = 0;
    if (out) {
        chessInit(&position);
        if (!append(out, cap, &used, "{\"initial\":\"%.64s\",\"steps\":[", position.board))
            return 0;
    }
    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, "END %llu", &r->end) == 1)
            break;
        int number;
        char text[8], extra;
        ChessMove move;
        if (sscanf(line, "%d. %7s %c", &number, text, &extra) != 2 ||
            number != ++r->count || number > GAME_MAX_MOVES || !chessParseMove(text, &move))
            return 0;
        if (!out)
            continue;
        /* Chỉ gửi các ô thay đổi, kể cả nhập thành và bắt tốt qua đường. */
        ChessPosition before = position;
        if (!chessPlay(&position, move) ||
            !append(out, cap, &used, "%s[\"%s\"", number == 1 ? "" : ",", text))
            return 0;
        chessSan(&before, move, &position, san[number - 1]);
        for (int i = 0; i < 64; ++i)
            if (before.board[i] != position.board[i] &&
                !append(out, cap, &used, ",%d,\"%c\"", i, position.board[i]))
                return 0;
        if (!append(out, cap, &used, "]"))
            return 0;
    }
    if (!r->end || r->end < r->start ||
        fscanf(file, "RESULT %15s REASON %23[A-Z0-9_]", result, r->reason) != 2)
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
