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
    int prepare_calls;
    int prepared_players[4];
} DuyTestContext;

static void scoreUpdate(void *context, int player_id, int delta)
{
    DuyTestContext *ctx = context;
    ctx->score[player_id] += delta;
    ctx->score_calls++;
}

static int prepareResult(void *context, int player_id, const ChessGame *game, const char *log_text,
                       size_t log_size)
{
    DuyTestContext *ctx = context;
    if (!game || game->state != GAME_FINISHED || !log_text || log_size == 0 ||
        strstr(log_text, "REASON ") == NULL)
        return 0;
    if (ctx->prepare_calls >= 4)
        return 0;
    ctx->prepared_players[ctx->prepare_calls++] = player_id;
    return 1;
}

int main(void)
{
    ChessGame game;
    DuyTestContext ctx = {{0, 0, 0}, 0, 0, {0, 0, 0, 0}};
    MatchLog log;

    CHECK(gameCreate(&game, 42, 1000, 1, 2, "Duy", "Dat", "127.0.0.1", "127.0.0.2"));
    CHECK(gameIsActive(&game));
    CHECK(!gameMove(&game, 2, "e2e4", 1100, scoreUpdate, &ctx, prepareResult, &ctx));
    CHECK(!gameMove(&game, 1, "e2e5", 1100, scoreUpdate, &ctx, prepareResult, &ctx));
    CHECK(gameMove(&game, 1, "e2e4", 1100, scoreUpdate, &ctx, prepareResult, &ctx));
    CHECK(game.move_count == 1);

    CHECK(gameResign(&game, 99, 1200, scoreUpdate, &ctx, prepareResult, &ctx) == 0);
    CHECK(gameCreate(&game, 43, 1000, 1, 2, "Duy", "Dat", "127.0.0.1", "127.0.0.2"));
    CHECK(gameResign(&game, 2, 1200, scoreUpdate, &ctx, prepareResult, &ctx));
    CHECK(game.winner == GAME_WIN_WHITE);
    CHECK(strcmp(game.reason, "RESIGNED") == 0);
    CHECK(ctx.score_calls == 2);
    CHECK(ctx.score[1] == 3 && ctx.score[2] == -3);
    CHECK(ctx.prepare_calls == 2);
    CHECK(ctx.prepared_players[0] == 1 && ctx.prepared_players[1] == 2);
    CHECK(!gameResign(&game, 1, 1300, scoreUpdate, &ctx, prepareResult, &ctx));
    CHECK(ctx.score_calls == 2);

    CHECK(gameCreate(&game, 44, 1000, 1, 2, "Duy", "Dat", "127.0.0.1", "127.0.0.2"));
    CHECK(gameMove(&game, 1, "e2e4", 1100, scoreUpdate, &ctx, prepareResult, &ctx));
    CHECK(gameTimeout(&game, 2, 1300, scoreUpdate, &ctx, prepareResult, &ctx));
    CHECK(game.winner == GAME_WIN_WHITE);
    CHECK(strcmp(game.reason, "TIMEOUT") == 0);
    CHECK(ctx.score_calls == 4);
    CHECK(ctx.score[1] == 6 && ctx.score[2] == -6);
    CHECK(!gameTimeout(&game, 1, 1400, scoreUpdate, &ctx, prepareResult, &ctx));

    logBegin(&log, &game);
    logFinish(&log, &game);
    CHECK(log.id == 44 && !strstr(log.text, "MATCH "));
    CHECK(strstr(log.text, "1. e4\nRESULT ") != NULL);
    CHECK(strstr(log.text, "RESULT 1-0") != NULL);
    CHECK(strstr(log.text, "REASON TIMEOUT") != NULL);
    CHECK(logWrite(&log, "logs"));
    puts("PASS duy: game lifecycle, resign, score once, log");
    return 0;
}
