#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
"${CC:-cc}" -std=c11 -Wall -Wextra -Wpedantic -Werror -O2     server/chess.c server/lobby.c client/network.c tests/test_minh.c     -o build/test_minh
./build/test_minh
