"""Additional teacher-requirement checks on the actual authenticated server."""
import runpy
import tempfile
import time
from datetime import datetime, timedelta, timezone
from pathlib import Path

suite = runpy.run_path(str(Path(__file__).with_name("test_server.py")))
api = suite["api"]
with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)
    (folder / "data").mkdir()
    (folder / "logs").mkdir()
    with suite["server"](folder) as port:
        api.__globals__["port"] = port
        get_log = suite["get_log"]
        a = api("register", body="Alpha\n123456")
        b = api("register", body="Bravo\n123456")
        c = api("register", body="Charlie\n123456")
        white, black = a["key"], b["key"]

        def invite(peer, duration=300000):
            response = api("send?id=" + str(peer["self"]["id"]) +
                           "&durationMs=" + str(duration), white)
            assert not response["error"], response
            return response["invites"][0]["id"]

        def finish(mid, peer, expected, delta):
            one = api("state?id=" + mid, white)
            two = api("state?id=" + mid, peer["key"])
            assert one["ended"] and two["winner"] == one["winner"] == expected
            assert one["scores"]["white"]["after"] - one["scores"]["white"]["before"] == delta
            assert one["scores"]["black"]["after"] - one["scores"]["black"]["before"] == -delta
            disk = (folder / "logs" / ("match_" + mid + ".log")).read_bytes()
            assert disk == get_log(mid, white) == get_log(mid, peer["key"])
            assert len(disk) == one["logSize"]
            assert disk.startswith(b"WHITE Alpha 127.0.0.1\n") and b"\nMOVES\n" in disk
            assert [line.split()[0] for line in disk.splitlines()[:6]] == [
                b"WHITE", b"BLACK", b"TIME_ZONE", b"START_TIME", b"END_TIME", b"MOVES"]
            assert not any(line.startswith((b"MATCH ", b"START ", b"END "))
                           for line in disk.splitlines())
            fields = dict(line.split(maxsplit=1) for line in disk.decode().splitlines()
                          if line.startswith(("START_TIME ", "END_TIME ", "TIME_ZONE ")))
            vietnam = timezone(timedelta(hours=7))
            assert fields["TIME_ZONE"] == "UTC+07:00"
            row = next(g for g in api("history", white)["games"] if g["id"] == mid)
            assert row["start"] <= row["end"] <= time.time() * 1000
            assert time.time() * 1000 - row["end"] < 10000
            for field in ("start", "end"):
                expected_time = datetime.fromtimestamp(row[field] / 1000, vietnam)
                assert fields[field.upper() + "_TIME"] == expected_time.strftime("%Y-%m-%d %H:%M:%S")
            assert not api("back?id=" + mid, white)["error"]
            assert not api("back?id=" + mid, peer["key"])["error"]
            assert get_log(mid, white) == get_log(mid, peer["key"]) == disk
            get_log(mid, c["key"] if peer is b else black, 404)
            get_log(mid, "", 404)

        first = invite(b)
        assert not api("decline?id=" + first, black)["error"]
        assert not api("list", white)["invites"]
        second = invite(b)
        assert not api("cancel?id=" + second, white)["error"]
        assert not api("list", black)["invites"]

        mid = api("accept?id=" + invite(b), black)["match"]["id"]
        for _ in range(2):
            for key, move in ((white, "g1f3"), (black, "g8f6"),
                              (white, "f3g1"), (black, "f6g8")):
                assert api("move?id=" + mid + "&move=" + move, key)["valid"]
        assert api("claim?id=" + mid, white)["ended"]
        finish(mid, b, 0, 0)

        mid = api("accept?id=" + invite(c), c["key"])["match"]["id"]
        assert api("resign?id=" + mid, white)["ended"]
        finish(mid, c, -1, -3)

        mid = api("accept?id=" + invite(b, 6000), black)["match"]["id"]
        initial = api("state?id=" + mid, white)
        time.sleep(0.6)
        later = api("state?id=" + mid, black)
        assert later["whiteMs"] < initial["whiteMs"]
        assert later["blackMs"] == initial["blackMs"] == 300000
        assert later["durationMs"] == 300000
        assert not later["ended"]
print("PASS acceptance: decline, cancel, draw scores, resign, new opponent, fixed clocks, both logs")
