param([string]$Compiler = "gcc", [string]$Python = "python", [switch]$WithWSL,
      [ValidateRange(1024,65534)][int]$Port = 8051,
      [ValidateRange(1,2)][int]$Rounds = 2)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$previousModule = $env:PLAYWRIGHT_MODULE
$previousApp = $env:CHESS_APP_URL
$previousLab = $env:CHESS_LAB_URL
Push-Location -LiteralPath $root
try {
  $revision = git rev-parse --short HEAD
  if ($LASTEXITCODE) { throw "Could not read HEAD" }
  $folder = Join-Path $root ("build/review-" + $revision + "-" + [guid]::NewGuid().ToString("N"))
  New-Item -ItemType Directory -Path $folder | Out-Null
  Write-Output "Testing committed HEAD $revision in $folder"
  git archive --format=zip --output="$folder/source.zip" HEAD
  if ($LASTEXITCODE) { throw "Archive failed" }
  Expand-Archive -LiteralPath "$folder/source.zip" -DestinationPath "$folder/source"
  if (!$env:PLAYWRIGHT_MODULE) {
    $env:PLAYWRIGHT_MODULE=(Resolve-Path build/browser-qa/node_modules/playwright-core).Path
  }
  Set-Location -LiteralPath "$folder/source"
  New-Item -ItemType Directory -Path build -Force | Out-Null
  function Confirm-Run([string]$task) {
    if ($LASTEXITCODE -ne 0) { throw "Error $task" }
    Write-Output "OK $task"
  }
  $rules = @("server/chess.c", "server/lobby.c")
  $matchSources = @("server/game.c", "server/log.c")
  $labSources = $rules + $matchSources + @("server/room.c", "server/protocol.c", "tests/lobby_lab.c")
  foreach ($round in 1..$Rounds) {
    Write-Output "BEGIN round $round"
    $flags = @("-std=c11","-Wall","-Wextra","-Wpedantic","-Werror")
    if ($round -eq 1) { $flags += "-O2" } else { $flags += @("-O0","-g") }
    Get-ChildItem client/*.js,tests/*.cjs | ForEach-Object { node --check $_.FullName; if ($LASTEXITCODE) { throw $_.Name } }
    Write-Output "OK JS syntax"
    # The main server needs POSIX sockets and libcrypt.
    if ($WithWSL) {
      & wsl.exe --exec make -B test
      Confirm-Run 'Linux server build and tests'
    }
    & $Compiler @flags @rules tests/test_chess_and_lobby.c -o build/test_chess_and_lobby.exe
    Confirm-Run 'chess and lobby compile'
    & .\build\test_chess_and_lobby.exe
    Confirm-Run 'chess and lobby tests'
    & $Compiler @flags server/chess.c @matchSources tests/test_duy.c -o build/test_duy.exe
    Confirm-Run 'duy compile'
    & .\build\test_duy.exe
    Confirm-Run 'duy tests'
    & $Compiler @flags @labSources tests/test_integration.c -o build/integration.exe
    Confirm-Run 'integration compile'
    & .\build\integration.exe
    Confirm-Run 'integration tests'
    & $Compiler @flags @labSources tests/chess_lab_server.c -lws2_32 -o build/chess_lab_server.exe
    Confirm-Run 'lab compile'
    & $Python -X utf8 tests/test_chess_lab.py
    Confirm-Run 'HTTP'
    $qaPort = $Port + $round - 1
    $env:CHESS_APP_URL="http://127.0.0.1:$qaPort"
    $env:CHESS_LAB_URL=$env:CHESS_APP_URL+"/lab"
    $exe=(Resolve-Path build/chess_lab_server.exe).Path
    $server=Start-Process -FilePath $exe -ArgumentList "$qaPort" -WindowStyle Hidden -PassThru
    try {
      Start-Sleep -Milliseconds 500
      if ($server.HasExited) { throw 'Server failed' }
      foreach ($test in 'lobby_browser','app_browser','chess_lab_browser','chess_lab_clock_browser','chess_lab_resign_browser') {
        node "tests/$test.cjs"
        Confirm-Run $test
      }
    } finally {
      if (!$server.HasExited -and $server.Path -eq $exe) { Stop-Process -Id $server.Id }
    }
    Write-Output "END round $round"
  }
} finally {
  $env:PLAYWRIGHT_MODULE = $previousModule
  $env:CHESS_APP_URL = $previousApp
  $env:CHESS_LAB_URL = $previousLab
  Pop-Location
}
