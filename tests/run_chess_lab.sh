#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
"${CC:-cc}" -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 \
    server/chess.c server/lobby.c server/game.c server/log.c server/room.c server/protocol.c tests/lobby_lab.c tests/chess_lab_server.c -o build/chess_lab_server
exec ./build/chess_lab_server "${1:-8020}"
