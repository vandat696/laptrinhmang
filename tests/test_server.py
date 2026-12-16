"""Run against real loopback TCP sockets, with disposable accounts and logs."""
import json
import socket
from http.client import HTTPConnection
from online_server import HOST, server, workspace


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


with workspace() as folder:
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
        log = (folder / "logs" / ("match_" + match["id"] + ".log")).read_text(encoding="utf-8")
        assert log == again["log"] == result["log"]
        assert "Đạt 127.0.0.1" in log and "4. d8h4" in log
        assert "123456Ab!" not in (folder / "data/accounts.txt").read_text(encoding="utf-8")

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

# The rank gap is checked again at acceptance, including offline accounts.
with workspace() as folder, server(folder) as port:
    players = [api("register", body=f"rank{i}\n123456") for i in range(1, 14)]
    leader, target, climber, loser = players[0], players[11], players[12], players[1]
    for peer in players[2:11]:
        api("leave", peer["key"])

    def challenge(sender, receiver):
        response = api("send?id=" + str(receiver["self"]["id"]), sender["key"])
        assert not response["error"]
        return response["invites"][0]["id"]

    def win(winner):
        invitation = challenge(winner, loser)
        match = api("accept?id=" + invitation, loser["key"])["match"]
        query = "?id=" + match["id"]
        assert api("resign" + query, loser["key"])["winner"] == 1
        for player in (winner, loser):
            assert not api("back" + query, player["key"])["error"]

    # Rank 1 beats rank 2. The original ranks 12/13 move to 11/12.
    win(leader)
    assert api("list", target["key"])["self"]["rank"] == 11
    pending = challenge(leader, target)
    win(climber)
    assert api("list", leader["key"])["self"]["rank"] == 1
    assert api("list", target["key"])["self"]["rank"] == 12
    rejected = api("accept?id=" + pending, target["key"])
    assert rejected["error"] == "RANK_GAP" and "match" not in rejected
    assert not rejected["invites"] and not api("list", leader["key"])["invites"]
    print("PASS real ranks: 9 offline accounts, gap 10 to 11 while invitation pending")
