/* Phu trach: Dang Hoang Minh. Khong socket/diem so. */
#include "minh.h"
#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
static int color(char c)
{
    if (c >= 'A' && c <= 'Z') return CHESS_WHITE;
    if (c >= 'a' && c <= 'z') return CHESS_BLACK;
    return 0;
}
static int inside(int f, int r) { return f >= 0 && f < 8 && r >= 0 && r < 8; }
static int attacked(const ChessPosition *p, int sq, int by)
{
    int f = sq%8, r = sq/8, i, df, dr, x, y;
    static const int knight[8][2] = {
        {1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}
    };
    char pawn = by == CHESS_WHITE ? 'P' : 'p';
    for (df = -1; df <= 1; df += 2) {
        x = f+df; y = r-by;
        if (inside(x,y) && p->board[y*8+x] == pawn) return 1;
    }
    for (i = 0; i < 8; ++i) {
        x = f+knight[i][0]; y = r+knight[i][1];
        if (inside(x,y) && color(p->board[y*8+x]) == by &&
            tolower((unsigned char)p->board[y*8+x]) == 'n') return 1;
    }
    /* Quan bi ghim van tan cong o theo hinh hoc de kiem tra an toan vua. */
    for (df = -1; df <= 1; ++df) for (dr = -1; dr <= 1; ++dr) {
        int distance = 1;
        if (!df && !dr) continue;
        x = f+df; y = r+dr;
        while (inside(x,y)) {
            char piece = p->board[y*8+x];
            if (piece != '.') {
                if (color(piece) == by) {
                    int type = tolower((unsigned char)piece);
                    if (type == 'q' || (type == 'b' && df && dr) ||
                        (type == 'r' && (!df || !dr)) ||
                        (type == 'k' && distance == 1)) return 1;
                }
                break;
            }
            x += df; y += dr; ++distance;
        }
    }
    return 0;
}
void chess_init(ChessPosition *p)
{
    if (!p) return;
    memset(p, 0, sizeof(*p));
    memcpy(p->board, "RNBQKBNRPPPPPPPP................................pppppppprnbqkbnr", 64);
    p->turn = CHESS_WHITE;
    p->castling = CHESS_WK|CHESS_WQ|CHESS_BK|CHESS_BQ;
    p->en_passant = -1;
}
int chess_parse_move(const char *s, ChessMove *m)
{
    size_t n;
    if (!s || !m) return 0;
    n = strlen(s);
    if ((n != 4 && n != 5) || s[0] < 'a' || s[0] > 'h' ||
        s[2] < 'a' || s[2] > 'h' || s[1] < '1' || s[1] > '8' ||
        s[3] < '1' || s[3] > '8') return 0;
    if (n == 5 && !strchr("qrbn", s[4])) return 0;
    m->from = (s[1]-'1')*8+s[0]-'a'; m->to = (s[3]-'1')*8+s[2]-'a';
    m->promotion = n == 5 ? s[4] : 0;
    return 1;
}
int chess_in_check(const ChessPosition *p, int side)
{
    int i;
    char king = side == CHESS_WHITE ? 'K' : 'k';
    if (!p || (side != CHESS_WHITE && side != CHESS_BLACK)) return 1;
    for (i = 0; i < 64; ++i) if (p->board[i] == king) return attacked(p,i,-side);
    return 1;
}
static void revoke_rook(ChessPosition *p, int sq)
{
    if (sq == 0) p->castling &= ~CHESS_WQ;
    if (sq == 7) p->castling &= ~CHESS_WK;
    if (sq == 56) p->castling &= ~CHESS_BQ;
    if (sq == 63) p->castling &= ~CHESS_BK;
}
int chess_play(ChessPosition *p, ChessMove m)
{
    ChessPosition next;
    int df, dr, type, side, step, sq, capture, ep = -1;
    char piece, target;
    if (!p || m.from < 0 || m.from >= 64 || m.to < 0 || m.to >= 64 ||
        m.from == m.to || (p->turn != CHESS_WHITE && p->turn != CHESS_BLACK)) return 0;
    piece = p->board[m.from]; target = p->board[m.to]; side = p->turn;
    type = tolower((unsigned char)piece);
    if (color(piece) != side || color(target) == side ||
        tolower((unsigned char)target) == 'k') return 0;
    df = m.to%8-m.from%8; dr = m.to/8-m.from/8; capture = target != '.';
    if (m.promotion && (type != 'p' || (m.to/8 != 0 && m.to/8 != 7))) return 0;
    if (type == 'p') {
        int start = side == CHESS_WHITE ? 1 : 6;
        if (df == 0 && !capture && dr == side) { }
        else if (df == 0 && !capture && dr == 2*side && m.from/8 == start &&
                 p->board[m.from+side*8] == '.') { }
        else if (abs(df) == 1 && dr == side && capture) { }
        else if (abs(df) == 1 && dr == side && !capture && m.to == p->en_passant &&
                 m.from/8 == (side == CHESS_WHITE ? 4 : 3) &&
                 p->board[m.to-side*8] == (side == CHESS_WHITE ? 'p' : 'P')) {
            ep = m.to-side*8; capture = 1;
        } else return 0;
        if ((m.to/8 == 0 || m.to/8 == 7) &&
            (!m.promotion || !strchr("qrbn",m.promotion))) return 0;
    } else if (type == 'n') {
        if (!((abs(df) == 1 && abs(dr) == 2) ||
              (abs(df) == 2 && abs(dr) == 1))) return 0;
    } else if (type == 'k') {
        if (dr == 0 && abs(df) == 2) {
            int home = side == CHESS_WHITE ? 4 : 60;
            int rook = home+(df > 0 ? 3 : -4);
            unsigned right = side == CHESS_WHITE ?
                (df > 0 ? CHESS_WK : CHESS_WQ) : (df > 0 ? CHESS_BK : CHESS_BQ);
            if (m.from != home || !(p->castling & right) ||
                p->board[rook] != (side == CHESS_WHITE ? 'R' : 'r') ||
                chess_in_check(p,side)) return 0;
            step = df > 0 ? 1 : -1;
            for (sq = home+step; sq != rook; sq += step)
                if (p->board[sq] != '.') return 0;
            next = *p; next.board[home] = '.'; next.board[home+step] = piece;
            if (attacked(&next,home+step,-side)) return 0;
        } else if (abs(df) > 1 || abs(dr) > 1) return 0;
    } else {
        if (type == 'b' && abs(df) != abs(dr)) return 0;
        if (type == 'r' && df && dr) return 0;
        if (type == 'q' && df && dr && abs(df) != abs(dr)) return 0;
        if (type != 'b' && type != 'r' && type != 'q') return 0;
        step = (df > 0 ? 1 : df < 0 ? -1 : 0)+(dr > 0 ? 8 : dr < 0 ? -8 : 0);
        for (sq = m.from+step; sq != m.to; sq += step)
            if (p->board[sq] != '.') return 0;
    }
    next = *p; next.board[m.from] = '.'; next.board[m.to] = piece;
    if (ep >= 0) next.board[ep] = '.';
    if (m.promotion) next.board[m.to] = side == CHESS_WHITE ?
        (char)toupper((unsigned char)m.promotion) : m.promotion;
    if (type == 'k') {
        if (abs(df) == 2) {
            next.board[m.from+(df > 0 ? 3 : -4)] = '.';
            next.board[m.from+(df > 0 ? 1 : -1)] = side == CHESS_WHITE ? 'R' : 'r';
        }
        next.castling &= side == CHESS_WHITE ? ~(CHESS_WK|CHESS_WQ) : ~(CHESS_BK|CHESS_BQ);
    }
    if (type == 'r') revoke_rook(&next,m.from);
    if (tolower((unsigned char)target) == 'r') revoke_rook(&next,m.to);
    next.en_passant = type == 'p' && abs(dr) == 2 ? m.from+side*8 : -1;
    next.halfmove = type == 'p' || capture ? 0 :
        (p->halfmove == UINT_MAX ? UINT_MAX : p->halfmove+1);
    next.turn = -side;
    if (chess_in_check(&next,side)) return 0;
    *p = next;
    return 1;
}
size_t chess_legal_moves(const ChessPosition *p, ChessMove *out, size_t capacity)
{
    int from, to, k;
    size_t count = 0;
    if (!p) return 0;
    for (from = 0; from < 64; ++from) {
        if (color(p->board[from]) != p->turn) continue;
        for (to = 0; to < 64; ++to) {
            int promo = tolower((unsigned char)p->board[from]) == 'p' && (to/8 == 0 || to/8 == 7);
            for (k = 0; k < (promo ? 4 : 1); ++k) {
                ChessPosition next = *p;
                ChessMove move = {from,to,promo ? "qrbn"[k] : 0};
                if (chess_play(&next,move)) {
                    if (out && count < capacity) out[count] = move;
                    ++count;
                }
            }
        }
    }
    return count;
}
/* Chi cac mau chac chan: K/K, K+B/K, K+N/K, chi tuong cung mau o.
 * Khong doan hoa the khoa tot phuc tap. */
static int dead_material(const ChessPosition *p)
{
    int i, bishops = 0, knights = 0, bc = -1, mixed = 0;
    for (i = 0; i < 64; ++i) {
        int type = tolower((unsigned char)p->board[i]);
        if (type == '.' || type == 'k') continue;
        if (type == 'n') ++knights;
        else if (type == 'b') {
            int c = (i/8+i%8)%2;
            ++bishops;
            if (bc >= 0 && bc != c) mixed = 1;
            bc = c;
        } else return 0;
    }
    return bishops+knights <= 1 || (knights == 0 && !mixed);
}
ChessStatus chess_status(const ChessPosition *p)
{
    int check = chess_in_check(p,p->turn);
    if (chess_legal_moves(p,NULL,0) == 0) {
        if (!check) return CHESS_DRAW_STALEMATE;
        return p->turn == CHESS_WHITE ? CHESS_BLACK_WINS : CHESS_WHITE_WINS;
    }
    if (dead_material(p)) return CHESS_DRAW_MATERIAL;
    if (p->halfmove >= 150) return CHESS_DRAW_75_MOVES;
    return check ? CHESS_CHECK : CHESS_PLAYING;
}
static int effective_ep(const ChessPosition *p)
{
    int df, from;
    if (p->en_passant < 0 || p->en_passant >= 64) return -1;
    for (df = -1; df <= 1; df += 2) {
        ChessPosition next = *p;
        ChessMove move;
        from = p->en_passant-8*p->turn+df;
        if (from < 0 || from >= 64 || abs(from%8-p->en_passant%8) != 1 ||
            p->board[from] != (p->turn == CHESS_WHITE ? 'P' : 'p')) continue;
        move.from = from; move.to = p->en_passant; move.promotion = 0;
        if (chess_play(&next,move)) return p->en_passant;
    }
    return -1;
}
int chess_same_position(const ChessPosition *a, const ChessPosition *b)
{
    return a && b && a->turn == b->turn && a->castling == b->castling &&
        memcmp(a->board,b->board,64) == 0 && effective_ep(a) == effective_ep(b);
}

void chess_record(ChessHistory *history, const ChessPosition *position)
{
    if (!history || !position) return;
    if (!position->halfmove) history->count = 0;
    if (history->count >= 151) return;
    history->occurrences = 1;
    for (size_t i = 0; i < history->count; ++i)
        if (chess_same_position(&history->positions[i],position))
            ++history->occurrences;
    history->positions[history->count++] = *position;
}

ChessStatus chess_history_status(const ChessPosition *position, const ChessHistory *history)
{
    ChessStatus status = chess_status(position);
    if ((status == CHESS_CHECK || status == CHESS_PLAYING) &&
        history && history->occurrences >= 5) return CHESS_DRAW_FIVEFOLD;
    return status;
}

/* Call only while the game is active and on the claimant's turn. */
const char *chess_claim_reason(const ChessPosition *position, const ChessHistory *history)
{
    if (history && history->occurrences >= 3) return "THREEFOLD";
    if (position && position->halfmove >= 100) return "FIFTY";
    return NULL;
}
