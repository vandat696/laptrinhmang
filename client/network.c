/* Phu trach: Dang Hoang Minh. Bo dem TCP, khong phu thuoc GUI/OS. */
#include "network.h"
#include <string.h>
void network_reader_init(NetworkReader *r) { if (r) memset(r,0,sizeof(*r)); }
void network_writer_init(NetworkWriter *w) { if (w) memset(w,0,sizeof(*w)); }
int network_feed(NetworkReader *r, const void *data, size_t n, NetworkMessage cb, void *ctx)
{
    const unsigned char *bytes = data;
    if (!r || r->failed || r->dispatching || (!data && n) || !cb) return -1;
    while (n) {
        size_t take;
        if (r->header_used < 4) {
            take = 4-r->header_used;
            if (take > n) take = n;
            memcpy(r->header+r->header_used,bytes,take);
            r->header_used += take; bytes += take; n -= take;
            if (r->header_used < 4) continue;
            r->expected = ((uint32_t)r->header[0]<<24) | ((uint32_t)r->header[1]<<16) |
                          ((uint32_t)r->header[2]<<8) | (uint32_t)r->header[3];
            if (!r->expected || r->expected > NETWORK_MAX_PAYLOAD) {
                r->failed = 1; return -1;
            }
        }
        take = r->expected-r->used;
        if (take > n) take = n;
        if (take) memcpy(r->payload+r->used,bytes,take);
        r->used += take; bytes += take; n -= take;
        if (r->used == r->expected) {
            r->dispatching = 1;
            cb(ctx,r->payload,r->expected);
            r->dispatching = 0;
            r->header_used = r->used = r->expected = 0;
        }
    }
    return 0;
}
int network_finish(const NetworkReader *r)
{
    return !r || r->failed || r->header_used || r->used ? -1 : 0;
}
int network_queue(NetworkWriter *w, const void *data, size_t n)
{
    if (!w || w->failed || !data || !n || n > NETWORK_MAX_PAYLOAD) return -1;
    if (n+4 > NETWORK_QUEUE_SIZE-(w->used-w->sent)) return 1;
    if (n+4 > NETWORK_QUEUE_SIZE-w->used) {
        memmove(w->bytes,w->bytes+w->sent,w->used-w->sent);
        w->used -= w->sent; w->sent = 0;
    }
    w->bytes[w->used++] = (unsigned char)(n>>24);
    w->bytes[w->used++] = (unsigned char)(n>>16);
    w->bytes[w->used++] = (unsigned char)(n>>8);
    w->bytes[w->used++] = (unsigned char)n;
    memcpy(w->bytes+w->used,data,n); w->used += n;
    return 0;
}
int network_flush(NetworkWriter *w, NetworkSend send_bytes, void *ctx)
{
    if (!w || w->failed || !send_bytes) return -1;
    while (w->sent < w->used) {
        int sent = send_bytes(ctx,w->bytes+w->sent,w->used-w->sent);
        if (sent == NETWORK_SEND_AGAIN) return 1;
        if (sent <= 0 || (size_t)sent > w->used-w->sent) {
            w->failed = 1; return -1;
        }
        w->sent += (size_t)sent;
    }
    w->sent = w->used = 0;
    return 0;
}
