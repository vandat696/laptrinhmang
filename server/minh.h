#ifndef MINH_H
#define MINH_H
/* Dang Hoang Minh: API de xuat, doc lap socket/tai khoan.
 * Chuyen khai bao vao server.h khi chu file tong hop API chung. */
#include <stddef.h>
#include <stdint.h>
#define CHESS_WHITE 1
#define CHESS_BLACK (-1)
#define CHESS_WK 1u
#define CHESS_WQ 2u
#define CHESS_BK 4u
#define CHESS_BQ 8u
typedef struct {
    char board[64]; /* a1=0, h1=7, a8=56; '.' rong, HOA=trang, thuong=den */
    int turn;
    unsigned castling;
    int en_passant; /* -1 hoac o dich cua bat tot qua duong */
    unsigned halfmove; /* so nua nuoc khong an quan/di tot */
} ChessPosition;
typedef struct { int from, to; char promotion; } ChessMove;
typedef enum {
    CHESS_PLAYING, CHESS_CHECK, CHESS_WHITE_WINS, CHESS_BLACK_WINS,
    CHESS_DRAW_STALEMATE, CHESS_DRAW_MATERIAL, CHESS_DRAW_75_MOVES
} ChessStatus;
void chess_init(ChessPosition *position);
int chess_parse_move(const char *text, ChessMove *move);
int chess_in_check(const ChessPosition *position, int side);
/* Khong thay doi position neu nuoc di sai; game.c chan tran da ket thuc. */
int chess_play(ChessPosition *position, ChessMove move);
size_t chess_legal_moves(const ChessPosition *position, ChessMove *out, size_t capacity);
ChessStatus chess_status(const ChessPosition *position);
/* Ho tro game.c dem lap lai; bo qua halfmove, chi so EP khi bat duoc. */
int chess_same_position(const ChessPosition *a, const ChessPosition *b);
#endif
