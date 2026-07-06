# Check for required tools
$missing = @()
foreach ($tool in @('gcc', 'windres')) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        $missing += $tool
    }
}

if ($missing.Count -gt 0) {
    Write-Error "Required tool(s) not found: $($missing -join ', ')"
    Write-Host ""
    Write-Host "Install GCC and windres via WinLibs (MinGW-W64, UCRT runtime):"
    Write-Host "  https://winlibs.com"
    Write-Host ""
    Write-Host "Download the latest Win64 UCRT release, extract to a directory"
    Write-Host "such as C:\Apps\MinGW64, then add its bin\ folder to your PATH:"
    Write-Host '  $env:PATH = "C:\Apps\MinGW64\bin;" + $env:PATH'
    Write-Host ""
    Write-Host "Restart your terminal and re-run this script."
    exit 1
}

$ErrorActionPreference = 'Stop'

New-Item -ItemType Directory -Force -Path build | Out-Null

Write-Host "Compiling resources..."
Push-Location res
windres -I../include -DUSE_RICH_EDIT metapad.rc -o ../build/metapad.res -O coff
Pop-Location

Write-Host "Compiling sources..."
gcc -DUSE_RICH_EDIT -DBUILD_METAPAD_UNICODE -D__GNUWIN32__ -DNDEBUG -DWIN32 -D_WINDOWS -O2 `
    -ffunction-sections -fdata-sections `
    -Iinclude `
    -c src/metapad.c src/options.c src/fileio.c src/ui.c src/search.c `
       src/dialogs.c src/print.c src/cencode.c src/cdecode.c

Move-Item -Force metapad.o, options.o, fileio.o, ui.o, search.o, dialogs.o, print.o, cencode.o, cdecode.o build/

Write-Host "Linking..."
gcc build/metapad.o build/options.o build/fileio.o build/ui.o build/search.o `
    build/dialogs.o build/print.o build/cencode.o build/cdecode.o build/metapad.res `
    -o build/metapad.exe `
    -lcomctl32 -lkernel32 -luser32 -lgdi32 -lcomdlg32 -ladvapi32 -lshell32 `
    -mwindows "-Wl,--gc-sections" -s

Write-Host "Done: build/metapad.exe"
