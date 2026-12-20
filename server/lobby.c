/* Phu trach: Dang Hoang Minh. Khong doc socket/ghi tai khoan. */
#include "lobby.h"
#include <stdlib.h>
#include <string.h>

#define MAX_RANK_GAP 10
#define DEFAULT_DURATION_MS (20 * 60 * 1000)

static const LobbyPlayer *findPlayer(const LobbyPlayer *players, size_t count, int id)
{
    size_t i;
    if (!players || count > LOBBY_MAX_PLAYERS)
        return NULL;
    for (i = 0; i < count; ++i)
        if (players[i].id == id)
            return &players[i];
    return NULL;
}

void lobbyInit(Lobby *lobby)
{
    if (!lobby)
        return;
    memset(lobby, 0, sizeof(*lobby));
    lobby->next_id = 1;
}

int lobbyReady(const LobbyPlayer *player)
{
    return player && player->online && player->authenticated && !player->in_game &&
           player->rank > 0;
}

size_t lobbyList(const LobbyPlayer *players, size_t count, int self_id, LobbyPlayer *out,
                  size_t capacity)
{
    size_t i, total = 0;
    if (!players || count > LOBBY_MAX_PLAYERS)
        return 0;
    for (i = 0; i < count; ++i)
        if (players[i].id != self_id && lobbyReady(&players[i])) {
            if (out && total < capacity)
                out[total] = players[i];
            ++total;
        }
    return total;
}

void lobbyExpire(Lobby *lobby, uint64_t now)
{
    size_t i;
    if (!lobby)
        return;
    for (i = 0; i < LOBBY_MAX_INVITES; ++i)
        if (lobby->invites[i].active && now >= lobby->invites[i].expires_at)
            lobby->invites[i].active = 0;
}

void lobbyRemovePlayer(Lobby *lobby, int player_id)
{
    size_t i;
    if (!lobby)
        return;
    for (i = 0; i < LOBBY_MAX_INVITES; ++i)
        if (lobby->invites[i].from == player_id || lobby->invites[i].to == player_id)
            lobby->invites[i].active = 0;
}

/* Recheck the same constraints at acceptance, since ranks can change. */
static LobbyResult canChallenge(const LobbyPlayer *players, size_t count, int from, int to)
{
    const LobbyPlayer *sender = findPlayer(players, count, from);
    const LobbyPlayer *recipient = findPlayer(players, count, to);
    if (!sender || !recipient || from == to)
        return LOBBY_INVALID;
    if (!lobbyReady(sender) || !lobbyReady(recipient))
        return LOBBY_UNAVAILABLE;
    if (abs(sender->rank - recipient->rank) > MAX_RANK_GAP)
        return LOBBY_RANK_GAP;
    return LOBBY_OK;
}

LobbyResult lobbyChallenge(Lobby *lobby, const LobbyPlayer *players, size_t count, int from,
                            int to, uint64_t now, uint64_t ttl_ms, uint64_t *id)
{
    return lobbyChallengeTimed(lobby, players, count, from, to, now, ttl_ms, DEFAULT_DURATION_MS, id);
}

LobbyResult lobbyChallengeTimed(Lobby *lobby, const LobbyPlayer *players, size_t count, int from,
                                  int to, uint64_t now, uint64_t ttl_ms, uint64_t duration_ms,
                                  uint64_t *id)
{
    size_t i;
    LobbyInvite *slot = NULL;
    LobbyResult result;
    if (!lobby || !id || !duration_ms || !ttl_ms || ttl_ms > UINT64_MAX - now || !lobby->next_id)
        return LOBBY_INVALID;
    result = canChallenge(players, count, from, to);
    if (result != LOBBY_OK)
        return result;
    lobbyExpire(lobby, now);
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

static size_t inviteIndex(const Lobby *lobby, uint64_t id)
{
    size_t i;
    if (!lobby || !id)
        return LOBBY_MAX_INVITES;
    for (i = 0; i < LOBBY_MAX_INVITES; ++i)
        if (lobby->invites[i].active && lobby->invites[i].id == id)
            return i;
    return LOBBY_MAX_INVITES;
}

const LobbyInvite *lobbyInvite(const Lobby *lobby, uint64_t id)
{
    size_t i = inviteIndex(lobby, id);
    return i == LOBBY_MAX_INVITES ? NULL : &lobby->invites[i];
}

static LobbyResult checkInvite(Lobby *lobby, int actor, uint64_t id, uint64_t now, int sender,
                                LobbyInvite **out)
{
    size_t i;
    LobbyInvite *invite;
    if (!lobby || !id)
        return LOBBY_INVALID;
    i = inviteIndex(lobby, id);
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

LobbyResult lobbyCancel(Lobby *lobby, int actor, uint64_t id, uint64_t now)
{
    LobbyInvite *invite;
    LobbyResult result = checkInvite(lobby, actor, id, now, 1, &invite);
    if (result == LOBBY_OK)
        invite->active = 0;
    return result;
}

LobbyResult lobbyReply(Lobby *lobby, const LobbyPlayer *players, size_t count, int actor,
                        uint64_t id, int accept, uint64_t now, LobbyCreateGame createGame,
                        void *context)
{
    LobbyInvite *invite;
    LobbyResult result;
    if (accept != 0 && accept != 1)
        return LOBBY_INVALID;
    result = checkInvite(lobby, actor, id, now, 0, &invite);
    if (result != LOBBY_OK)
        return result;
    if (!accept) {
        invite->active = 0;
        return LOBBY_OK;
    }
    result = canChallenge(players, count, invite->from, invite->to);
    if (result != LOBBY_OK) {
        invite->active = 0;
        return result;
    }
    if (!createGame)
        return LOBBY_INVALID;
    if (!createGame(context, invite->from, invite->to))
        return LOBBY_CREATE_FAILED;
    lobbyRemovePlayer(lobby, invite->from);
    lobbyRemovePlayer(lobby, invite->to);
    return LOBBY_OK;
}
