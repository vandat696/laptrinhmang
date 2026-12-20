"""Run against real loopback TCP sockets, with disposable accounts and logs."""
import json
import socket
import subprocess
import tempfile
from contextlib import contextmanager
from http.client import HTTPConnection
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HOST = "127.0.0.1"


@contextmanager
def server(folder):
    with socket.socket() as probe:
        probe.bind((HOST, 0))
        port = probe.getsockname()[1]
    proc = subprocess.Popen([ROOT / "build/chess_server", str(port)],
                            cwd=folder, stdout=subprocess.PIPE)
    try:
        assert proc.stdout.readline().startswith(b"Chess server")
        yield port
    finally:
        proc.terminate()
        assert proc.wait(timeout=5) == 0


def api(action, key="", body="", status=200):
    conn = HTTPConnection(HOST, port, timeout=5)
    path = "/api/" + (action if action in ("register", "login") else "room/" + action)
    conn.request("POST", path, body.encode(), {"X-Session": key})
    response = conn.getresponse()
    data = json.loads(response.read())
    conn.close()
    assert response.status == status, (action, response.status, status)
    return data


def get_log(mid, key, status=200):
    conn = HTTPConnection(HOST, port, timeout=5)
    conn.request("GET", "/api/room/log?id=" + mid, headers={"X-Session": key})
    response = conn.getresponse()
    assert response.status == status, response.status
    data = response.read()
    if status == 200:
        assert response.getheader("Content-Type") == "application/octet-stream"
        assert response.getheader("Content-Disposition") == f'attachment; filename="match_{mid}.log"'
        assert len(data) == int(response.getheader("Content-Length"))
    conn.close()
    return data


def streams():
    # First socket waits mid-body. Other sockets must still get replies.
    with socket.create_connection((HOST, port), timeout=5) as slow:
        slow.sendall(b"POST /api/register HTTP/1.1\r\nContent-Len")
        api("list", status=404)
        slow.sendall(b"gth: 10\r\n\r\nabc\n12")
        api("login", body="abc\n123456", status=401)
        slow.sendall(b"3456GET /play HTTP/1.1\r\nConnection: close\r\n\r\n")
        data = b"".join(iter(lambda: slow.recv(4096), b""))
        assert data.count(b"HTTP/1.1 200 OK") == 2
        assert b"login-form" in data
    conn = HTTPConnection(HOST, port, timeout=5)
    for icon in ("home", "history", "notifications", "clock", "mail", "back", "top1"):
        conn.request("GET", "/res/icons/" + icon + ".png")
        response = conn.getresponse()
        assert response.status == 200 and response.getheader("Content-Type") == "image/png"
        assert response.read().startswith(b"\x89PNG\r\n\x1a\n")
    conn.close()
    with socket.create_connection((HOST, port), timeout=5) as conn:
        conn.sendall(b"POST /api/login HTTP/1.1\r\nContent-Length: 20000\r\n\r\n")
        assert conn.recv(64).startswith(b"HTTP/1.1 413")


with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)
    for name in ("data", "logs"):
        (folder / name).mkdir()
    for name in ("client", "res"):
        (folder / name).symlink_to(ROOT / name)
    credentials = "Đạt\n123456Ab!"
    with server(folder) as port:
        streams()
        api("register", body="a b\n123456", status=400)
        a = api("register", body=credentials)
        key = a["key"]
        api("register", body=credentials, status=409)
        api("login", body="Đạt\ninvalid", status=401)
        api("login", body=credentials, status=409)
        api("leave", key)
        api("list", key, status=404)
        a2 = api("login", body=credentials)
        assert a2["key"] != key and a2["self"]["id"] != a["self"]["id"]
        white = a2["key"]
        assert api("send?id=" + str(a2["self"]["id"]), white)["error"] == "INVALID"
        b = api("register", body="Minh\n123456Ab!")
        black = b["key"]
        assert b["self"] in api("list", white)["players"]
        third = api("register", body="Duy\n123456Ab!")["key"]
        offered = api("send?id=" + str(b["self"]["id"]) + "&durationMs=6000", white)["invites"][0]
        assert offered["durationMs"] == 300000
        invite = offered["id"]
        assert api("accept?id=" + invite, third)["error"] == "FORBIDDEN"
        match = api("accept?id=" + invite, black)["match"]
        mid = "?id=" + match["id"]
        get_log(match["id"], white, 404)
        assert match["durationMs"] == 300000
        api("state" + mid, third, status=404)
        assert not any(p["name"] in ("Đạt", "Minh") for p in api("list", third)["players"])
        assert not api("move" + mid + "&move=e7e5", black)["valid"]
        for player, move in [(white, "f2f3"), (black, "e7e5"), (white, "g2g4"), (black, "d8h4")]:
            result = api("move" + mid + "&move=" + move, player)
            assert result["valid"]
        again = api("resign" + mid, white)
        assert again["winner"] == -1 and again["scores"] == result["scores"]
        assert again["scores"]["white"]["after"] == -3
        assert again["scores"]["black"]["after"] == 3
        log = (folder / "logs" / ("match_" + match["id"] + ".log")).read_text()
        assert "log" not in result and "log" not in again
        assert log.encode() == get_log(match["id"], white) == get_log(match["id"], black)
        get_log(match["id"], third, 404)
        get_log(match["id"], "", 404)
        api("history" + mid, third, status=404)
        api("history" + mid, status=404)
        assert not api("history", third)["games"]
        for key in (white, black):
            assert api("history", key)["games"][0]["count"] == 4
            replay = api("history" + mid, key)
            assert replay["san"] == result["san"] == ["f3", "e5", "g4", "Qh4#"]
            board = list(replay["initial"])
            for move, *changes in replay["steps"]:
                for square, piece in zip(changes[::2], changes[1::2]):
                    board[square] = piece
            assert "".join(board) == result["board"]
        assert "Đạt 127.0.0.1" in log and "4. d8h4" in log
        assert "123456Ab!" not in (folder / "data/accounts.txt").read_text()

        # Old log format, including moves that change more than two squares.
        cases = [
            ("e2e4 a7a6 e4e5 d7d5 e5d6", {36: ".", 35: ".", 43: "P"}),
            ("e2e4 e7e5 g1f3 b8c6 f1c4 g8f6 e1g1", {4: ".", 5: "R", 6: "K", 7: "."}),
            ("a2a4 h7h5 a4a5 h5h4 a5a6 h4h3 a6b7 h3g2 b7a8q", {56: "Q", 49: "."}),
            ("", {}),
        ]
        for game_id, (sequence, expected) in enumerate(cases, 100):
            lines = [f"MATCH {game_id}", "START 1000", "WHITE Đạt 127.0.0.1",
                     "BLACK Duy 127.0.0.1", "MOVES"]
            lines.extend(f"{i}. {m}" for i, m in enumerate(sequence.split(), 1))
            lines.extend(["END 2000", "RESULT 1-0", "REASON RESIGNED"])
            (folder / "logs" / f"match_{game_id}.log").write_text("\n".join(lines) + "\n")
            replay = api(f"history?id={game_id}", white)
            assert [step[0] for step in replay["steps"]] == sequence.split()
            assert replay["san"][-1:] == [["exd6"], ["O-O"], ["bxa8=Q"], []][game_id - 100]
            if expected:
                changes = replay["steps"][-1][1:]
                assert dict(zip(changes[::2], changes[1::2])) == expected

    with server(folder) as port:
        api("list", white, status=404)
        profile = api("login", body=credentials)["self"]
        assert profile["rank"] == 4 and profile["score"] == -3
        first = api("login", body="Minh\n123456Ab!")
        assert api("history", first["key"])["games"][0]["id"] == match["id"]
        assert first["self"]["score"] == 3 and first["self"]["rank"] == 1
        standings = api("list", first["key"])["standings"]
        assert [row["rank"] for row in standings] == [1, 2, 3, 4]
        assert standings[0] == {"rank": 1, "name": "Minh", "score": 3, "online": True}
        assert [row["online"] for row in standings] == [True, False, False, True]
        for i in range(9):
            peer = api("register", body=f"test{i}\n123456")
            gap = peer["self"]["rank"] - 1
            result = api("send?id=" + str(peer["self"]["id"]), first["key"])
            assert result["error"] == ("RANK_GAP" if gap > 10 else "")
            api("leave", peer["key"])
        assert gap == 11
        sessions = [api("register", body=f"full{i}\n123456") for i in range(14)]
        api("register", body="later\n123456", status=503)
        api("leave", sessions[0]["key"])
        api("register", body="later\n123456")
    print("PASS TCP streams, sessions, accounts, lobby, mate, logs, restart and rank gap 10/11")
