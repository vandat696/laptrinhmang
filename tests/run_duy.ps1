param([string]$Compiler = "gcc")
$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $repoRoot
try {
    New-Item -ItemType Directory -Path build/duy/logs -Force | Out-Null
    & $Compiler -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 `
        server/chess.c server/game.c server/log.c tests/test_duy.c `
        -o build/duy/test_duy.exe
    if ($LASTEXITCODE -ne 0) { throw "C compilation failed: $LASTEXITCODE" }
    Set-Location -LiteralPath .\build\duy
    & .\test_duy.exe
    if ($LASTEXITCODE -ne 0) { throw "C tests failed: $LASTEXITCODE" }
} finally {
    Pop-Location
}
