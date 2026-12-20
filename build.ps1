$ErrorActionPreference = 'Stop'
Push-Location "$PSScriptRoot"
try {
    $out = 'artifacts\native'
    New-Item -ItemType Directory -Path $out -Force | Out-Null
    windres native\app.rc -O coff -o "$out\icon.o"
    if ($LASTEXITCODE) { throw 'Resource build failed' }
    g++ -std=c++17 -municode -mwindows -DUNICODE -D_UNICODE -Wall -Wextra -Os -static -s native\main.cpp "$out\icon.o" -lgdi32 -lshell32 -lcomdlg32 -lcomctl32 -lgdiplus -lole32 -luuid -ladvapi32 -o "$out\QuickNote.exe"
    if ($LASTEXITCODE) { throw 'C++ build failed' }
} finally { Pop-Location }
