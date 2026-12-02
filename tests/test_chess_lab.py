"""Integration tests for the standalone C HTTP chess lab.
Build via run_chess_lab.ps1 first. This suite starts/stops its own C process.
"""
import json
import os
from pathlib import Path
import socket
import subprocess
import time
import unittest
from urllib.error import HTTPError
from urllib.request import urlopen, Request

ROOT = Path(__file__).resolve().parents[1]

class ChessLabTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        executable = ROOT / "build" / ("chess_lab_server.exe" if os.name == "nt" else "chess_lab_server")
        if not executable.exists():
            raise RuntimeError("Build chess_lab_server first")
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            cls.port = probe.getsockname()[1]
        cls.base = "http://127.0.0.1:" + str(cls.port)
        cls.process = subprocess.Popen(
            [str(executable), str(cls.port)], cwd=ROOT,
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
        )
        try:
            for _ in range(50):
                try:
                    with urlopen(cls.base + "/api/state", timeout=1):
                        return
                except OSError:
                    if cls.process.poll() is not None:
                        raise RuntimeError("C lab server exited during startup")
                    time.sleep(0.05)
            raise RuntimeError("C lab server did not start")
        except BaseException:
            cls.process.terminate()
            cls.process.wait(timeout=5)
            raise

    @classmethod
    def tearDownClass(cls):
        cls.process.terminate()
        cls.process.wait(timeout=5)

    def state(self, moves="", scenario="initial"):
        with urlopen(self.base + "/api/state?scenario=" + scenario + "&moves=" + moves) as response:
            self.assertIn("application/json", response.headers["Content-Type"])
            return json.load(response)

    def piece(self, state, square):
        return state["board"][(int(square[1])-1)*8 + ord(square[0])-ord("a")]

    def test_utf8_and_assets(self):
        for path, expected in [("/", "Tự chơi"), ("/preview", "Cờ vua"), ("/chess-lab.js", "Chiếu"), ("/pieces.js", "Tượng")]:
            with self.subTest(path=path), urlopen(self.base + path) as response:
                self.assertIn("charset=utf-8", response.headers["Content-Type"])
                content = response.read().decode("utf-8")
                self.assertIn(expected, content)
        with urlopen(self.base + "/preview") as response:
            content = response.read().decode("utf-8")
            self.assertIn('<meta charset="utf-8">', content)
            self.assertNotIn("mark.textContent = glyph", content)
            self.assertIn("mark.innerHTML = ChessPieces.render(piece)", content)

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

if __name__ == "__main__":
    unittest.main(verbosity=2)
