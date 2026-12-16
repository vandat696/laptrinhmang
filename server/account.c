/* Đạt - dữ liệu tài khoản dùng chung cho tất cả phiên trong vòng lặp select. */
#include "server.h"
#include <crypt.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <wchar.h>
#include <wctype.h>

#define DB "data/accounts.txt"
#define MAX_USERS 1024

typedef struct {
    char name[GAME_NAME_SIZE], hash[CRYPT_OUTPUT_SIZE];
    int score;
    LobbyPlayer *player;
} Account;

static Account users[MAX_USERS];
static Account *standings[MAX_USERS];
static int count, dirty;

static Account *lookup(const char *name)
{
    for (int i = 0; i < count; ++i)
        if (!strcmp(users[i].name, name))
            return &users[i];
    return NULL;
}

/* Đếm ký tự UTF-8, đồng thời giới hạn số byte của trường tên trong game.c. */
static int validName(const char *s)
{
    mbstate_t state = {0};
    int n = 0;
    size_t left = strlen(s);
    if (left >= GAME_NAME_SIZE)
        return 0;
    while (left) {
        wchar_t ch;
        size_t len = mbrtowc(&ch, s, left, &state);
        if (len > left || (!iswalnum(ch) && ch != '_' && ch != '-'))
            return 0;
        s += len;
        left -= len;
        ++n;
    }
    return n >= 3 && n <= 24;
}

int accountsLoad(void)
{
    FILE *file = fopen(DB, "r");
    if (!file)
        return errno == ENOENT;
    char line[1024];
    while (fgets(line, sizeof(line), file)) {
        char *name = strtok(line, "\t");
        char *hash = strtok(NULL, "\t");
        char *points = strtok(NULL, "\r\n");
        int score;
        char extra;
        if (!name || !hash || !points || !validName(name) || lookup(name) ||
            strlen(hash) >= CRYPT_OUTPUT_SIZE || strncmp(hash, "$y$", 3) ||
            sscanf(points, "%d%c", &score, &extra) != 1 || count == MAX_USERS) {
            fclose(file);
            return 0;
        }
        Account *a = &users[count++];
        strcpy(a->name, name);
        strcpy(a->hash, hash);
        a->score = score;
    }
    int ok = !ferror(file);
    fclose(file);
    return ok;
}

/* Chỉ thay file cũ khi đã ghi đủ điểm của cả hai người. */
int accountsFlush(void)
{
    if (!dirty)
        return 1;
    FILE *file = fopen(DB ".tmp", "w");
    if (!file)
        return 0;
    for (int i = 0; i < count; ++i)
        fprintf(file, "%s\t%s\t%d\n", users[i].name, users[i].hash, users[i].score);
    int error = ferror(file);
    if (fclose(file) || error || rename(DB ".tmp", DB))
        return 0;
    dirty = 0;
    return 1;
}

static int compareRanks(const void *left, const void *right)
{
    const Account *a = *(Account *const *)left;
    const Account *b = *(Account *const *)right;
    if (a->score != b->score)
        return a->score > b->score ? -1 : 1;
    /* Các tài khoản trong users được lưu theo thứ tự đăng ký. */
    return (a > b) - (a < b);
}

int appendStandings(char *json, size_t cap)
{
    size_t used = strlen(json) - 1;
    if (!append(json, cap, &used, ",\"standings\":["))
        return 0;
    for (int i = 0; i < count; ++i) {
        const Account *a = standings[i];
        if (!append(json, cap, &used,
                    "%s{\"name\":\"%s\",\"rank\":%d,\"score\":%d,\"online\":%s}",
                    i ? "," : "", a->name, i + 1, a->score, a->player ? "true" : "false"))
            return 0;
    }
    return append(json, cap, &used, "]}");
}

/* game.c gọi cập nhật điểm hai lần. Vòng lặp chính lưu sau khi xử lý xong lệnh. */
void refreshAccounts(RoomSession sessions[], LobbyPlayer players[])
{
    for (int i = 0; i < count; ++i) {
        users[i].player = NULL;
        standings[i] = &users[i];
    }
    for (int i = 0; i < ROOM_SIZE; ++i) {
        if (!players[i].online)
            continue;
        Account *a = lookup(players[i].name);
        a->player = &players[i];
        if (a->score != sessions[i].score) {
            a->score = sessions[i].score;
            dirty = 1;
        }
    }
    /* Tính cả tài khoản offline. Đồng điểm thì ưu tiên đăng ký trước. */
    qsort(standings, count, sizeof(*standings), compareRanks);
    for (int i = 0; i < count; ++i) {
        if (standings[i]->player)
            standings[i]->player->rank = i + 1;
    }
}

/* POST chứa tên, một ký tự xuống dòng và mật khẩu. Không đưa mật khẩu vào URL. */
int authenticate(int signup, char *body, const char *ip, uint64_t now, char *json, size_t cap)
{
    char *password = strchr(body, '\n');
    if (!password)
        return 400;
    *password++ = '\0';
    if (!validName(body) || strlen(password) < 6 || strlen(password) > 128 ||
        strpbrk(password, "\r\n"))
        return 400;

    Account *a = lookup(body);
    if (signup && a)
        return 409;
    if ((signup && count == MAX_USERS) || roomFull())
        return 503;
    if (!signup && !a)
        return 401;

    /* libcrypt tự sinh salt ngẫu nhiên cho yescrypt. */
    char *salt = signup ? crypt_gensalt("$y$", 0, NULL, 0) : a->hash;
    char *hash = salt ? crypt(password, salt) : NULL;
    if (!hash || hash[0] == '*')
        return 500;
    if (!signup && strcmp(hash, a->hash))
        return 401;
    if (!signup && a->player)
        return 409;

    unsigned char random[16];
    char key[33];
    if (getrandom(random, sizeof(random), 0) != sizeof(random))
        return 500;
    for (int i = 0; i < 16; ++i)
        snprintf(key + 2 * i, 3, "%02x", random[i]);

    if (signup) {
        a = &users[count++];
        *a = (Account){0};
        strcpy(a->name, body);
        strcpy(a->hash, hash);
        dirty = 1;
        if (!accountsFlush()) {
            --count;
            return 500;
        }
    }
    RoomSession *session = roomOpen(key, a->name, ip, a->score, now);
    if (!session)
        return 503;
    snprintf(json, cap, "{\"key\":\"%s\",\"self\":{\"id\":%d,\"name\":\"%s\","
                        "\"score\":%d,\"rank\":%d}}",
             key, session->player->id, a->name, a->score, session->player->rank);
    return 200;
}
