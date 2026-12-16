/* Phu trach: Dang Hoang Minh. Khong doc socket/ghi tai khoan. */
#include "minh.h"
#include <string.h>

static const LobbyPlayer *find_player(const LobbyPlayer *players, size_t count, int id)
{
    size_t i;
    if (!players || count > LOBBY_MAX_PLAYERS)
        return NULL;
    for (i = 0; i < count; ++i)
        if (players[i].id == id)
            return &players[i];
    return NULL;
}

void lobby_init(Lobby *lobby)
{
    if (!lobby)
        return;
    memset(lobby, 0, sizeof(*lobby));
    lobby->next_id = 1;
}

int lobby_ready(const LobbyPlayer *player)
{
    return player && player->online && player->authenticated && !player->in_game &&
           player->rank > 0;
}

size_t lobby_list(const LobbyPlayer *players, size_t count, int self, LobbyPlayer *out,
                  size_t capacity)
{
    size_t i, total = 0;
    if (!players || count > LOBBY_MAX_PLAYERS)
        return 0;
    for (i = 0; i < count; ++i)
        if (players[i].id != self && lobby_ready(&players[i])) {
            if (out && total < capacity)
                out[total] = players[i];
            ++total;
        }
    return total;
}

void lobby_expire(Lobby *lobby, uint64_t now)
{
    size_t i;
    if (!lobby)
        return;
    for (i = 0; i < LOBBY_MAX_INVITES; ++i)
        if (lobby->invites[i].active && now >= lobby->invites[i].expires_at)
            lobby->invites[i].active = 0;
}

void lobby_remove_player(Lobby *lobby, int id)
{
    size_t i;
    if (!lobby)
        return;
    for (i = 0; i < LOBBY_MAX_INVITES; ++i)
        if (lobby->invites[i].from == id || lobby->invites[i].to == id)
            lobby->invites[i].active = 0;
}

static LobbyResult can_challenge(const LobbyPlayer *sender, const LobbyPlayer *recipient)
{
    if (!sender || !recipient || sender->id == recipient->id)
        return LOBBY_INVALID;
    if (!lobby_ready(sender) || !lobby_ready(recipient))
        return LOBBY_UNAVAILABLE;
    if ((sender->rank > recipient->rank ? sender->rank - recipient->rank
                                        : recipient->rank - sender->rank) > 10)
        return LOBBY_RANK_GAP;
    return LOBBY_OK;
}

LobbyResult lobby_challenge(Lobby *lobby, const LobbyPlayer *players, size_t count, int from,
                            int to, uint64_t now, uint64_t ttl_ms, uint64_t *id)
{
    return lobby_challenge_timed(lobby, players, count, from, to, now, ttl_ms, 1200000, id);
}

LobbyResult lobby_challenge_timed(Lobby *lobby, const LobbyPlayer *players, size_t count, int from,
                                  int to, uint64_t now, uint64_t ttl_ms, uint64_t duration_ms,
                                  uint64_t *id)
{
    size_t i;
    LobbyInvite *slot = NULL;
    LobbyResult result;
    if (!lobby || !id || !duration_ms || !ttl_ms || ttl_ms > UINT64_MAX - now || !lobby->next_id)
        return LOBBY_INVALID;
    result = can_challenge(find_player(players, count, from), find_player(players, count, to));
    if (result != LOBBY_OK)
        return result;
    lobby_expire(lobby, now);
    for (i = 0; i < LOBBY_MAX_INVITES; ++i) {
        LobbyInvite *invite = &lobby->invites[i];
        if (invite->active && ((invite->from == from && invite->to == to) ||
                               (invite->from == to && invite->to == from)))
            return LOBBY_DUPLICATE;
        if (!invite->active && !slot)
            slot = invite;
    }
    if (!slot)
        return LOBBY_FULL;
    slot->id = lobby->next_id++;
    slot->from = from;
    slot->to = to;
    slot->duration_ms = duration_ms;
    slot->expires_at = now + ttl_ms;
    slot->active = 1;
    *id = slot->id;
    return LOBBY_OK;
}

static size_t invite_index(const Lobby *lobby, uint64_t id)
{
    size_t i;
    if (lobby && id)
        for (i = 0; i < LOBBY_MAX_INVITES; ++i)
            if (lobby->invites[i].active && lobby->invites[i].id == id)
                return i;
    return LOBBY_MAX_INVITES;
}

const LobbyInvite *lobby_invite(const Lobby *lobby, uint64_t id)
{
    size_t i = invite_index(lobby, id);
    return i == LOBBY_MAX_INVITES ? NULL : &lobby->invites[i];
}

static LobbyResult check_invite(Lobby *lobby, int actor, uint64_t id, uint64_t now, int sender,
                                LobbyInvite **out)
{
    size_t i;
    LobbyInvite *invite;
    if (!lobby || !id)
        return LOBBY_INVALID;
    i = invite_index(lobby, id);
    if (i == LOBBY_MAX_INVITES)
        return LOBBY_NOT_FOUND;
    invite = &lobby->invites[i];
    if (actor != (sender ? invite->from : invite->to))
        return LOBBY_FORBIDDEN;
    if (now >= invite->expires_at) {
        invite->active = 0;
        return LOBBY_EXPIRED;
    }
    *out = invite;
    return LOBBY_OK;
}

LobbyResult lobby_cancel(Lobby *lobby, int actor, uint64_t id, uint64_t now)
{
    LobbyInvite *invite;
    LobbyResult result = check_invite(lobby, actor, id, now, 1, &invite);
    if (result == LOBBY_OK)
        invite->active = 0;
    return result;
}

LobbyResult lobby_reply(Lobby *lobby, const LobbyPlayer *players, size_t count, int actor,
                        uint64_t id, int accept, uint64_t now, LobbyCreateGame create_game,
                        void *ctx)
{
    LobbyInvite *invite;
    LobbyResult result;
    if (accept != 0 && accept != 1)
        return LOBBY_INVALID;
    result = check_invite(lobby, actor, id, now, 0, &invite);
    if (result != LOBBY_OK)
        return result;
    if (!accept) {
        invite->active = 0;
        return LOBBY_OK;
    }
    result = can_challenge(find_player(players, count, invite->from),
                           find_player(players, count, invite->to));
    if (result != LOBBY_OK) {
        invite->active = 0;
        return result;
    }
    if (!create_game)
        return LOBBY_INVALID;
    if (!create_game(ctx, invite->from, invite->to))
        return LOBBY_CREATE_FAILED;
    lobby_remove_player(lobby, invite->from);
    lobby_remove_player(lobby, invite->to);
    return LOBBY_OK;
}
