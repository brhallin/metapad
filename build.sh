#!/usr/bin/env bash
set -e

# Check for required tools
missing=()
for tool in gcc windres; do
    if ! command -v "$tool" &>/dev/null; then
        missing+=("$tool")
    fi
done

if [ ${#missing[@]} -gt 0 ]; then
    echo "Error: required tool(s) not found: ${missing[*]}"
    echo ""
    echo "Install GCC and windres via WinLibs (MinGW-W64, UCRT runtime):"
    echo "  https://winlibs.com"
    echo ""
    echo "Download the latest Win64 UCRT release, extract to a directory"
    echo "such as C:\\Apps\\MinGW64, then add its bin\\ folder to your PATH:"
    echo "  export PATH=\"/c/Apps/MinGW64/bin:\$PATH\""
    echo ""
    echo "Restart your terminal and re-run this script."
    exit 1
fi

mkdir -p build

echo "Compiling resources..."
(cd res && windres -I../include -DUSE_RICH_EDIT metapad.rc -o ../build/metapad.res -O coff)

echo "Compiling sources..."
gcc -DUSE_RICH_EDIT -DBUILD_METAPAD_UNICODE -D__GNUWIN32__ -DNDEBUG -DWIN32 -D_WINDOWS -O2 \
    -ffunction-sections -fdata-sections \
    -Iinclude \
    -c src/metapad.c src/options.c src/fileio.c src/ui.c src/search.c \
       src/dialogs.c src/print.c src/cencode.c src/cdecode.c

mv metapad.o options.o fileio.o ui.o search.o dialogs.o print.o cencode.o cdecode.o build/

echo "Linking..."
gcc build/metapad.o build/options.o build/fileio.o build/ui.o build/search.o \
    build/dialogs.o build/print.o build/cencode.o build/cdecode.o build/metapad.res \
    -o build/metapad.exe \
    -lcomctl32 -lkernel32 -luser32 -lgdi32 -lcomdlg32 -ladvapi32 -lshell32 \
    -mwindows -Wl,--gc-sections -s

echo "Done: build/metapad.exe"
