#include "../server/server.h"
#include <stdio.h>
#include <string.h>

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x);                                   \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

typedef struct {
    int score[3];
    int score_calls;
    int send_calls;
    int sent_players[4];
} DuyTestContext;

static void score_update(void *context, int player_id, int delta)
{
    DuyTestContext *ctx = context;
    ctx->score[player_id] += delta;
    ctx->score_calls++;
}

static int send_result(void *context, int player_id, const ChessGame *game, const char *log_text,
                       size_t log_size)
{
    DuyTestContext *ctx = context;
    if (!game || game->state != GAME_FINISHED || !log_text || log_size == 0 ||
        strstr(log_text, "REASON ") == NULL)
        return 0;
    if (ctx->send_calls >= 4)
        return 0;
    ctx->sent_players[ctx->send_calls++] = player_id;
    return 1;
}

int main(void)
{
    ChessGame game;
    DuyTestContext ctx = {{0, 0, 0}, 0, 0, {0, 0, 0, 0}};
    MatchLog log;

    CHECK(game_create(&game, 42, 1000, 1, 2, "Duy", "Dat", "127.0.0.1", "127.0.0.2"));
    CHECK(game_is_active(&game));
    CHECK(!game_move(&game, 2, "e2e4", 1100, score_update, &ctx, send_result, &ctx));
    CHECK(!game_move(&game, 1, "e2e5", 1100, score_update, &ctx, send_result, &ctx));
    CHECK(game_move(&game, 1, "e2e4", 1100, score_update, &ctx, send_result, &ctx));
    CHECK(game.move_count == 1);

    CHECK(game_resign(&game, 99, 1200, score_update, &ctx, send_result, &ctx) == 0);
    CHECK(game_create(&game, 43, 1000, 1, 2, "Duy", "Dat", "127.0.0.1", "127.0.0.2"));
    CHECK(game_resign(&game, 2, 1200, score_update, &ctx, send_result, &ctx));
    CHECK(game.winner == GAME_WIN_WHITE);
    CHECK(strcmp(game.reason, "RESIGNED") == 0);
    CHECK(ctx.score_calls == 2);
    CHECK(ctx.score[1] == 3 && ctx.score[2] == -3);
    CHECK(ctx.send_calls == 2);
    CHECK(ctx.sent_players[0] == 1 && ctx.sent_players[1] == 2);
    CHECK(!game_resign(&game, 1, 1300, score_update, &ctx, send_result, &ctx));
    CHECK(ctx.score_calls == 2);

    CHECK(game_create(&game, 44, 1000, 1, 2, "Duy", "Dat", "127.0.0.1", "127.0.0.2"));
    CHECK(game_timeout(&game, 2, 1300, score_update, &ctx, send_result, &ctx));
    CHECK(game.winner == GAME_WIN_WHITE);
    CHECK(strcmp(game.reason, "TIMEOUT") == 0);
    CHECK(ctx.score_calls == 4);
    CHECK(ctx.score[1] == 6 && ctx.score[2] == -6);
    CHECK(!game_timeout(&game, 1, 1400, score_update, &ctx, send_result, &ctx));

    log_begin(&log, &game);
    log_append_move(&log, "e2e4");
    log_finish(&log, &game);
    CHECK(strstr(log.text, "MATCH 44") != NULL);
    CHECK(strstr(log.text, "1. e2e4") != NULL);
    CHECK(strstr(log.text, "RESULT 1-0") != NULL);
    CHECK(strstr(log.text, "REASON TIMEOUT") != NULL);
    CHECK(log_write(&log, "logs"));
    puts("PASS duy: game lifecycle, resign, score once, log");
    return 0;
}
