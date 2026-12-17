param(
    [string]$Compiler = "build/posix-qa/usr/bin/gcc.exe",
    [string]$Python = "python",
    [ValidateRange(1024,65535)][int]$Port = 8080,
    [switch]$Test
)
# The online server needs MSYS POSIX GCC and libxcrypt, not MinGW.
$ErrorActionPreference = "Stop"
$oldPath = $env:Path
$oldModule = $env:PLAYWRIGHT_MODULE
$oldServer = $env:CHESS_TEST_SERVER
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    if (!(Test-Path -LiteralPath $Compiler -PathType Leaf)) {
        throw "Set -Compiler to MSYS POSIX gcc.exe with libxcrypt, or use make in Linux/WSL."
    }
    $gcc = (Resolve-Path -LiteralPath $Compiler).Path
    $env:Path = (Split-Path -Parent $gcc) + ";" + $oldPath
    New-Item -ItemType Directory -Path build -Force | Out-Null
    $target = if ($Test) { "build/chess_server_test.exe" } else { "build/chess_server.exe" }
    & $gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 server/main.c server/network.c `
        server/account.c server/history.c server/room.c server/protocol.c server/chess.c server/lobby.c `
        server/game.c server/log.c -lcrypt -o $target
    if ($LASTEXITCODE) { throw "Server compilation failed" }
    if ($Test) {
        if (!$env:PLAYWRIGHT_MODULE) {
            $env:PLAYWRIGHT_MODULE = (Resolve-Path build/browser-qa/node_modules/playwright-core).Path
        }
        $env:CHESS_TEST_SERVER = (Resolve-Path -LiteralPath $target).Path
        & $Python -B -X utf8 tests/test_acceptance.py
        if ($LASTEXITCODE) { throw "TCP tests failed" }
        & $Python -B -X utf8 tests/online_server.py
        if ($LASTEXITCODE) { throw "Browser tests failed" }
    } else {
        New-Item -ItemType Directory -Path data,logs -Force | Out-Null
        & ".\$target" $Port
        if ($LASTEXITCODE) { throw "Server exited with code $LASTEXITCODE" }
    }
} finally {
    $env:Path = $oldPath
    $env:PLAYWRIGHT_MODULE = $oldModule
    $env:CHESS_TEST_SERVER = $oldServer
    Pop-Location
}
