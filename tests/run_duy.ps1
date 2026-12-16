param([string]$Compiler = "gcc")
$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $repoRoot
try {
    New-Item -ItemType Directory -Path build -Force | Out-Null
    & $Compiler -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 `
        server/chess.c server/game.c server/log.c tests/test_duy.c `
        -o build/test_duy.exe
    if ($LASTEXITCODE -ne 0) { throw "C compilation failed: $LASTEXITCODE" }
    & .\build\test_duy.exe
    if ($LASTEXITCODE -ne 0) { throw "C tests failed: $LASTEXITCODE" }
} finally {
    Pop-Location
}
