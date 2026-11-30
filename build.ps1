# Builds flashcards.exe next to anki_tool.py, using MSYS2's MinGW g++.
$ErrorActionPreference = "Stop"

# g++ needs its own folder on PATH to find its DLLs
$mingw = "C:\msys64\mingw64\bin"
if (Test-Path $mingw) { $env:PATH = "$mingw;$env:PATH" }

$sources = Get-ChildItem "$PSScriptRoot\src\*.cpp" | ForEach-Object { $_.FullName }

# -static lets the .exe run without the MSYS2 DLLs on PATH
g++ -std=c++17 -O2 -Wall -Wextra -static -o "$PSScriptRoot\flashcards.exe" $sources -lshell32
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "Built flashcards.exe"
