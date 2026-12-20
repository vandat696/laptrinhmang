#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
"${CC:-cc}" -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 \
    server/chess.c server/lobby.c tests/test_chess_and_lobby.c \
    -o build/test_chess_and_lobby
./build/test_chess_and_lobby
