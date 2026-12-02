/* Phu trach: Dang Hoang Minh. Khong doc socket/ghi tai khoan. */
#include "minh.h"
#include <string.h>
static const LobbyPlayer *find_player(const LobbyPlayer *p, size_t n, int id)
{
    size_t i;
    if (!p || n > LOBBY_MAX_PLAYERS) return NULL;
    for (i = 0; i < n; ++i) if (p[i].id == id) return &p[i];
    return NULL;
}
void lobby_init(Lobby *l)
{
    if (!l) return;
    memset(l,0,sizeof(*l)); l->next_id = 1;
}
int lobby_ready(const LobbyPlayer *p)
{
    return p && p->online && p->authenticated && !p->in_game && p->rank > 0;
}
size_t lobby_list(const LobbyPlayer *p, size_t n, int self, LobbyPlayer *out, size_t cap)
{
    size_t i, total = 0;
    if (!p || n > LOBBY_MAX_PLAYERS) return 0;
    for (i = 0; i < n; ++i) if (p[i].id != self && lobby_ready(&p[i])) {
        if (out && total < cap) out[total] = p[i];
        ++total;
    }
    return total;
}
void lobby_expire(Lobby *l, uint64_t now)
{
    size_t i;
    if (!l) return;
    for (i = 0; i < LOBBY_MAX_INVITES; ++i)
        if (l->invites[i].active && now >= l->invites[i].expires_at) l->invites[i].active = 0;
}
void lobby_remove_player(Lobby *l, int id)
{
    size_t i;
    if (!l) return;
    for (i = 0; i < LOBBY_MAX_INVITES; ++i)
        if (l->invites[i].from == id || l->invites[i].to == id) l->invites[i].active = 0;
}
static LobbyResult can_challenge(const LobbyPlayer *a, const LobbyPlayer *b)
{
    if (!a || !b || a->id == b->id) return LOBBY_INVALID;
    if (!lobby_ready(a) || !lobby_ready(b)) return LOBBY_UNAVAILABLE;
    if ((a->rank > b->rank ? a->rank-b->rank : b->rank-a->rank) > 10) return LOBBY_RANK_GAP;
    return LOBBY_OK;
}
LobbyResult lobby_challenge(Lobby *l, const LobbyPlayer *p, size_t n,
    int from, int to, uint64_t now, uint64_t ttl, uint64_t *id)
{
    size_t i;
    LobbyInvite *slot = NULL;
    LobbyResult result;
    if (!l || !id || !ttl || ttl > UINT64_MAX-now || !l->next_id) return LOBBY_INVALID;
    result = can_challenge(find_player(p,n,from),find_player(p,n,to));
    if (result != LOBBY_OK) return result;
    lobby_expire(l,now);
    for (i = 0; i < LOBBY_MAX_INVITES; ++i) {
        LobbyInvite *v = &l->invites[i];
        if (v->active && ((v->from == from && v->to == to) ||
                          (v->from == to && v->to == from))) return LOBBY_DUPLICATE;
        if (!v->active && !slot) slot = v;
    }
    if (!slot) return LOBBY_FULL;
    slot->id = l->next_id++; slot->from = from; slot->to = to;
    slot->expires_at = now+ttl; slot->active = 1; *id = slot->id;
    return LOBBY_OK;
}
LobbyResult lobby_reply(Lobby *l, const LobbyPlayer *p, size_t n,
    int actor, uint64_t id, int accept, uint64_t now, LobbyCreateGame create_game, void *ctx)
{
    size_t i;
    LobbyInvite *v = NULL;
    LobbyResult result;
    if (!l || !id || (accept != 0 && accept != 1)) return LOBBY_INVALID;
    for (i = 0; i < LOBBY_MAX_INVITES; ++i)
        if (l->invites[i].active && l->invites[i].id == id) { v = &l->invites[i]; break; }
    if (!v) return LOBBY_NOT_FOUND;
    if (actor != v->to) return LOBBY_FORBIDDEN;
    if (now >= v->expires_at) { v->active = 0; return LOBBY_EXPIRED; }
    if (!accept) { v->active = 0; return LOBBY_OK; }
    result = can_challenge(find_player(p,n,v->from),find_player(p,n,v->to));
    if (result != LOBBY_OK) { v->active = 0; return result; }
    if (!create_game) return LOBBY_INVALID;
    if (!create_game(ctx,v->from,v->to)) return LOBBY_CREATE_FAILED;
    lobby_remove_player(l,v->from); lobby_remove_player(l,v->to);
    return LOBBY_OK;
}
