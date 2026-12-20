/* Test chess rules and invitations without sockets or a running game server. */
#include "../server/chess.h"
#include "../server/lobby.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks;

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(x)) {                                                                                \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x);                           \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static int play(ChessPosition *p, const char *s)
{
    ChessMove m;
    return chessParseMove(s, &m) && chessPlay(p, m);
}

static ChessPosition emptyPosition(void)
{
    ChessPosition p;
    memset(&p, 0, sizeof(p));
    memset(p.board, '.', 64);
    p.turn = CHESS_WHITE;
    p.en_passant = -1;
    return p;
}

static void put(ChessPosition *p, const char *sq, char piece)
{
    p->board[(sq[1] - '1') * 8 + sq[0] - 'a'] = piece;
}

static ChessPosition fen(const char *s)
{
    ChessPosition p = emptyPosition();
    int r = 7, f = 0;
    while (*s != ' ') {
        char c = *s++;
        if (c == '/') {
            --r;
            f = 0;
        } else if (c >= '1' && c <= '8')
            f += c - '0';
        else
            p.board[r * 8 + f++] = c;
    }
    ++s;
    p.turn = *s == 'w' ? CHESS_WHITE : CHESS_BLACK;
    s += 2;
    while (*s != ' ') {
        if (*s == 'K')
            p.castling |= CHESS_WK;
        if (*s == 'Q')
            p.castling |= CHESS_WQ;
        if (*s == 'k')
            p.castling |= CHESS_BK;
        if (*s == 'q')
            p.castling |= CHESS_BQ;
        ++s;
    }
    ++s;
    if (*s != '-')
        p.en_passant = (s[1] - '1') * 8 + s[0] - 'a';
    return p;
}

static unsigned long perft(ChessPosition p, int depth)
{
    ChessMove moves[256];
    size_t n, i;
    unsigned long total = 0;
    if (!depth)
        return 1;
    n = chessLegalMoves(&p, moves, 256);
    CHECK(n <= 256);
    for (i = 0; i < n; ++i) {
        ChessPosition next = p;
        CHECK(chessPlay(&next, moves[i]));
        total += perft(next, depth - 1);
    }
    return total;
}

static void testChess(void)
{
    ChessPosition p, before, other;
    ChessMove m;
    int i;
    chessInit(&p);
    CHECK(chessLegalMoves(&p, NULL, 0) == 20);
    CHECK(perft(p, 3) == 8902);
    CHECK(perft(p, 4) == 197281);
    p = fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq -");
    CHECK(perft(p, 1) == 48);
    CHECK(perft(p, 2) == 2039);
    CHECK(perft(p, 3) == 97862);
    p = fen("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - -");
    CHECK(perft(p, 3) == 2812);
    chessInit(&p);
    before = p;
    CHECK(!play(&p, "e2e5"));
    CHECK(memcmp(&p, &before, sizeof(p)) == 0);
    CHECK(!play(&p, "a1a3"));
    CHECK(!play(&p, "e7e5"));
    CHECK(!chessParseMove("", &m));
    CHECK(!chessParseMove("a9a8", &m));
    CHECK(!chessParseMove("e2e4junk", &m));
    CHECK(!chessParseMove("a7a8k", &m));
    CHECK(!chessParseMove(NULL, &m));
    m.from = -1;
    m.to = 100;
    m.promotion = 0;
    CHECK(!chessPlay(&p, m));
    CHECK(play(&p, "f2f3"));
    CHECK(play(&p, "e7e5"));
    CHECK(play(&p, "g2g4"));
    CHECK(play(&p, "d8h4"));
    CHECK(chessStatus(&p) == CHESS_BLACK_WINS);
    /* Nhap thanh ca hai ben va quyen bi mat sau khi xe di ve. */
    p = fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq -");
    CHECK(play(&p, "e1g1"));
    CHECK(p.board[5] == 'R' && p.board[6] == 'K');
    CHECK(!(p.castling & (CHESS_WK | CHESS_WQ)));
    CHECK(play(&p, "e8c8"));
    CHECK(p.board[59] == 'r' && p.board[58] == 'k');
    p = fen("4kr2/8/8/8/8/8/8/4K2R w K -");
    CHECK(!play(&p, "e1g1"));
    p = fen("4k1r1/8/8/8/8/8/8/4K2R w K -");
    CHECK(!play(&p, "e1g1"));
    p = fen("4r1k1/8/8/8/8/8/8/4K2R w K -");
    CHECK(!play(&p, "e1g1"));
    p = fen("4k3/8/8/8/8/8/8/R3K3 w Q -");
    CHECK(play(&p, "a1a2"));
    CHECK(!(p.castling & CHESS_WQ));
    p = fen("4k3/8/8/8/8/8/7q/4K2R b K -");
    CHECK(play(&p, "h2h1"));
    CHECK(!(p.castling & CHESS_WK));
    /* Pin, vua khong duoc an vua/di vao o doi thu tan cong. */
    p = fen("4r1k1/8/8/8/8/8/4R3/4K3 w - -");
    CHECK(!play(&p, "e2f2"));
    p = fen("8/8/8/8/8/4k3/8/4K3 w - -");
    CHECK(!play(&p, "e1e2"));
    p = fen("4k3/4Q3/8/8/8/8/8/4K3 w - -");
    CHECK(!play(&p, "e7e8"));
    /* EP hop le va EP lam lo vua. */
    p = fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6");
    CHECK(play(&p, "e5d6"));
    CHECK(p.board[35] == '.' && p.board[43] == 'P');
    CHECK(p.halfmove == 0 && p.en_passant == -1);
    p = fen("4r1k1/8/8/3pP3/8/8/8/4K3 w - d6");
    CHECK(!play(&p, "e5d6"));
    p = fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6");
    CHECK(play(&p, "e1f1"));
    CHECK(play(&p, "e8f8"));
    CHECK(!play(&p, "e5d6"));
    for (i = 0; i < 4; ++i) {
        char text[] = "a7a8q";
        text[4] = "qrbn"[i];
        p = fen("4k3/P7/8/8/8/8/8/4K3 w - -");
        CHECK(play(&p, text));
        CHECK(p.board[56] == "QRBN"[i]);
    }
    p = fen("4k3/P7/8/8/8/8/8/4K3 w - -");
    CHECK(!play(&p, "a7a8"));
    p = fen("4k3/8/8/8/8/8/p7/4K3 b - -");
    CHECK(play(&p, "a2a1n"));
    CHECK(p.board[0] == 'n');
    p = fen("7k/5Q2/6K1/8/8/8/8/8 b - -");
    CHECK(chessStatus(&p) == CHESS_DRAW_STALEMATE);
    p = fen("7k/8/6K1/8/8/8/8/8 w - -");
    CHECK(chessStatus(&p) == CHESS_DRAW_MATERIAL);
    put(&p, "c1", 'B');
    CHECK(chessStatus(&p) == CHESS_DRAW_MATERIAL);
    put(&p, "e3", 'b');
    CHECK(chessStatus(&p) == CHESS_DRAW_MATERIAL);
    put(&p, "b1", 'N');
    CHECK(chessStatus(&p) != CHESS_DRAW_MATERIAL);
    p = fen("7k/8/6K1/8/8/8/8/R7 w - -");
    p.halfmove = 100;
    CHECK(chessStatus(&p) == CHESS_PLAYING);
    p.halfmove = 150;
    CHECK(chessStatus(&p) == CHESS_DRAW_75_MOVES);
    p = fen("7k/6Q1/6K1/8/8/8/8/8 b - -");
    p.halfmove = 150;
    CHECK(chessStatus(&p) == CHESS_WHITE_WINS);
    chessInit(&p);
    other = p;
    other.halfmove = 25;
    CHECK(chessSamePosition(&p, &other));
    other.castling = 0;
    CHECK(!chessSamePosition(&p, &other));
    p = fen("4k3/8/8/3p4/8/8/8/4K3 w - d6");
    other = p;
    other.en_passant = -1;
    CHECK(chessSamePosition(&p, &other));
    put(&p, "e5", 'P');
    put(&other, "e5", 'P');
    CHECK(!chessSamePosition(&p, &other));
    p = fen("4r1k1/8/8/3pP3/8/8/8/4K3 w - d6");
    other = p;
    other.en_passant = -1;
    CHECK(chessSamePosition(&p, &other));
    puts("PASS chess: perft, special moves, king safety, end positions");
}

typedef struct {
    LobbyPlayer *players;
    size_t count;
    int games, reject;
} GameStub;

static int createGame(void *ctx, int a, int b)
{
    GameStub *stub = ctx;
    size_t i;
    LobbyPlayer *pa = NULL, *pb = NULL;
    if (stub->reject)
        return 0;
    for (i = 0; i < stub->count; ++i) {
        if (stub->players[i].id == a)
            pa = &stub->players[i];
        if (stub->players[i].id == b)
            pb = &stub->players[i];
    }
    if (!lobbyReady(pa) || !lobbyReady(pb))
        return 0;
    pa->in_game = pb->in_game = 1;
    ++stub->games;
    return 1;
}

static void testLobby(void)
{
    Lobby l;
    LobbyPlayer p[] = {{1, "Minh", 1, 1, 1, 0}, {2, "Dat", 11, 1, 1, 0},
                       {3, "Duy", 12, 1, 1, 0}, {4, "Offline", 2, 0, 1, 0},
                       {5, "Busy", 3, 1, 1, 1}, {6, "Guest", 4, 1, 0, 0}};
    LobbyPlayer out[1];
    GameStub stub = {p, 6, 0, 0};
    uint64_t a, b, scratch;
    lobbyInit(&l);
    CHECK(lobbyList(p, 6, 1, out, 1) == 2 && out[0].id == 2);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 3, 0, 60, 300000, &scratch) == LOBBY_RANK_GAP);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 1, 0, 60, 300000, &scratch) == LOBBY_INVALID);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 99, 0, 60, 300000, &scratch) == LOBBY_INVALID);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 4, 0, 60, 300000, &scratch) == LOBBY_UNAVAILABLE);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 5, 0, 60, 300000, &scratch) == LOBBY_UNAVAILABLE);
    CHECK(lobbyChallengeTimed(&l, p, 6, 6, 1, 0, 60, 300000, &scratch) == LOBBY_UNAVAILABLE);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 2, 10, 60, 300000, &a) == LOBBY_OK);
    CHECK(lobbyChallengeTimed(&l, p, 6, 2, 1, 10, 60, 300000, &scratch) == LOBBY_DUPLICATE);
    CHECK(lobbyReply(&l, p, 6, 1, a, 1, 11, createGame, &stub) == LOBBY_FORBIDDEN);
    CHECK(lobbyChallengeTimed(&l, p, 6, 3, 2, 10, 60, 300000, &b) == LOBBY_OK);
    CHECK(lobbyReply(&l, p, 6, 2, a, 1, 11, createGame, &stub) == LOBBY_OK);
    CHECK(stub.games == 1 && p[0].in_game && p[1].in_game);
    CHECK(lobbyReply(&l, p, 6, 2, a, 1, 11, createGame, &stub) == LOBBY_NOT_FOUND);
    CHECK(lobbyReply(&l, p, 6, 2, b, 1, 11, createGame, &stub) == LOBBY_NOT_FOUND);
    CHECK(stub.games == 1);
    p[0].in_game = p[1].in_game = 0;
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 2, 10, 60, 300000, &a) == LOBBY_OK);
    CHECK(lobbyReply(&l, p, 6, 2, a, 0, 11, NULL, NULL) == LOBBY_OK);
    CHECK(stub.games == 1);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 2, 10, 60, 300000, &a) == LOBBY_OK);
    CHECK(lobbyReply(&l, p, 6, 2, a, 1, 70, createGame, &stub) == LOBBY_EXPIRED);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 2, 10, 60, 300000, &a) == LOBBY_OK);
    p[1].rank = 12;
    CHECK(lobbyReply(&l, p, 6, 2, a, 1, 11, createGame, &stub) == LOBBY_RANK_GAP);
    p[1].rank = 11;
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 2, 10, 60, 300000, &a) == LOBBY_OK);
    p[1].online = 0;
    CHECK(lobbyReply(&l, p, 6, 2, a, 1, 11, createGame, &stub) == LOBBY_UNAVAILABLE);
    p[1].online = 1;
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 2, 10, 60, 300000, &a) == LOBBY_OK);
    stub.reject = 1;
    CHECK(lobbyReply(&l, p, 6, 2, a, 1, 11, createGame, &stub) == LOBBY_CREATE_FAILED);
    stub.reject = 0;
    CHECK(lobbyReply(&l, p, 6, 2, a, 1, 11, createGame, &stub) == LOBBY_OK);
    CHECK(stub.games == 2);
    lobbyRemovePlayer(&l, 1);
    CHECK(lobbyReply(&l, p, 6, 2, a, 1, 11, createGame, &stub) == LOBBY_NOT_FOUND);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 2, 10, 0, 300000, &a) == LOBBY_INVALID);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 2, UINT64_MAX, 1, 300000, &a) == LOBBY_INVALID);
    /* Huy dung mot loi moi, khong huy loi moi khac cua cung nguoi. */
    p[0].in_game = p[1].in_game = 0;
    p[2].rank = 10;
    CHECK(lobbyCancel(NULL, 1, 1, 10) == LOBBY_INVALID);
    CHECK(lobbyCancel(&l, 1, 0, 10) == LOBBY_INVALID);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 2, 10, 60, 0, &a) == LOBBY_INVALID);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 2, 10, 60, 6000, &a) == LOBBY_OK);
    CHECK(lobbyInvite(&l, a) && lobbyInvite(&l, a)->duration_ms == 6000);
    CHECK(lobbyChallengeTimed(&l, p, 6, 1, 3, 10, 60, 300000, &b) == LOBBY_OK);
    CHECK(lobbyInvite(&l, b)->duration_ms == 300000);
    CHECK(lobbyCancel(&l, 2, a, 11) == LOBBY_FORBIDDEN);
    CHECK(lobbyCancel(&l, 3, a, 11) == LOBBY_FORBIDDEN);
    CHECK(lobbyCancel(&l, 1, a, 11) == LOBBY_OK);
    CHECK(!lobbyInvite(&l, a) && lobbyInvite(&l, b));
    CHECK(lobbyCancel(&l, 1, a, 11) == LOBBY_NOT_FOUND);
    CHECK(lobbyReply(&l, p, 6, 2, a, 1, 12, createGame, &stub) == LOBBY_NOT_FOUND);
    CHECK(lobbyCancel(&l, 1, b, 70) == LOBBY_EXPIRED);
    CHECK(!lobbyInvite(&l, b) && stub.games == 2);
    /* Lam day bang loi moi bang API, sau do thu hoi slot khi het han. */
    {
        LobbyPlayer many[20];
        int i, j, filled = 0, full = 0;
        uint64_t previous_id = 0;
        memset(many, 0, sizeof(many));
        lobbyInit(&l);
        for (i = 0; i < 20; ++i) {
            many[i].id = i + 1;
            many[i].rank = i + 1;
            many[i].online = many[i].authenticated = 1;
        }
        for (i = 0; i < 20 && !full; ++i)
            for (j = i + 1; j < 20; ++j) {
                LobbyResult result;
                if (j - i > 10)
                    continue;
                result = lobbyChallengeTimed(&l, many, 20, i + 1, j + 1, 10, 60, 300000, &a);
                if (filled == LOBBY_MAX_INVITES) {
                    CHECK(result == LOBBY_FULL);
                    full = 1;
                    break;
                }
                CHECK(result == LOBBY_OK);
                previous_id = a;
                ++filled;
            }
        CHECK(full && filled == LOBBY_MAX_INVITES);
        lobbyExpire(&l, 70);
        CHECK(lobbyChallengeTimed(&l, many, 20, 1, 2, 70, 60, 300000, &a) == LOBBY_OK);
        CHECK(a > previous_id);
        CHECK(lobbyReply(&l, many, 20, 2, 1, 1, 71, NULL, NULL) == LOBBY_NOT_FOUND);
        many[1].authenticated = 0;
        CHECK(lobbyReply(&l, many, 20, 2, a, 1, 71, NULL, NULL) == LOBBY_UNAVAILABLE);
        l.next_id = 0;
        CHECK(lobbyChallengeTimed(&l, many, 20, 1, 3, 70, 60, 300000, &a) == LOBBY_INVALID);
    }
    puts("PASS lobby: ranks 10/11, stale/duplicate invitations, one match only");
}

int main(void)
{
    testChess();
    testLobby();
    printf("All %d checks passed.\n", checks);
    return 0;
}
