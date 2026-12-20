"""Integration tests for the standalone C HTTP chess lab.
Build via run_chess_lab.ps1 first. This suite starts/stops its own C process.
"""
import json
import os
import secrets
import shutil
import socket
import subprocess
import tempfile
import time
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from urllib.error import HTTPError
from urllib.parse import urlencode
from urllib.request import Request, urlopen

ROOT = Path(__file__).resolve().parents[1]

class ChessLabTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        executable = ROOT / "build" / ("chess_lab_server.exe" if os.name == "nt" else "chess_lab_server")
        if not executable.exists():
            raise RuntimeError("Build chess_lab_server first")
        # Keep test logs away from real matches, even when a lab is already running.
        workspace = tempfile.TemporaryDirectory(prefix="http-", dir=ROOT / "build")
        cls.addClassCleanup(workspace.cleanup)
        cls.workdir = Path(workspace.name)
        for folder in ("client", "res/pieces", "res/icons"):
            shutil.copytree(ROOT / folder, cls.workdir / folder)
        (cls.workdir / "logs").mkdir()
        (cls.workdir / "output").mkdir()
        shutil.copy2(ROOT / "output/chess-desktop-preview.html", cls.workdir / "output")
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            cls.port = probe.getsockname()[1]
        cls.base = "http://127.0.0.1:" + str(cls.port)
        cls.process = subprocess.Popen(
            [str(executable), str(cls.port)], cwd=cls.workdir,
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
        )
        cls.addClassCleanup(cls.stop_server)
        for _ in range(50):
            try:
                with urlopen(cls.base + "/api/state", timeout=1):
                    return
            except OSError:
                if cls.process.poll() is not None:
                    raise RuntimeError("C lab server exited during startup")
                time.sleep(0.05)
        raise RuntimeError("C lab server did not start")

    @classmethod
    def stop_server(cls):
        cls.process.terminate()
        cls.process.wait(timeout=5)

    def state(self, moves="", scenario="initial"):
        with urlopen(self.base + "/api/state?scenario=" + scenario + "&moves=" + moves) as response:
            self.assertIn("application/json", response.headers["Content-Type"])
            return json.load(response)

    def piece(self, state, square):
        return state["board"][(int(square[1])-1)*8 + ord(square[0])-ord("a")]

    def room(self, key, action, **values):
        path = "/api/room/" + action + "?" + urlencode(values)
        request = Request(self.base + path, method="POST", headers={"X-Lab-Key": key})
        with urlopen(request, timeout=5) as response:
            return json.load(response)

    def join_tabs(self, count):
        tabs = []
        for _ in range(count):
            key = secrets.token_hex(16)
            data = self.room(key, "join")
            self.addCleanup(self.room, key, "leave")
            tabs.append((key, data["self"]["id"]))
        return tabs

    def test_room_ranks_and_session(self):
        tabs = self.join_tabs(12)
        a, aid = tabs[0]
        ready = self.room(a, "list")["players"]
        self.assertEqual(len(ready), 11)
        self.assertNotIn(aid, [p["id"] for p in ready])
        self.assertEqual(self.room(a, "send", id=tabs[11][1], actor=tabs[10][1])["error"], "RANK_GAP")
        self.assertEqual(self.room(a, "send", id=tabs[10][1], durationMs=1)["error"], "INVALID")
        self.assertEqual(self.room(a, "send", id=tabs[10][1])["error"], "")
        self.assertEqual(self.room(tabs[10][0], "send", id=aid)["error"], "DUPLICATE")
        with self.assertRaises(HTTPError) as error:
            self.room(secrets.token_hex(16), "list", actor=aid)
        self.assertEqual(error.exception.code, 404)

    def test_room_permissions_decline_cancel_and_leave(self):
        (a, aid), (b, bid), (c, _) = self.join_tabs(3)
        first = self.room(a, "send", id=bid)["invites"][0]["id"]
        self.assertEqual(self.room(c, "accept", id=first)["error"], "FORBIDDEN")
        self.assertEqual(self.room(b, "cancel", id=first)["error"], "FORBIDDEN")
        self.assertFalse(self.room(a, "cancel", id=first)["invites"])
        self.assertEqual(self.room(b, "list")["notice"], "CANCELLED")
        second = self.room(b, "send", id=aid)["invites"][0]["id"]
        self.assertFalse(self.room(a, "decline", id=second)["invites"])
        self.assertEqual(self.room(b, "list")["notice"], "DECLINED")
        guest = secrets.token_hex(16)
        self.room(guest, "join")
        self.room(guest, "send", id=bid)
        self.room(guest, "leave")
        self.assertFalse(self.room(b, "list")["invites"])

    def test_room_shared_match_and_rematch(self):
        (a, aid), (b, bid), (c, _) = self.join_tabs(3)
        first = self.room(a, "send", id=bid, durationMs=120000)["invites"][0]["id"]
        other = self.room(c, "send", id=bid)["invites"][0]["id"]
        black = self.room(b, "accept", id=first, durationMs=6000)["match"]
        white = self.room(a, "list")["match"]
        game = white["id"]
        self.assertEqual((black["id"], black["side"], white["side"]), (game, -1, 1))
        self.assertEqual(black["durationMs"], 120000)
        self.assertEqual(self.room(b, "accept", id=other)["error"], "NOT_FOUND")
        self.assertFalse(self.room(c, "list")["players"])
        self.assertFalse(self.room(c, "list")["invites"])
        with self.assertRaises(HTTPError):
            self.room(c, "state", id=game)
        self.assertFalse(self.room(b, "move", id=game, move="e2e4")["valid"])
        self.assertFalse(self.room(a, "move", id=game, move="e2e5")["valid"])
        for key, move in [(a, "f2f3"), (b, "e7e5"), (a, "g2g4"), (b, "d8h4")]:
            result = self.room(key, "move", id=game, move=move)
            self.assertTrue(result["valid"])
        self.assertEqual((result["reason"], result["winner"]), ("CHECKMATE", -1))
        self.assertEqual(self.room(a, "state", id=game)["log"], result["log"])
        self.assertIn("1. f3 e5\n2. g4 Qh4#\n", result["log"])
        self.assertEqual(self.room(a, "resign", id=game)["reason"], "CHECKMATE")
        self.assertEqual(self.room(a, "back", id=game)["self"]["score"], 39)
        self.assertEqual(self.room(b, "back", id=game)["self"]["score"], 45)
        self.assertEqual(len(self.room(c, "list")["players"]), 2)
        invite = self.room(b, "send", id=aid)["invites"][0]["id"]
        again = self.room(a, "accept", id=invite)["match"]["id"]
        self.assertNotEqual(again, game)
        self.assertEqual(self.room(a, "resign", id=again)["winner"], 1)
        self.assertEqual(self.room(b, "state", id=again)["reason"], "RESIGNED")

    def test_room_notices_belong_to_invites(self):
        (a, aid), (b, bid), (c, cid) = self.join_tabs(3)
        first = self.room(a, "send", id=bid)["invites"][0]["id"]
        self.room(a, "cancel", id=first)
        second = self.room(c, "send", id=bid)["invites"][0]["id"]
        self.room(c, "cancel", id=second)
        third = self.room(a, "send", id=bid)["invites"][0]["id"]
        data = self.room(b, "list")
        self.assertEqual(data["events"], [
            {"id": first, "peer": aid, "code": "CANCELLED"},
            {"id": second, "peer": cid, "code": "CANCELLED"}])
        self.assertEqual([v["id"] for v in data["invites"]], [third])
        self.assertEqual(self.room(b, "list")["events"], [])

    def test_room_long_history_and_complete_log(self):
        (a, _), (b, bid) = self.join_tabs(2)
        invite = self.room(a, "send", id=bid)["invites"][0]["id"]
        game = self.room(b, "accept", id=invite)["match"]["id"]
        # Cycles of 6 and 8 moves repeat jointly after 48 plies.
        white = "g1f3 f3h4 b1c3 h4f3 f3g1 c3b1".split()
        black = "g8f6 f6h5 b8c6 c6a5 h5f6 f6g8 a5c6 c6b8".split()
        moves = []
        for file in "degb":
            for i in range(72):
                moves.extend([white[i % 6], black[i % 8]])
            moves.extend([file+"2"+file+"3", file+"7"+file+"6"])
        for i, move in enumerate(moves):
            data = self.room((a,b)[i%2], "move", id=game, move=move)
            self.assertTrue(data["valid"], (i+1, move, data["reason"]))
        result = self.room(b, "resign", id=game)
        self.assertEqual(result["moves"], moves)
        self.assertTrue(result["logSaved"])
        self.assertEqual(len(result["log"].encode()), result["logSize"])
        self.assertRegex(result["log"], r"\n292\. \S+ b6\nRESULT ")
        self.assertEqual(self.room(a, "state", id=game)["log"], result["log"])

    def test_finished_scores_survive_departure(self):
        (black, black_id), = self.join_tabs(1)
        white = secrets.token_hex(16)
        self.room(white, "join")
        invite = self.room(white, "send", id=black_id)["invites"][0]["id"]
        game = self.room(black, "accept", id=invite)["match"]["id"]
        self.room(white, "leave")
        result = self.room(black, "state", id=game)
        self.assertEqual(result["scores"], {
            "white": {"before": 42, "after": 39},
            "black": {"before": 42, "after": 45},
        })
        self.assertEqual(self.room(black, "back", id=game)["self"]["score"], 45)

    def test_room_claim_draw_requires_turn(self):
        (a, _), (b, bid) = self.join_tabs(2)
        invite = self.room(a, "send", id=bid)["invites"][0]["id"]
        game = self.room(b, "accept", id=invite)["match"]["id"]
        self.assertEqual(self.room(a, "claim", id=game)["error"], "NO_CLAIM")
        for i, move in enumerate(["g1f3","g8f6","f3g1","f6g8"]*2):
            data = self.room((a,b)[i%2], "move", id=game, move=move)
        self.assertEqual(data["claim"], "THREEFOLD")
        self.assertEqual(self.room(b, "claim", id=game)["error"], "NO_CLAIM")
        result = self.room(a, "claim", id=game)
        self.assertEqual((result["winner"],result["reason"]), (0,"THREEFOLD"))
        self.assertEqual(result["scores"], {
            "white": {"before": 42, "after": 42},
            "black": {"before": 42, "after": 42},
        })
        self.assertIn("RESULT 1/2-1/2", result["log"])
        self.assertEqual(self.room(b, "resign", id=game)["reason"], "THREEFOLD")
        for key in [a,b]:
            self.assertEqual(self.room(key, "back", id=game)["self"]["score"], 42)

    def test_fivefold_and_undo(self):
        cycle = ["g1f3","g8f6","f3g1","f6g8"]
        game = self.game_request("start")["id"]
        for i,move in enumerate(cycle*4):
            data = self.game_request("move", id=game, move=move)
            self.assertEqual(data["ended"], i == 15)
        self.assertEqual(data["reason"], "FIVEFOLD")
        self.assertEqual(self.state(",".join(cycle*4))["status"], 7)
        self.assertFalse(self.game_request("undo", id=game)["ended"])
        self.assertEqual(self.game_request("move", id=game, move="f6g8")["reason"], "FIVEFOLD")
        fifty = self.game_request("start", scenario="seventyfive")
        self.assertEqual(fifty["claim"], "FIFTY")
        self.assertEqual(self.game_request("claim", id=fifty["id"])["reason"], "FIFTY")

    def test_ranking_after_result_and_recheck_on_accept(self):
        tabs = self.join_tabs(13)
        a, _ = tabs[0]
        x, xid = tabs[10]
        c, cid = tabs[11]
        y, yid = tabs[12]
        # X drops below C after losing to A, putting C within reach of A.
        v = self.room(a, "send", id=xid)["invites"][0]["id"]
        g = self.room(x, "accept", id=v)["match"]["id"]
        self.room(x, "resign", id=g)
        self.room(a, "back", id=g)
        self.room(x, "back", id=g)
        self.assertEqual(self.room(x, "list")["self"]["rank"], 13)
        self.assertEqual(self.room(a, "list")["self"]["rank"], 1)
        self.assertEqual(self.room(a, "send", id=xid)["error"], "RANK_GAP")
        self.assertEqual(self.room(c, "list")["self"]["rank"], 11)
        waiting = self.room(a, "send", id=cid)["invites"][0]["id"]
        # X beats Y and regains its place above C. The old invitation is now invalid.
        v = self.room(x, "send", id=yid)["invites"][0]["id"]
        g = self.room(y, "accept", id=v)["match"]["id"]
        self.room(y, "resign", id=g)
        self.room(x, "back", id=g)
        self.room(y, "back", id=g)
        self.assertEqual(self.room(c, "list")["self"]["rank"], 12)
        self.assertEqual(self.room(c, "accept", id=waiting)["error"], "RANK_GAP")
        self.assertFalse(self.room(a, "list")["invites"])

    def test_sixteen_sessions_eight_games(self):
        tabs = self.join_tabs(16)
        self.assertEqual(len(self.room(tabs[0][0], "list")["players"]), 15)
        with self.assertRaises(HTTPError) as error:
            self.room(secrets.token_hex(16), "join")
        self.assertEqual(error.exception.code, 503)

        def pair(i):
            (a, _), (b, bid) = tabs[i:i+2]
            invite = self.room(a, "send", id=bid)["invites"][0]["id"]
            game = self.room(b, "accept", id=invite)["match"]["id"]
            return a,b,game

        def finish(pair):
            a,b,game = pair
            for i, move in enumerate(["e2e4","e7e5","g1f3","b8c6"]):
                self.assertTrue(self.room((a,b)[i%2], "move", id=game, move=move)["valid"])
            first = self.room(b, "resign", id=game)
            second = self.room(a, "resign", id=game)
            self.assertEqual(first["winner"], 1)
            self.assertEqual(second["log"], first["log"])
            self.assertEqual(first["log"].encode(), (self.workdir / "logs" / ("match_"+game+".log")).read_bytes())
            self.assertEqual(self.room(a, "back", id=game)["self"]["score"], 45)
            self.assertEqual(self.room(b, "back", id=game)["self"]["score"], 39)

        with ThreadPoolExecutor(8) as pool:
            games = list(pool.map(pair, range(0,16,2)))
            self.assertEqual(len({g for a,b,g in games}), 8)
            self.assertFalse(self.room(tabs[0][0], "list")["players"])
            list(pool.map(finish, games))

    def test_ten_accept_races(self):
        (a, aid), (b, bid), (c, cid) = self.join_tabs(3)
        with ThreadPoolExecutor(2) as pool:
            for _ in range(10):
                invites = [self.room(p, "send", id=bid)["invites"][0]["id"] for p in (a,c)]
                result = list(pool.map(lambda v: self.room(b, "accept", id=v), invites))
                self.assertEqual(sorted(r["error"] for r in result), ["", "NOT_FOUND"])
                match = result[0]["match"]
                self.assertEqual(match["id"], result[1]["match"]["id"])
                winner = {aid:a, cid:c}[match["opponent"]["id"]]
                self.room(b, "resign", id=match["id"])
                for key in (winner,b):
                    self.room(key, "back", id=match["id"])

    def test_room_timeout(self):
        (a, _), (b, bid) = self.join_tabs(2)
        invite = self.room(a, "send", id=bid, durationMs=6000)["invites"][0]["id"]
        game = self.room(b, "accept", id=invite)["match"]["id"]
        time.sleep(6.1)
        result = self.room(a, "move", id=game, move="e2e4")
        self.assertEqual((result["reason"], result["winner"], result["whiteMs"]), ("TIMEOUT", -1, 0))

    def test_utf8_and_assets(self):
        for path, expected in [("/", "Cờ vua trực tuyến"), ("/lab", "Tự chơi"), ("/preview", "Cờ vua"), ("/chess-lab.js", "chiếu"), ("/pieces.js", "Tượng")]:
            with self.subTest(path=path), urlopen(self.base + path) as response:
                self.assertIn("charset=utf-8", response.headers["Content-Type"])
                content = response.read().decode("utf-8")
                self.assertIn(expected, content)
        with urlopen(self.base + "/preview") as response:
            content = response.read().decode("utf-8")
            self.assertRegex(content, r'<meta\s+charset="utf-8"\s*/?>')
            self.assertNotIn("mark.textContent = glyph", content)
            self.assertIn("mark.innerHTML = ChessPieces.render(piece)", content)

    def test_app_assets(self):
        for filename in ["app.js", "auth.js", "network.js", "lobby.js", "board.js", "result.js", "history.js", "app.css"]:
            with self.subTest(file=filename), urlopen(self.base + "/" + filename) as response:
                self.assertIn("charset=utf-8", response.headers["Content-Type"])
                self.assertEqual(response.read(), (ROOT / "client" / filename).read_bytes())

    def test_piece_images_and_preview_script(self):
        for image in sorted((ROOT / "res" / "pieces").glob("*/*.png")):
            path = "/" + image.relative_to(ROOT).as_posix()
            with self.subTest(path=path), urlopen(self.base + path) as response:
                self.assertEqual(response.headers["Content-Type"], "image/png")
                self.assertEqual(response.read(), image.read_bytes())
        with urlopen(self.base + "/client/pieces.js") as response:
            self.assertEqual(response.read(), (ROOT / "client" / "pieces.js").read_bytes())
        for path in ["/res/pieces/white/missing.png", "/res/pieces/white/../../../server/chess.c"]:
            with self.subTest(path=path), self.assertRaises(HTTPError) as error:
                urlopen(self.base + path)
            self.assertEqual(error.exception.code, 404)

    def test_initial_and_replay(self):
        initial = self.state()
        self.assertEqual(len(initial["legal"]), 20)
        self.assertEqual(self.piece(initial, "e2"), "P")
        moved = self.state("e2e4,e7e5,g1f3")
        self.assertTrue(moved["valid"])
        self.assertEqual(moved["played"], 3)
        self.assertEqual(moved["turn"], -1)
        self.assertEqual(self.piece(moved, "f3"), "N")
        self.assertEqual(self.state()["board"], initial["board"])

    def test_illegal_move_keeps_accepted_position(self):
        initial = self.state()
        rejected = self.state("e2e5")
        self.assertFalse(rejected["valid"])
        self.assertEqual(rejected["board"], initial["board"])
        self.assertEqual(rejected["played"], 0)
        accepted = self.state("e2e4")
        rejected = self.state("e2e4,d2d4")
        self.assertFalse(rejected["valid"])
        self.assertEqual(rejected["played"], 1)
        self.assertEqual(rejected["board"], accepted["board"])

    def test_castling_both_sides(self):
        state = self.state("e1g1,e8c8", "castle")
        self.assertTrue(state["valid"])
        for square, piece in [("g1","K"),("f1","R"),("c8","k"),("d8","r")]:
            self.assertEqual(self.piece(state,square),piece)

    def test_en_passant_and_expiration(self):
        state = self.state("e5d6", "enpassant")
        self.assertTrue(state["valid"])
        self.assertEqual(self.piece(state,"d6"),"P")
        self.assertEqual(self.piece(state,"d5"),".")
        expired = self.state("e1f1,e8f8,e5d6","enpassant")
        self.assertFalse(expired["valid"])
        self.assertEqual(expired["played"],2)

    def test_pin(self):
        state = self.state("e2f2","pin")
        self.assertFalse(state["valid"])
        self.assertEqual(self.piece(state,"e2"),"R")

    def test_four_promotions_and_required_choice(self):
        for piece in "qrbn":
            with self.subTest(piece=piece):
                state = self.state("a7a8"+piece,"promotion")
                self.assertTrue(state["valid"])
                self.assertEqual(self.piece(state,"a8"),piece.upper())
        self.assertFalse(self.state("a7a8","promotion")["valid"])

    def test_mate_and_stop(self):
        state = self.state("g6g7","mate")
        self.assertTrue(state["valid"])
        self.assertEqual(state["status"],2)
        self.assertEqual(state["legal"],[])
        stopped = self.state("g6g7,h8h7","mate")
        self.assertFalse(stopped["valid"])
        self.assertEqual(stopped["error"],"GAME_OVER")
        self.assertEqual(stopped["played"],1)

    def test_stalemate_and_seventyfive(self):
        self.assertEqual(self.state(scenario="stalemate")["status"],4)
        state = self.state("a1a2","seventyfive")
        self.assertEqual(state["status"],6)
        self.assertEqual(state["halfmove"],150)

    def test_missing_and_unknown_routes(self):
        for path, status in [("/api/state?scenario=bad",400),("/missing",404),("/../server/chess.c",404)]:
            with self.subTest(path=path), self.assertRaises(HTTPError) as error:
                urlopen(self.base+path)
            self.assertEqual(error.exception.code,status)
        with self.assertRaises(HTTPError) as error:
            urlopen(Request(self.base+"/api/state",data=b"",method="POST"))
        self.assertEqual(error.exception.code,405)

    def test_other_tab_while_header_is_incomplete(self):
        with socket.create_connection(("127.0.0.1",self.port),timeout=3) as slow:
            slow.sendall(b"GET /api/state HTTP/1.1\r\nHost: localhost\r\n")
            time.sleep(0.04)
            with urlopen(self.base+"/api/state", timeout=1) as response:
                self.assertEqual(json.load(response)["played"], 0)
            slow.sendall(b"\r\n")
            self.assertIn(b"200 OK", slow.recv(512))

    def test_split_http_headers(self):
        with socket.create_connection(("127.0.0.1",self.port),timeout=3) as client:
            client.sendall(b"GET /api/state HTTP/1.1\r\nHost: 127.0.0.1\r\n")
            time.sleep(0.02)
            client.sendall(b"Connection: close\r\n\r\n")
            result = b""
            while True:
                chunk = client.recv(4096)
                if not chunk:
                    break
                result += chunk
        header, body = result.split(b"\r\n\r\n",1)
        self.assertIn(b"200 OK",header)
        self.assertEqual(len(json.loads(body)["legal"]),20)

    def game_request(self, action="", **values):
        path = "/api/game" + ("/" + action if action else "")
        request = Request(self.base + path + "?" + urlencode(values),
                          data=b"" if action else None,
                          method="POST" if action else "GET")
        with urlopen(request) as response:
            return json.load(response)

    def test_game_default_and_configured_times(self):
        default = self.game_request("start")
        self.assertEqual(default["durationMs"],1200000)
        self.assertGreater(default["whiteMs"],1199000)
        self.assertEqual(default["blackMs"],1200000)
        short = self.game_request("start",durationMs=5000,scenario="initial")
        self.assertEqual(short["durationMs"],5000)
        time.sleep(0.06)
        ticking = self.game_request(id=short["id"])
        self.assertLess(ticking["whiteMs"],short["whiteMs"])
        self.assertEqual(ticking["blackMs"],5000)
        changed = self.game_request("move",id=short["id"],move="e2e4")
        self.assertTrue(changed["valid"])
        self.assertEqual(changed["turn"],-1)
        time.sleep(0.06)
        black_turn = self.game_request(id=short["id"])
        self.assertEqual(black_turn["whiteMs"],changed["whiteMs"])
        self.assertLess(black_turn["blackMs"],changed["blackMs"])

    def test_illegal_move_does_not_reset_clock(self):
        game = self.game_request("start",durationMs=5000)
        time.sleep(0.03)
        first = self.game_request("move",id=game["id"],move="e2e5")
        self.assertFalse(first["valid"])
        self.assertEqual(first["played"],0)
        self.assertLess(first["whiteMs"],game["whiteMs"])
        time.sleep(0.03)
        second = self.game_request("move",id=game["id"],move="e2e5")
        self.assertLess(second["whiteMs"],first["whiteMs"])
        self.assertEqual(second["blackMs"],5000)
        self.assertEqual(second["board"],game["board"])

    def test_white_flag_falls_and_late_move_is_rejected(self):
        game = self.game_request("start",durationMs=1000)
        time.sleep(1.07)
        result = self.game_request(id=game["id"])
        self.assertTrue(result["ended"])
        self.assertEqual(result["winner"],-1)
        self.assertEqual(result["reason"],"TIMEOUT")
        self.assertEqual(result["whiteMs"],0)
        self.assertEqual(result["blackMs"],1000)
        late = self.game_request("move",id=game["id"],move="e2e4")
        self.assertFalse(late["valid"])
        self.assertEqual(late["error"],"GAME_OVER")
        self.assertEqual(late["board"],game["board"])
        self.assertEqual(late["legal"],[])

    def test_black_flag_falls(self):
        game = self.game_request("start",durationMs=1000)
        self.assertTrue(self.game_request("move",id=game["id"],move="e2e4")["valid"])
        time.sleep(1.07)
        result = self.game_request(id=game["id"])
        self.assertEqual(result["winner"],1)
        self.assertEqual(result["reason"],"TIMEOUT")
        self.assertEqual(result["blackMs"],0)
        self.assertGreater(result["whiteMs"],0)
        undo = self.game_request("undo",id=game["id"])
        self.assertFalse(undo["ended"])
        self.assertEqual(undo["played"],0)
        self.assertEqual(undo["turn"],1)
        self.assertGreater(undo["whiteMs"],900)
        self.assertEqual(undo["blackMs"],1000)

    def test_mate_does_not_turn_into_timeout(self):
        game = self.game_request("start",durationMs=1000,scenario="mate")
        mate = self.game_request("move",id=game["id"],move="g6g7")
        self.assertEqual(mate["reason"],"CHECKMATE")
        self.assertEqual(mate["winner"],1)
        self.assertTrue(mate["ended"])
        time.sleep(1.07)
        frozen = self.game_request(id=game["id"])
        self.assertEqual(frozen["reason"],"CHECKMATE")
        self.assertEqual(frozen["whiteMs"],mate["whiteMs"])
        self.assertEqual(frozen["blackMs"],mate["blackMs"])

    def test_undo_restores_position_and_turn_time(self):
        game = self.game_request("start",durationMs=5000)
        time.sleep(0.03)
        white = self.game_request("move",id=game["id"],move="e2e4")
        time.sleep(0.03)
        self.game_request("move",id=game["id"],move="e7e5")
        undo = self.game_request("undo",id=game["id"])
        self.assertEqual(undo["played"],1)
        self.assertEqual(undo["board"],white["board"])
        self.assertEqual(undo["whiteMs"],white["whiteMs"])
        self.assertGreater(undo["blackMs"],4800)
        initial = self.game_request("undo",id=game["id"])
        self.assertEqual(initial["played"],0)
        self.assertEqual(initial["turn"],1)
        self.assertGreater(initial["whiteMs"],4800)
        self.assertEqual(initial["blackMs"],5000)
        self.assertEqual(initial["board"],game["board"])

    def test_timed_games_are_independent_and_replaceable(self):
        a = self.game_request("start",durationMs=1000)
        b = self.game_request("start",durationMs=5000)
        self.game_request("move",id=a["id"],move="e2e4")
        self.assertEqual(self.game_request(id=b["id"])["played"],0)
        replacement = self.game_request("start",durationMs=3000,replace=a["id"])
        self.assertNotEqual(replacement["id"],a["id"])
        with self.assertRaises(HTTPError) as error:
            self.game_request(id=a["id"])
        self.assertEqual(error.exception.code,404)
        self.assertEqual(self.game_request(id=b["id"])["durationMs"],5000)

    def test_invalid_clock_settings_and_methods(self):
        for value in ["0","-1","10800001","bad",""]:
            with self.subTest(value=value), self.assertRaises(HTTPError) as error:
                self.game_request("start",durationMs=value)
            self.assertEqual(error.exception.code,400)
        with self.assertRaises(HTTPError) as error:
            urlopen(self.base+"/api/game/start")
        self.assertEqual(error.exception.code,405)
        draw = self.game_request("start",scenario="stalemate",durationMs=5000)
        self.assertTrue(draw["ended"])
        self.assertEqual(draw["winner"],0)
        self.assertEqual(draw["reason"],"STALEMATE")
        time.sleep(0.02)
        frozen = self.game_request(id=draw["id"])
        self.assertEqual(frozen["whiteMs"],5000)
        self.assertEqual(frozen["blackMs"],5000)

    def test_white_resigns_with_legal_moves_and_time_left(self):
        game = self.game_request("start",durationMs=5000)
        self.assertGreater(len(game["legal"]),0)
        time.sleep(0.03)
        result = self.game_request("resign",id=game["id"])
        self.assertTrue(result["valid"])
        self.assertTrue(result["ended"])
        self.assertEqual(result["winner"],-1)
        self.assertEqual(result["reason"],"RESIGNED")
        self.assertEqual(result["played"],0)
        self.assertEqual(result["board"],game["board"])
        self.assertGreater(result["whiteMs"],0)
        self.assertLess(result["whiteMs"],5000)
        self.assertEqual(result["blackMs"],5000)
        self.assertEqual(result["legal"],[])
        time.sleep(0.04)
        frozen = self.game_request(id=game["id"])
        self.assertEqual(frozen["whiteMs"],result["whiteMs"])
        self.assertEqual(frozen["blackMs"],result["blackMs"])
        repeated = self.game_request("resign",id=game["id"])
        self.assertFalse(repeated["valid"])
        self.assertEqual(repeated["error"],"GAME_OVER")
        self.assertEqual(repeated["winner"],-1)
        self.assertEqual(repeated["reason"],"RESIGNED")
        late = self.game_request("move",id=game["id"],move="e2e4")
        self.assertFalse(late["valid"])
        self.assertEqual(late["board"],game["board"])

    def test_black_resigns_and_lab_undo_reopens_previous_turn(self):
        game = self.game_request("start",durationMs=5000)
        self.game_request("move",id=game["id"],move="e2e4")
        result = self.game_request("resign",id=game["id"])
        self.assertEqual(result["winner"],1)
        self.assertEqual(result["reason"],"RESIGNED")
        self.assertEqual(result["moves"],["e2e4"])
        undo = self.game_request("undo",id=game["id"])
        self.assertFalse(undo["ended"])
        self.assertEqual(undo["turn"],1)
        self.assertEqual(undo["played"],0)
        self.assertEqual(undo["board"],game["board"])
        again = self.game_request("resign",id=game["id"])
        self.assertEqual(again["winner"],-1)

    def test_resignation_after_deadline_keeps_timeout_result(self):
        game = self.game_request("start",durationMs=1000)
        time.sleep(1.07)
        result = self.game_request("resign",id=game["id"])
        self.assertFalse(result["valid"])
        self.assertEqual(result["reason"],"TIMEOUT")
        self.assertEqual(result["winner"],-1)
        self.assertEqual(result["whiteMs"],0)

    def test_resignation_cannot_replace_mate_or_draw_and_requires_post(self):
        with self.assertRaises(HTTPError) as error:
            urlopen(self.base+"/api/game/resign?id=1")
        self.assertEqual(error.exception.code,405)
        draw = self.game_request("start",scenario="stalemate")
        rejected = self.game_request("resign",id=draw["id"])
        self.assertFalse(rejected["valid"])
        self.assertEqual(rejected["reason"],"STALEMATE")
        self.assertEqual(rejected["winner"],0)
        mate = self.game_request("start",scenario="mate")
        self.game_request("move",id=mate["id"],move="g6g7")
        rejected = self.game_request("resign",id=mate["id"])
        self.assertFalse(rejected["valid"])
        self.assertEqual(rejected["reason"],"CHECKMATE")
        self.assertEqual(rejected["winner"],1)

if __name__ == "__main__":
    unittest.main(verbosity=2)
