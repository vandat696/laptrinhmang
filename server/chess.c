/* Phu trach: Dang Hoang Minh. Khong socket/diem so. */
#include "chess.h"
#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static int color(char c)
{
    if (c >= 'A' && c <= 'Z')
        return CHESS_WHITE;
    if (c >= 'a' && c <= 'z')
        return CHESS_BLACK;
    return 0;
}

static int inside(int f, int r)
{
    return f >= 0 && f < 8 && r >= 0 && r < 8;
}

static int attacked(const ChessPosition *position, int square, int by)
{
    int f = square % 8, r = square / 8, i, file_delta, rank_delta, x, y;
    static const int knight[8][2] = {{1, 2},   {2, 1},   {2, -1}, {1, -2},
                                     {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
    char pawn = by == CHESS_WHITE ? 'P' : 'p';
    for (file_delta = -1; file_delta <= 1; file_delta += 2) {
        x = f + file_delta;
        y = r - by;
        if (inside(x, y) && position->board[y * 8 + x] == pawn)
            return 1;
    }
    for (i = 0; i < 8; ++i) {
        x = f + knight[i][0];
        y = r + knight[i][1];
        if (inside(x, y) && color(position->board[y * 8 + x]) == by &&
            tolower((unsigned char)position->board[y * 8 + x]) == 'n')
            return 1;
    }
    /* Quan bi ghim van tan cong o theo hinh hoc de kiem tra an toan vua. */
    for (file_delta = -1; file_delta <= 1; ++file_delta)
        for (rank_delta = -1; rank_delta <= 1; ++rank_delta) {
            int distance = 1;
            if (!file_delta && !rank_delta)
                continue;
            x = f + file_delta;
            y = r + rank_delta;
            while (inside(x, y)) {
                char piece = position->board[y * 8 + x];
                if (piece != '.') {
                    if (color(piece) == by) {
                        int type = tolower((unsigned char)piece);
                        if (type == 'q' || (type == 'b' && file_delta && rank_delta) ||
                            (type == 'r' && (!file_delta || !rank_delta)) ||
                            (type == 'k' && distance == 1))
                            return 1;
                    }
                    break;
                }
                x += file_delta;
                y += rank_delta;
                ++distance;
            }
        }
    return 0;
}

void chessInit(ChessPosition *position)
{
    if (!position)
        return;
    memset(position, 0, sizeof(*position));
    memcpy(position->board, "RNBQKBNRPPPPPPPP................................pppppppprnbqkbnr", 64);
    position->turn = CHESS_WHITE;
    position->castling = CHESS_WK | CHESS_WQ | CHESS_BK | CHESS_BQ;
    position->en_passant = -1;
}

int chessParseMove(const char *text, ChessMove *move)
{
    size_t length;
    if (!text || !move)
        return 0;
    length = strlen(text);
    if ((length != 4 && length != 5) || text[0] < 'a' || text[0] > 'h' || text[2] < 'a' ||
        text[2] > 'h' || text[1] < '1' || text[1] > '8' || text[3] < '1' || text[3] > '8')
        return 0;
    if (length == 5 && !strchr("qrbn", text[4]))
        return 0;
    move->from = (text[1] - '1') * 8 + text[0] - 'a';
    move->to = (text[3] - '1') * 8 + text[2] - 'a';
    move->promotion = length == 5 ? text[4] : 0;
    return 1;
}

int chessInCheck(const ChessPosition *position, int side)
{
    int i;
    char king = side == CHESS_WHITE ? 'K' : 'k';
    if (!position || (side != CHESS_WHITE && side != CHESS_BLACK))
        return 1;
    for (i = 0; i < 64; ++i)
        if (position->board[i] == king)
            return attacked(position, i, -side);
    return 1;
}

static void revokeRook(ChessPosition *position, int square)
{
    if (square == 0)
        position->castling &= ~CHESS_WQ;
    if (square == 7)
        position->castling &= ~CHESS_WK;
    if (square == 56)
        position->castling &= ~CHESS_BQ;
    if (square == 63)
        position->castling &= ~CHESS_BK;
}

int chessPlay(ChessPosition *position, ChessMove move)
{
    ChessPosition next;
    int file_delta, rank_delta, type, side, step, square, capture, capture_square = -1;
    char piece, target;
    if (!position || move.from < 0 || move.from >= 64 || move.to < 0 || move.to >= 64 ||
        move.from == move.to || (position->turn != CHESS_WHITE && position->turn != CHESS_BLACK))
        return 0;
    piece = position->board[move.from];
    target = position->board[move.to];
    side = position->turn;
    type = tolower((unsigned char)piece);
    if (color(piece) != side || color(target) == side || tolower((unsigned char)target) == 'k')
        return 0;
    file_delta = move.to % 8 - move.from % 8;
    rank_delta = move.to / 8 - move.from / 8;
    capture = target != '.';
    if (move.promotion && (type != 'p' || (move.to / 8 != 0 && move.to / 8 != 7)))
        return 0;
    if (type == 'p') {
        int start = side == CHESS_WHITE ? 1 : 6;
        if (file_delta == 0 && !capture && rank_delta == side) {
        } else if (file_delta == 0 && !capture && rank_delta == 2 * side &&
                   move.from / 8 == start && position->board[move.from + side * 8] == '.') {
        } else if (abs(file_delta) == 1 && rank_delta == side && capture) {
        } else if (abs(file_delta) == 1 && rank_delta == side && !capture &&
                   move.to == position->en_passant &&
                   move.from / 8 == (side == CHESS_WHITE ? 4 : 3) &&
                   position->board[move.to - side * 8] == (side == CHESS_WHITE ? 'p' : 'P')) {
            capture_square = move.to - side * 8;
            capture = 1;
        } else
            return 0;
        if ((move.to / 8 == 0 || move.to / 8 == 7) &&
            (!move.promotion || !strchr("qrbn", move.promotion)))
            return 0;
    } else if (type == 'n') {
        if (!((abs(file_delta) == 1 && abs(rank_delta) == 2) ||
              (abs(file_delta) == 2 && abs(rank_delta) == 1)))
            return 0;
    } else if (type == 'k') {
        if (rank_delta == 0 && abs(file_delta) == 2) {
            int home = side == CHESS_WHITE ? 4 : 60;
            int rook = home + (file_delta > 0 ? 3 : -4);
            unsigned right = side == CHESS_WHITE ? (file_delta > 0 ? CHESS_WK : CHESS_WQ)
                                                 : (file_delta > 0 ? CHESS_BK : CHESS_BQ);
            if (move.from != home || !(position->castling & right) ||
                position->board[rook] != (side == CHESS_WHITE ? 'R' : 'r') ||
                chessInCheck(position, side))
                return 0;
            step = file_delta > 0 ? 1 : -1;
            for (square = home + step; square != rook; square += step)
                if (position->board[square] != '.')
                    return 0;
            next = *position;
            next.board[home] = '.';
            next.board[home + step] = piece;
            if (attacked(&next, home + step, -side))
                return 0;
        } else if (abs(file_delta) > 1 || abs(rank_delta) > 1)
            return 0;
    } else {
        if (type == 'b' && abs(file_delta) != abs(rank_delta))
            return 0;
        if (type == 'r' && file_delta && rank_delta)
            return 0;
        if (type == 'q' && file_delta && rank_delta && abs(file_delta) != abs(rank_delta))
            return 0;
        if (type != 'b' && type != 'r' && type != 'q')
            return 0;
        step = (file_delta > 0   ? 1
                : file_delta < 0 ? -1
                                 : 0) +
               (rank_delta > 0   ? 8
                : rank_delta < 0 ? -8
                                 : 0);
        for (square = move.from + step; square != move.to; square += step)
            if (position->board[square] != '.')
                return 0;
    }
    next = *position;
    next.board[move.from] = '.';
    next.board[move.to] = piece;
    if (capture_square >= 0)
        next.board[capture_square] = '.';
    if (move.promotion)
        next.board[move.to] =
            side == CHESS_WHITE ? (char)toupper((unsigned char)move.promotion) : move.promotion;
    if (type == 'k') {
        if (abs(file_delta) == 2) {
            next.board[move.from + (file_delta > 0 ? 3 : -4)] = '.';
            next.board[move.from + (file_delta > 0 ? 1 : -1)] = side == CHESS_WHITE ? 'R' : 'r';
        }
        next.castling &= side == CHESS_WHITE ? ~(CHESS_WK | CHESS_WQ) : ~(CHESS_BK | CHESS_BQ);
    }
    if (type == 'r')
        revokeRook(&next, move.from);
    if (tolower((unsigned char)target) == 'r')
        revokeRook(&next, move.to);
    next.en_passant = type == 'p' && abs(rank_delta) == 2 ? move.from + side * 8 : -1;
    next.halfmove = type == 'p' || capture
                        ? 0
                        : (position->halfmove == UINT_MAX ? UINT_MAX : position->halfmove + 1);
    next.turn = -side;
    if (chessInCheck(&next, side))
        return 0;
    *position = next;
    return 1;
}

size_t chessLegalMoves(const ChessPosition *position, ChessMove *out, size_t capacity)
{
    int from, to, k;
    size_t count = 0;
    if (!position)
        return 0;
    for (from = 0; from < 64; ++from) {
        if (color(position->board[from]) != position->turn)
            continue;
        for (to = 0; to < 64; ++to) {
            int promotion = tolower((unsigned char)position->board[from]) == 'p' &&
                            (to / 8 == 0 || to / 8 == 7);
            for (k = 0; k < (promotion ? 4 : 1); ++k) {
                ChessPosition next = *position;
                ChessMove move = {from, to, promotion ? "qrbn"[k] : 0};
                if (chessPlay(&next, move)) {
                    if (out && count < capacity)
                        out[count] = move;
                    ++count;
                }
            }
        }
    }
    return count;
}

/* SAN: chỉ phân biệt các quân cùng loại có thể đi hợp lệ đến cùng ô. */
void chessSan(const ChessPosition *before, ChessMove move, const ChessPosition *after,
              char out[SAN_SIZE])
{
    const char piece = before->board[move.from];
    const char type = toupper(piece);
    const int file = move.from % 8, rank = move.from / 8;
    char *next = out;
    if (type == 'K' && abs(move.to - move.from) == 2) {
        strcpy(out, move.to > move.from ? "O-O" : "O-O-O");
        next += strlen(out);
    } else {
        int capture = before->board[move.to] != '.' || (type == 'P' && file != move.to % 8);
        if (type == 'P') {
            if (capture)
                *next++ = 'a' + file;
        } else {
            *next++ = type;
            int ambiguous = 0, sameFile = 0, sameRank = 0;
            for (int from = 0; from < 64; ++from) {
                if (from == move.from || before->board[from] != piece)
                    continue;
                ChessPosition copy = *before;
                if (!chessPlay(&copy, (ChessMove){from, move.to, 0}))
                    continue;
                ambiguous = 1;
                sameFile |= from % 8 == file;
                sameRank |= from / 8 == rank;
            }
            if (ambiguous && (!sameFile || sameRank))
                *next++ = 'a' + file;
            if (sameFile)
                *next++ = '1' + rank;
        }
        if (capture)
            *next++ = 'x';
        *next++ = 'a' + move.to % 8;
        *next++ = '1' + move.to / 8;
        if (move.promotion) {
            *next++ = '=';
            *next++ = toupper(move.promotion);
        }
    }
    if (chessInCheck(after, after->turn))
        *next++ = chessLegalMoves(after, NULL, 0) ? '+' : '#';
    *next = '\0';
}

/* Chi cac mau chac chan: K/K, K+B/K, K+N/K, chi tuong cung mau o.
 * Khong doan hoa the khoa tot phuc tap. */
static int deadMaterial(const ChessPosition *position)
{
    int i, bishops = 0, knights = 0, bc = -1, mixed = 0;
    for (i = 0; i < 64; ++i) {
        int type = tolower((unsigned char)position->board[i]);
        if (type == '.' || type == 'k')
            continue;
        if (type == 'n')
            ++knights;
        else if (type == 'b') {
            int c = (i / 8 + i % 8) % 2;
            ++bishops;
            if (bc >= 0 && bc != c)
                mixed = 1;
            bc = c;
        } else
            return 0;
    }
    return bishops + knights <= 1 || (knights == 0 && !mixed);
}

ChessStatus chessStatus(const ChessPosition *position)
{
    int check = chessInCheck(position, position->turn);
    if (chessLegalMoves(position, NULL, 0) == 0) {
        if (!check)
            return CHESS_DRAW_STALEMATE;
        return position->turn == CHESS_WHITE ? CHESS_BLACK_WINS : CHESS_WHITE_WINS;
    }
    if (deadMaterial(position))
        return CHESS_DRAW_MATERIAL;
    if (position->halfmove >= CHESS_AUTO_DRAW_HALFMOVES)
        return CHESS_DRAW_75_MOVES;
    return check ? CHESS_CHECK : CHESS_PLAYING;
}

static int effectiveEp(const ChessPosition *position)
{
    int file_delta, from;
    if (position->en_passant < 0 || position->en_passant >= 64)
        return -1;
    for (file_delta = -1; file_delta <= 1; file_delta += 2) {
        ChessPosition next = *position;
        ChessMove move;
        from = position->en_passant - 8 * position->turn + file_delta;
        if (from < 0 || from >= 64 || abs(from % 8 - position->en_passant % 8) != 1 ||
            position->board[from] != (position->turn == CHESS_WHITE ? 'P' : 'p'))
            continue;
        move.from = from;
        move.to = position->en_passant;
        move.promotion = 0;
        if (chessPlay(&next, move))
            return position->en_passant;
    }
    return -1;
}

int chessSamePosition(const ChessPosition *a, const ChessPosition *b)
{
    return a && b && a->turn == b->turn && a->castling == b->castling &&
           memcmp(a->board, b->board, 64) == 0 && effectiveEp(a) == effectiveEp(b);
}

void chessRecord(ChessHistory *history, const ChessPosition *position)
{
    if (!history || !position)
        return;
    if (!position->halfmove)
        history->count = 0;
    if (history->count >= sizeof(history->positions) / sizeof(history->positions[0]))
        return;
    history->occurrences = 1;
    for (size_t i = 0; i < history->count; ++i)
        if (chessSamePosition(&history->positions[i], position))
            ++history->occurrences;
    history->positions[history->count++] = *position;
}

ChessStatus chessHistoryStatus(const ChessPosition *position, const ChessHistory *history)
{
    ChessStatus status = chessStatus(position);
    if ((status == CHESS_CHECK || status == CHESS_PLAYING) && history && history->occurrences >= 5)
        return CHESS_DRAW_FIVEFOLD;
    return status;
}

/* Call only while the game is active and on the claimant's turn. */
const char *chessClaimReason(const ChessPosition *position, const ChessHistory *history)
{
    if (history && history->occurrences >= 3)
        return "THREEFOLD";
    if (position && position->halfmove >= 100)
        return "FIFTY";
    return NULL;
}
