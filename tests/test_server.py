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
        b = api("register", body="Minh\n123456Ab!")
        black = b["key"]
        assert b["self"] in api("list", white)["players"]
        third = api("register", body="Duy\n123456Ab!")["key"]
        invite = api("send?id=" + str(b["self"]["id"]), white)["invites"][0]["id"]
        assert api("accept?id=" + invite, third)["error"] == "FORBIDDEN"
        match = api("accept?id=" + invite, black)["match"]
        mid = "?id=" + match["id"]
        assert match["durationMs"] == 1200000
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
        assert log == again["log"] == result["log"]
        assert "Đạt 127.0.0.1" in log and "4. d8h4" in log
        assert "123456Ab!" not in (folder / "data/accounts.txt").read_text()

    with server(folder) as port:
        api("list", white, status=404)
        profile = api("login", body=credentials)["self"]
        assert profile["rank"] == 4 and profile["score"] == -3
        first = api("login", body="Minh\n123456Ab!")
        assert first["self"]["score"] == 3 and first["self"]["rank"] == 1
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
