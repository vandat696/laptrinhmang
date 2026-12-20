#ifndef CHESS_H
#define CHESS_H

#include <stddef.h>

#define CHESS_WHITE 1
#define CHESS_BLACK (-1)
#define CHESS_WK 1u
#define CHESS_WQ 2u
#define CHESS_BK 4u
#define CHESS_BQ 8u
#define SAN_SIZE 12
#define CHESS_AUTO_DRAW_HALFMOVES (75 * 2)

typedef struct {
    char board[64]; /* a1=0, h1=7, a8=56; '.' rong, HOA=trang, thuong=den */
    int turn;
    unsigned castling;
    int en_passant;    /* -1 hoac o dich cua bat tot qua duong */
    unsigned halfmove; /* so nua nuoc khong an quan/di tot */
} ChessPosition;

typedef struct {
    int from, to;
    char promotion;
} ChessMove;

typedef enum {
    CHESS_PLAYING,
    CHESS_CHECK,
    CHESS_WHITE_WINS,
    CHESS_BLACK_WINS,
    CHESS_DRAW_STALEMATE,
    CHESS_DRAW_MATERIAL,
    CHESS_DRAW_75_MOVES,
    CHESS_DRAW_FIVEFOLD
} ChessStatus;

void chessInit(ChessPosition *position);
int chessParseMove(const char *text, ChessMove *move);
int chessInCheck(const ChessPosition *position, int side);
/* Khong thay doi position neu nuoc di sai; game.c chan tran da ket thuc. */
int chessPlay(ChessPosition *position, ChessMove move);
void chessSan(const ChessPosition *before, ChessMove move, const ChessPosition *after,
              char out[SAN_SIZE]);
size_t chessLegalMoves(const ChessPosition *position, ChessMove *out, size_t capacity);
ChessStatus chessStatus(const ChessPosition *position);
/* Ho tro game.c dem lap lai; bo qua halfmove, chi so EP khi bat duoc. */
int chessSamePosition(const ChessPosition *a, const ChessPosition *b);

/* Keep the starting position and each halfmove since the last capture or pawn move. */
typedef struct {
    ChessPosition positions[CHESS_AUTO_DRAW_HALFMOVES + 1];
    size_t count;
    unsigned occurrences;
} ChessHistory;

void chessRecord(ChessHistory *history, const ChessPosition *position);
ChessStatus chessHistoryStatus(const ChessPosition *position, const ChessHistory *history);
const char *chessClaimReason(const ChessPosition *position, const ChessHistory *history);

#endif /* CHESS_H */
