/* Đạt - TCP không chặn, một vòng select cho cả đọc và ghi. */
#define _POSIX_C_SOURCE 200809L
#include "server.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define MAX_CLIENTS 128
#define INPUT_SIZE 16384
#define OUTPUT_SIZE (1024 * 1024)
#define MATCH_DURATION_MS (5 * 60 * 1000)

typedef struct {
    int fd, closing;
    char ip[INET_ADDRSTRLEN];
    char input[INPUT_SIZE + 1];
    size_t received;
    char *output;
    size_t length, sent;
    FILE *log_file;
    size_t log_left;
    uint64_t last_io;
} Client;

static Client clients[MAX_CLIENTS];
static volatile sig_atomic_t stop;

static void shutdownRequested(int sig)
{
    (void)sig;
    stop = 1;
}

static uint64_t nowMs(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static int nonblocking(int fd)
{
    return fd >= 0 && fd < FD_SETSIZE && fcntl(fd, F_SETFL, O_NONBLOCK) == 0;
}

static int listenTcp(const char *ip, int port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    struct sockaddr_in addr = {.sin_family = AF_INET, .sin_port = htons(port)};
    if (inet_pton(AF_INET, ip, &addr.sin_addr) != 1) {
        errno = EINVAL;
        close(fd);
        return -1;
    }
    if (!nonblocking(fd) || bind(fd, (struct sockaddr *)&addr, sizeof(addr)) || listen(fd, 64)) {
        close(fd);
        return -1;
    }
    return fd;
}

static void acceptClient(int listener)
{
    struct sockaddr_in addr;
    socklen_t size = sizeof(addr);
    int fd = accept(listener, (struct sockaddr *)&addr, &size);
    if (fd < 0)
        return;
    if (nonblocking(fd)) {
        for (int i = 0; i < MAX_CLIENTS; ++i) {
            Client *c = &clients[i];
            if (c->fd >= 0)
                continue;
            *c = (Client){.fd = fd, .last_io = nowMs()};
            inet_ntop(AF_INET, &addr.sin_addr, c->ip, sizeof(c->ip));
            return;
        }
    }
    close(fd);
}

static void disconnect(Client *c)
{
    if (c->log_file)
        fclose(c->log_file);
    close(c->fd);
    free(c->output);
    c->output = NULL;
    c->fd = -1;
}

/* Mỗi client chỉ giữ một phản hồi đang gửi. */
static int respond(Client *c, int status, const char *type, const char *body, size_t size)
{
    char header[512];
    int n = snprintf(header, sizeof(header),
                     "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
                     "Cache-Control: no-store\r\nConnection: %s\r\n%s\r\n",
                     status, status == 200 ? "OK" : "Response", type, size,
                     c->closing ? "close" : "keep-alive",
                     status == 302 ? "Location: /play\r\n" : "");
    if (n < 0 || (size_t)n >= sizeof(header))
        return 0;
    c->length = n + size;
    c->sent = 0;
    c->output = malloc(c->length);
    if (!c->output)
        return 0;
    memcpy(c->output, header, n);
    memcpy(c->output + n, body, size);
    return 1;
}

static int errorResponse(Client *c, int status)
{
    c->closing = 1;
    return respond(c, status, "application/json", "{}", 2);
}

/* Chỉ cho phép tài nguyên của giao diện, không phục vụ data/ hay logs/. */
static int staticFile(Client *c, const char *path)
{
    static const char *scripts[] = {"/app.js", "/auth.js", "/network.js", "/board.js",
                                    "/lobby.js", "/pieces.js", "/result.js", "/history.js", NULL};
    static const char *icons[] = {"/res/icons/logo_main.png", "/res/icons/profile.png",
                                  "/res/icons/home.png", "/res/icons/history.png",
                                  "/res/icons/notifications.png", "/res/icons/clock.png",
                                  "/res/icons/mail.png", "/res/icons/back.png",
                                  "/res/icons/top1.png", NULL};
    const char *type = NULL;
    char filename[256];
    if (!strcmp(path, "/") || !strcmp(path, "/lobby") || !strcmp(path, "/index.html"))
        return respond(c, 302, "text/plain", "", 0);
    if (!strcmp(path, "/play")) {
        path = "/index.html";
        type = "text/html; charset=utf-8";
    } else if (!strcmp(path, "/app.css"))
        type = "text/css";
    else if (!strncmp(path, "/res/pieces/", 12) && !strstr(path, "..") &&
             strlen(path) < 128 && !strcmp(path + strlen(path) - 4, ".png"))
        type = "image/png";
    else
        for (int i = 0; scripts[i]; ++i)
            if (!strcmp(path, scripts[i]))
                type = "text/javascript";
    for (int i = 0; !type && icons[i]; ++i)
        if (!strcmp(path, icons[i]))
            type = "image/png";
    if (!type)
        return errorResponse(c, 404);
    const char *dir = !strcmp(type, "image/png") ? "" : "client/";
    snprintf(filename, sizeof(filename), "%s%.128s", dir, path + 1);
    FILE *file = fopen(filename, "rb");
    if (!file)
        return errorResponse(c, 404);
    static char bytes[OUTPUT_SIZE];
    size_t size = fread(bytes, 1, sizeof(bytes), file);
    int ok = feof(file) && !ferror(file);
    fclose(file);
    return ok ? respond(c, 200, type, bytes, size) : errorResponse(c, 500);
}

static int roomRequest(char *action, const char *key, uint64_t now, char *json, size_t cap)
{
    RoomSession *s = roomFind(key, now);
    if (!s)
        return 404;
    char *query = strchr(action, '?');
    if (query)
        *query++ = '\0';
    char number[32] = "0", move[8] = "";
    uint64_t id;
    if (queryValue(query, "id", number, sizeof(number)) < 0 ||
        queryValue(query, "move", move, sizeof(move)) < 0 ||
        !unsignedValue(number, &id))
        return 400;
    if (!strcmp(action, "history")) {
        char page[24] = "0";
        uint64_t offset;
        if (queryValue(query, "offset", page, sizeof(page)) < 0 || !unsignedValue(page, &offset))
            return 400;
        return historyJson(s->player->name, id, offset, json, cap);
    }
    if (!strcmp(action, "leave") || !strcmp(action, "ping")) {
        if (!strcmp(action, "leave"))
            roomLeave(s, now);
        strcpy(json, "{}");
        return 200;
    }
    if (!strcmp(action, "state") || !strcmp(action, "move") ||
        !strcmp(action, "claim") || !strcmp(action, "resign")) {
        if (!s->match || id != s->match->game.id)
            return 404;
        const char *error = roomMove(s, action, move, now);
        return matchJson(s->match, 0, error, json, cap) ? 200 : 500;
    }
    const char *allowed[] = {"list", "send", "accept", "decline", "cancel", "back", NULL};
    for (int i = 0; allowed[i]; ++i)
        if (!strcmp(action, allowed[i])) {
            LobbyResult result = roomAction(s, action, id, MATCH_DURATION_MS, now);
            return roomJson(s, result, now, json, cap) && appendStandings(json, cap) ? 200 : 500;
        }
    return 404;
}

/* Only a participant still viewing this finished match can fetch the file. */
static int sendMatchLog(Client *c, const char *number, const char *key)
{
    uint64_t now = nowMs(), id;
    roomTick(now);
    RoomSession *s = roomFind(key, now);
    if (!unsignedValue(number, &id) || !s || !s->match ||
        s->match->game.id != id || s->match->game.state != GAME_FINISHED ||
        !s->match->game.log_saved)
        return errorResponse(c, 404);

    char path[80];
    snprintf(path, sizeof(path), "logs/match_%llu.log", (unsigned long long)id);
    FILE *file = fopen(path, "rb");
    if (!file)
        return errorResponse(c, 404);
    size_t size = strlen(s->match->log);
    if (!size || fseek(file, 0, SEEK_END) || ftell(file) != (long)size ||
        fseek(file, 0, SEEK_SET)) {
        fclose(file);
        return errorResponse(c, 500);
    }
    c->log_file = file;
    c->log_left = size;
    c->output = malloc(4096);
    if (!c->output)
        return 0;
    int n = snprintf(c->output, 4096,
                     "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n"
                     "Content-Disposition: attachment; filename=\"match_%llu.log\"\r\n"
                     "Content-Length: %zu\r\nCache-Control: no-store\r\nConnection: %s\r\n\r\n",
                     (unsigned long long)id, size, c->closing ? "close" : "keep-alive");
    if (n < 0 || n >= 4096)
        return 0;
    c->length = (size_t)n;
    c->sent = 0;
    return 1;
}

static int dispatch(Client *c, char *method, char *path, const char *key, char *body)
{
    static const char prefix[] = "/api/room/log?id=";
    if (!strcmp(method, "GET") && !strncmp(path, prefix, sizeof(prefix) - 1))
        return sendMatchLog(c, path + sizeof(prefix) - 1, key);
    if (!strcmp(method, "GET"))
        return staticFile(c, path);
    if (strcmp(method, "POST"))
        return errorResponse(c, 405);

    static char json[OUTPUT_SIZE];
    uint64_t now = nowMs();
    roomTick(now);
    int status;
    if (!strcmp(path, "/api/register") || !strcmp(path, "/api/login"))
        status = authenticate(!strcmp(path, "/api/register"), body, c->ip, now, json, sizeof(json));
    else if (!strncmp(path, "/api/room/", 10))
        status = roomRequest(path + 10, key, now, json, sizeof(json));
    else
        status = 404;
    if (!accountsFlush())
        return errorResponse(c, 500);
    if (status != 200)
        return errorResponse(c, status);
    return respond(c, 200, "application/json; charset=utf-8", json, strlen(json));
}

/* TCP là luồng byte. Chờ đủ header và Content-Length rồi lấy đúng một yêu cầu.
 * Phần dư có thể là đầu của yêu cầu tiếp theo. */
static int processInput(Client *c)
{
    char *end = strstr(c->input, "\r\n\r\n");
    if (!end)
        return c->received < INPUT_SIZE || errorResponse(c, 413);
    size_t header_size = (size_t)(end - c->input) + 4;
    char header[INPUT_SIZE + 1];
    memcpy(header, c->input, header_size);
    header[header_size] = '\0';
    char *line = strtok(header, "\r\n");
    char method[8], path[512], version[16], extra;
    if (!line || sscanf(line, "%7s %511s %15s %c", method, path, version, &extra) != 3 ||
        (strcmp(version, "HTTP/1.1") && strcmp(version, "HTTP/1.0")))
        return errorResponse(c, 400);
    c->closing = !strcmp(version, "HTTP/1.0");
    const char *key = "";
    uint64_t size = 0;
    int has_length = 0;
    while ((line = strtok(NULL, "\r\n"))) {
        char *value = strchr(line, ':');
        if (!value)
            return errorResponse(c, 400);
        *value++ = '\0';
        value += strspn(value, " \t");
        if (!strcasecmp(line, "Content-Length")) {
            if (has_length || !unsignedValue(value, &size))
                return errorResponse(c, 400);
            has_length = 1;
        } else if (!strcasecmp(line, "Transfer-Encoding"))
            return errorResponse(c, 400);
        else if (!strcasecmp(line, "X-Session"))
            key = value;
        else if (!strcasecmp(line, "Connection") && !strcasecmp(value, "close"))
            c->closing = 1;
    }
    if (size > INPUT_SIZE - header_size)
        return errorResponse(c, 413);
    size_t total = header_size + size;
    if (c->received < total)
        return 1;
    char body[INPUT_SIZE + 1];
    memcpy(body, c->input + header_size, size);
    body[size] = '\0';
    c->received -= total;
    memmove(c->input, c->input + total, c->received + 1);
    return dispatch(c, method, path, key, body);
}

static int transfer(Client *c)
{
    ssize_t n;
    if (c->output)
        n = send(c->fd, c->output + c->sent, c->length - c->sent, 0);
    else
        n = recv(c->fd, c->input + c->received, INPUT_SIZE - c->received, 0);
    if (n < 0)
        return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
    if (!n)
        return 0;
    c->last_io = nowMs();
    if (c->output) {
        c->sent += n;
        if (c->sent < c->length)
            return 1;
        /* Reuse the buffer only after select/send drained the previous block. */
        if (c->log_left) {
            size_t count = c->log_left < 4096 ? c->log_left : 4096;
            if (fread(c->output, 1, count, c->log_file) != count)
                return 0;
            c->log_left -= count;
            c->length = count;
            c->sent = 0;
            return 1;
        }
        if (c->log_file) {
            fclose(c->log_file);
            c->log_file = NULL;
        }
        free(c->output);
        c->output = NULL;
        if (c->closing)
            return 0;
    } else {
        if (memchr(c->input + c->received, 0, n))
            return errorResponse(c, 400);
        c->received += n;
        c->input[c->received] = '\0';
    }
    return processInput(c);
}

int serverRun(const char *address, int port)
{
    int listener = listenTcp(address, port);
    if (listener < 0) {
        perror("listenTcp");
        return 1;
    }
    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, shutdownRequested);
    signal(SIGTERM, shutdownRequested);
    for (int i = 0; i < MAX_CLIENTS; ++i)
        clients[i].fd = -1;
    printf("Chess server http://%s:%d/\n", address, port);
    fflush(stdout);
    int failed = 0;
    while (!stop) {
        fd_set reads, writes;
        FD_ZERO(&reads);
        FD_ZERO(&writes);
        FD_SET(listener, &reads);
        int highest = listener;
        for (int i = 0; i < MAX_CLIENTS; ++i) {
            Client *c = &clients[i];
            if (c->fd < 0)
                continue;
            if (c->output)
                FD_SET(c->fd, &writes);
            else
                FD_SET(c->fd, &reads);
            if (c->fd > highest)
                highest = c->fd;
        }
        struct timeval timeout = {0, 250000};
        if (select(highest + 1, &reads, &writes, NULL, &timeout) < 0) {
            if (errno == EINTR)
                continue;
            perror("select");
            failed = 1;
            break;
        }
        uint64_t now = nowMs();
        roomTick(now);
        if (!accountsFlush())
            perror("save accounts");
        for (int i = 0; i < MAX_CLIENTS; ++i) {
            Client *c = &clients[i];
            if (c->fd < 0)
                continue;
            if (now - c->last_io >= 15000 ||
                ((FD_ISSET(c->fd, &reads) || FD_ISSET(c->fd, &writes)) && !transfer(c)))
                disconnect(c);
        }
        if (FD_ISSET(listener, &reads))
            acceptClient(listener);
    }
    for (int i = 0; i < MAX_CLIENTS; ++i)
        if (clients[i].fd >= 0)
            disconnect(&clients[i]);
    close(listener);
    return failed || !accountsFlush();
}
