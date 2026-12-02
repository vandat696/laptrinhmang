#ifndef CLIENT_NETWORK_H
#define CLIENT_NETWORK_H
/* Dang Hoang Minh: framing C doc lap nen tang, chua la giao thuc da chot.
 * Frame de xuat: 4 byte do dai big-endian + payload nhi phan.
 * Mot reader/ket noi, mot noi doc socket; callback nhan ca log co byte 0.
 * Chi goi tu mot thread/event loop; callback khong goi lai network_feed. */
#include <stddef.h>
#include <stdint.h>
#define NETWORK_MAX_PAYLOAD 16384u
#define NETWORK_QUEUE_SIZE 65536u
#define NETWORK_SEND_AGAIN (-2)
typedef struct {
    unsigned char header[4], payload[NETWORK_MAX_PAYLOAD];
    size_t header_used, used, expected;
    int failed, dispatching;
} NetworkReader;
typedef struct {
    unsigned char bytes[NETWORK_QUEUE_SIZE];
    size_t used, sent;
    int failed;
} NetworkWriter;
/* data chi hop le trong callback; sao chep neu can giu lai. */
typedef void (*NetworkMessage)(void *context, const unsigned char *data, size_t length);
/* Adapter send: >0 so byte da gui; -2 would-block; 0 dong; -1 loi.
 * Adapter socket phai xu ly EINTR va anh xa EAGAIN/WSAEWOULDBLOCK. */
typedef int (*NetworkSend)(void *context, const unsigned char *data, size_t length);
void network_reader_init(NetworkReader *reader);
void network_writer_init(NetworkWriter *writer);
/* 0 thanh cong, -1 frame sai/tham so sai; frame sai lam reader hong den reset. */
int network_feed(NetworkReader *reader, const void *data, size_t length,
                 NetworkMessage callback, void *context);
/* Goi khi recv=0: -1 neu dong giua frame/reader hong, 0 neu dong dung bien. */
int network_finish(const NetworkReader *reader);
/* 0 da xep hang, 1 hang doi day (thu lai sau), -1 tham so sai/writer hong. */
int network_queue(NetworkWriter *writer, const void *data, size_t length);
/* 0 gui het, 1 would-block (giu phan du), -1 loi (dong ket noi/reset). */
int network_flush(NetworkWriter *writer, NetworkSend send_bytes, void *context);
#endif
