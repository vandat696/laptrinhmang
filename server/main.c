#include "server.h"
#include <locale.h>
#include <stdio.h>
#include <sys/stat.h>

int main(int argc, char **argv)
{
    uint64_t port = 8080;
    if (argc > 3 || (argc > 1 && !unsignedValue(argv[1], &port)) || !port || port > 65535) {
        fprintf(stderr, "Usage: %s [port] [IPv4]\n", argv[0]);
        return 1;
    }
    umask(0077);
    if (!setlocale(LC_CTYPE, "C.UTF-8") || !accountsLoad()) {
        fputs("Check C.UTF-8 and data/accounts.txt\n", stderr);
        return 1;
    }
    return serverRun(argc > 2 ? argv[2] : "127.0.0.1", (int)port);
}
