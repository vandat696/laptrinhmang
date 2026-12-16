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

void chess_init(ChessPosition *position);
int chess_parse_move(const char *text, ChessMove *move);
int chess_in_check(const ChessPosition *position, int side);
/* Khong thay doi position neu nuoc di sai; game.c chan tran da ket thuc. */
int chess_play(ChessPosition *position, ChessMove move);
size_t chess_legal_moves(const ChessPosition *position, ChessMove *out, size_t capacity);
ChessStatus chess_status(const ChessPosition *position);
/* Ho tro game.c dem lap lai; bo qua halfmove, chi so EP khi bat duoc. */
int chess_same_position(const ChessPosition *a, const ChessPosition *b);

/* Only positions since the last capture/pawn move can repeat.
 * At 150 halfmoves the game ends even without a claim. */
typedef struct {
    ChessPosition positions[151];
    size_t count;
    unsigned occurrences;
} ChessHistory;

void chess_record(ChessHistory *history, const ChessPosition *position);
ChessStatus chess_history_status(const ChessPosition *position, const ChessHistory *history);
const char *chess_claim_reason(const ChessPosition *position, const ChessHistory *history);
#define LOBBY_MAX_PLAYERS 128
#define LOBBY_MAX_INVITES 128
#define LOBBY_NAME_SIZE 32

typedef struct {
    int id; /* ID phien phai doi khi dang nhap lai */
    char name[LOBBY_NAME_SIZE];
    int rank; /* vi tri >=1 do account.c cung cap, khong phai diem */
    int online, authenticated, in_game;
} LobbyPlayer;

typedef struct {
    uint64_t id, expires_at, duration_ms;
    int from, to, active;
} LobbyInvite;

typedef struct {
    LobbyInvite invites[LOBBY_MAX_INVITES];
    uint64_t next_id;
} Lobby;

typedef enum {
    LOBBY_OK,
    LOBBY_INVALID,
    LOBBY_UNAVAILABLE,
    LOBBY_RANK_GAP,
    LOBBY_DUPLICATE,
    LOBBY_FULL,
    LOBBY_NOT_FOUND,
    LOBBY_FORBIDDEN,
    LOBBY_EXPIRED,
    LOBBY_CREATE_FAILED
} LobbyResult;

/* Callback game.c: kiem tra lai hai phien, tao mot tran va danh dau
 * ca hai in_game truoc khi tra 1. Tra 0 khong thay doi trang thai.
 * API lobby + callback phai cung event loop hoac cung mutex. */
typedef int (*LobbyCreateGame)(void *context, int white_id, int black_id);
void lobby_init(Lobby *lobby);
int lobby_ready(const LobbyPlayer *player);
size_t lobby_list(const LobbyPlayer *players, size_t count, int self_id, LobbyPlayer *out,
                  size_t capacity);
void lobby_expire(Lobby *lobby, uint64_t now);
void lobby_remove_player(Lobby *lobby, int player_id);
LobbyResult lobby_challenge(Lobby *lobby, const LobbyPlayer *players, size_t count, int from,
                            int to, uint64_t now, uint64_t ttl, uint64_t *id);
/* Thoi luong di cung loi moi, ben nhan khong the doi khi tra loi. */
LobbyResult lobby_challenge_timed(Lobby *lobby, const LobbyPlayer *players, size_t count, int from,
                                  int to, uint64_t now, uint64_t ttl, uint64_t duration_ms,
                                  uint64_t *id);
const LobbyInvite *lobby_invite(const Lobby *lobby, uint64_t invite_id);
LobbyResult lobby_cancel(Lobby *lobby, int actor, uint64_t invite_id, uint64_t now);
LobbyResult lobby_reply(Lobby *lobby, const LobbyPlayer *players, size_t count, int actor,
                        uint64_t invite_id, int accept, uint64_t now, LobbyCreateGame create_game,
                        void *context);
#endif
