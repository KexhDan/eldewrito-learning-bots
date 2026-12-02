# Build the 32-bit DLL and injector.
# Requires: Visual Studio with "Desktop development with C++" (x86) or
#           Build Tools for Visual Studio.

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

function Build-CMake($src, $build, $arch) {
    Write-Host "==> Configurando $src ($arch)" -ForegroundColor Cyan
    cmake -S $src -B $build -A $arch
    if ($LASTEXITCODE -ne 0) { throw "cmake configure falló en $src" }

    Write-Host "==> Compilando $src" -ForegroundColor Cyan
    cmake --build $build --config Release
    if ($LASTEXITCODE -ne 0) { throw "cmake build falló en $src" }
}

Build-CMake "$root\dll"   "$root\dll\build"   "Win32"
Build-CMake "$root\tools" "$root\tools\build" "Win32"

Write-Host "`nArtefactos:" -ForegroundColor Green
Write-Host "  DLL:      $root\dll\build\Release\eldorado_bots.dll"
Write-Host "  Injector: $root\tools\build\Release\injector.exe"
Write-Host "  Config:   copia dll\offsets.ini.template junto a la DLL y renómbralo a offsets.ini"
