param([string]$Compiler = "gcc", [ValidateRange(1024,65535)][int]$Port = 8020)
$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $repoRoot
try {
    New-Item -ItemType Directory -Path build -Force | Out-Null
    & $Compiler -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 server/chess.c server/lobby.c server/game.c server/log.c server/room.c server/protocol.c tests/lobby_lab.c tests/chess_lab_server.c -lws2_32 -o build/chess_lab_server.exe
    if ($LASTEXITCODE -ne 0) { throw "C compilation failed: $LASTEXITCODE" }
    Write-Host "Open http://127.0.0.1:$Port/ in your browser. Ctrl+C stops the server."
    & .\build\chess_lab_server.exe $Port
    if ($LASTEXITCODE -ne 0) { throw "Chess lab stopped: $LASTEXITCODE" }
} finally {
    Pop-Location
}
