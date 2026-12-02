param(
    [string]$GameExe = "eldorado.exe",
    [int]$Bots = 4
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

$dll      = "$root\dll\build\Release\eldorado_bots.dll"
$injector = "$root\tools\build\Release\injector.exe"
$trainer  = "$root\python\trainer.py"
$db       = "$root\python\bots.sqlite3"

if (!(Test-Path $dll))      { throw "No encuentro la DLL: $dll. Ejecuta scripts\build.ps1 primero." }
if (!(Test-Path $injector)) { throw "No encuentro el inyector: $injector. Ejecuta scripts\build.ps1 primero." }

Write-Host "==> Iniciando trainer (Ctrl+C para cerrar)" -ForegroundColor Cyan
$trainerProc = Start-Process python -ArgumentList @($trainer, "--bots", $Bots, "--db", $db) -PassThru

Start-Sleep -Seconds 1

Write-Host "==> Inyectando en $GameExe" -ForegroundColor Cyan
& $injector $GameExe $dll
if ($LASTEXITCODE -ne 0) {
    Write-Warning "La inyección falló. Cierra el trainer si no lo vas a usar."
    exit $LASTEXITCODE
}

Write-Host "Listo. El trainer sigue corriendo en otra ventana/proceso." -ForegroundColor Green
Write-Host "Para ver la evolución: sqlite3 $db `"SELECT * FROM bots;`""
