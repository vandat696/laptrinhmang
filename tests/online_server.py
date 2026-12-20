"""Disposable real server for the TCP and account browser tests."""
import os
import shutil
import socket
import subprocess
import tempfile
from contextlib import contextmanager
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HOST = "127.0.0.1"
WINDOWS = os.name == "nt"


@contextmanager
def workspace():
    with tempfile.TemporaryDirectory(dir=ROOT / "build", prefix="online-") as tmp:
        folder = Path(tmp)
        for name in ("data", "logs"):
            (folder / name).mkdir()
        for name in ("client", "res/pieces", "res/icons"):
            shutil.copytree(ROOT / name, folder / name)
        yield folder


@contextmanager
def server(folder):
    with socket.socket() as probe:
        probe.bind((HOST, 0))
        port = probe.getsockname()[1]
    exe = ROOT / "build" / ("chess_server.exe" if WINDOWS else "chess_server")
    exe = os.environ.get("CHESS_TEST_SERVER", exe)
    with subprocess.Popen([exe, str(port)], cwd=folder, stdout=subprocess.PIPE,
                          creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)) as proc:
        if not proc.stdout.readline().startswith(b"Chess server"):
            raise RuntimeError("Cannot start chess server")
        try:
            yield port
        finally:
            if proc.poll() is not None:
                raise RuntimeError(f"Server stopped early ({proc.returncode})")
            proc.terminate()
            # TerminateProcess on Windows cannot invoke the POSIX signal handler.
            code = proc.wait(timeout=5)
            if code != (1 if WINDOWS else 0):
                raise RuntimeError(f"Server exit code {code}")


if __name__ == "__main__":
    with workspace() as tmp, server(tmp) as port:
        env = dict(os.environ, CHESS_APP_URL=f"http://{HOST}:{port}",
                   CHESS_LOG_DIR=str(tmp / "logs"))
        subprocess.run(["node", "tests/account_browser.cjs"], cwd=ROOT, env=env, check=True)
