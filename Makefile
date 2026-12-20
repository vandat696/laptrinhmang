CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror
CORE = server/chess.c server/lobby.c server/game.c server/log.c server/room.c server/protocol.c

build/chess_server: $(CORE) server/main.c server/network.c server/account.c server/history.c server/server.h server/chess.h server/lobby.h
	mkdir -p build data logs
	$(CC) $(CFLAGS) $(filter %.c,$^) -lcrypt -o $@

.PHONY: run test
run: build/chess_server
	./build/chess_server

test: build/chess_server
	mkdir -p build/check/logs
	$(CC) $(CFLAGS) server/chess.c server/lobby.c tests/test_minh.c -o build/check/minh
	$(CC) $(CFLAGS) server/chess.c server/game.c server/log.c tests/test_duy.c -o build/check/duy
	$(CC) $(CFLAGS) $(CORE) tests/lobby_lab.c tests/test_integration.c -o build/check/integration
	cd build/check && ./minh && ./duy && ./integration
	python3 tests/test_server.py
