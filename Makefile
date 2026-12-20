CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror
RULES = server/chess.c server/lobby.c
CORE = $(RULES) server/game.c server/log.c server/room.c server/protocol.c

build/chess_server: $(CORE) server/main.c server/network.c server/account.c server/history.c server/server.h server/chess.h server/lobby.h
	mkdir -p build data logs
	$(CC) $(CFLAGS) $(filter %.c,$^) -lcrypt -o $@

.PHONY: run test
run: build/chess_server
	./build/chess_server

test: build/chess_server
	mkdir -p build/check/logs
	$(CC) $(CFLAGS) $(RULES) tests/test_chess_and_lobby.c -o build/check/test_chess_and_lobby
	$(CC) $(CFLAGS) server/chess.c server/game.c server/log.c tests/test_duy.c -o build/check/duy
	$(CC) $(CFLAGS) $(CORE) tests/lobby_lab.c tests/test_integration.c -o build/check/integration
	cd build/check && ./test_chess_and_lobby && ./duy && ./integration
	python3 tests/test_server.py
