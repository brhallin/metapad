# metapad

This package contains the source code to metapad (version 3.51). What follows
is a few points I'd like to make regarding this distribution:

1. The metapad code has been released under the GNU General Public License.
   This fact directly impacts what you can and cannot do with the source code.
   See the file `COPYING-LICENSE.txt` (included in this distribution) which
   will explain things in detail.

2. This source code in its current state is uncommented, unmodular, and
   generally not very understandable for anyone that is not deeply familiar
   with it. All of the code is contained in one 8000 line file. Of course
   this is not the best way to write software that others may read (which was
   not a concern when I originally wrote it).

3. I no longer consider myself a win32 programming expert by any means. If you
   are confused by anything you find here please contact your local C/win32
   guru.

Hope you enjoy. That is all.

— Alexander Davidson, March 2009
<http://liquidninja.com/metapad>

---

## Building on 64-bit Windows (2026 notes)

The original build files target Dev-C++ / MinGW 3 (2009) and Visual Studio
2010 (32-bit). To build a working 64-bit executable with a modern toolchain,
the following changes were required in `metapad.c`.

### Compiler

Tested with GCC 15.2.0 via [WinLibs MinGW-W64 (UCRT runtime)](https://winlibs.com).

### Build commands

Two build scripts are included. Both check for `gcc` and `windres` and print
install instructions if either is missing. Output is written to
`build/metapad.exe`. The `build/` directory is excluded from version control
via `.gitignore`.

**Git Bash / POSIX shell:**

```sh
bash build.sh
```

**PowerShell:**

```powershell
.\build.ps1
```

> If PowerShell blocks the script due to execution policy, run:
> `powershell -ExecutionPolicy Bypass -File build.ps1`

<details>
<summary>Manual build steps</summary>

```sh
mkdir -p build
(cd res && windres -I../include -DUSE_RICH_EDIT metapad.rc -o ../build/metapad.res -O coff)

gcc -DUSE_RICH_EDIT -DBUILD_METAPAD_UNICODE -D__GNUWIN32__ -DNDEBUG -DWIN32 -D_WINDOWS -O2 \
    -ffunction-sections -fdata-sections \
    -Iinclude \
    -c src/metapad.c src/options.c src/fileio.c src/ui.c src/search.c \
       src/dialogs.c src/print.c src/cencode.c src/cdecode.c

mv metapad.o options.o fileio.o ui.o search.o dialogs.o print.o cencode.o cdecode.o build/

gcc build/metapad.o build/options.o build/fileio.o build/ui.o build/search.o \
    build/dialogs.o build/print.o build/cencode.o build/cdecode.o build/metapad.res \
    -o build/metapad.exe \
    -lcomctl32 -lkernel32 -luser32 -lgdi32 -lcomdlg32 -ladvapi32 -lshell32 \
    -mwindows -Wl,--gc-sections -s
```

</details>

> **Note:** do not pass `-D_MBCS`. The UCRT runtime does not export MBCS string
> functions (`_mbsncpy`, `_mbsrchr`, etc.). Without `_MBCS`, the `TCHAR` macros
> map directly to standard ANSI functions (`strncpy`, `strrchr`, etc.), which
> work fine.

## Installing as the Notepad replacement

An NSIS installer script is provided at `installer/metapad.nsi`. It builds a
self-contained `MetapadSetup.exe` that installs metapad to `Program Files`,
adds Start Menu shortcuts, registers an entry in Add/Remove Programs, and lets
metapad take over from Windows Notepad using one of two methods.

### Building the installer

Requires [NSIS](https://nsis.sourceforge.io) (`winget install NSIS.NSIS`).
Build `build/metapad.exe` first, then run from the `installer/` folder:

```powershell
makensis installer\metapad.nsi
```

Output is written to `installer/MetapadSetup.exe`. Run it elevated
(it requests administrator rights automatically).

### Replacement modes

The installer's mode page offers two ways to take over from Notepad:

- **Registry redirect (default, recommended).** Sets an *Image File Execution
  Options* `Debugger` value for `notepad.exe` pointing at metapad. Windows
  launches metapad in place of Notepad without touching any system file. It is
  non-destructive and Windows Update / System File Checker will not revert it.
  Uninstalling simply removes the registry value.
- **File replacement.** Backs up the original `notepad.exe` from each location
  into the install folder, then takes ownership and overwrites it (the same
  effect as the classic `install.bat`, but reversible). Uninstalling restores
  the backups.

The redirect method relies on metapad detecting and skipping the `notepad.exe`
path that Windows injects on the command line; this is handled in `WinMain`
(`FirstTokenIsNotepad` / `SkipCommandLineToken`).

> **Notes:** In file-replacement mode the 64-bit `metapad.exe` is also placed
> in the 32-bit `SysWOW64` slot, matching the original batch file. On Windows 11
> the redirect covers the classic `notepad.exe` launch path, but the Store
> Notepad app tile may bypass it.

### Source changes required for 64-bit compatibility

The code was written for 32-bit Windows where `LONG` and pointers are the same
size. On 64-bit, the following patterns needed updating:

**1. Missing return types on extern declarations** (rejected by GCC 15)

```c
// Before
extern atol(const char*);
extern atoi(const char*);

// After
extern long atol(const char*);
extern int  atoi(const char*);
```

**2. Window/class procedure pointer storage** (`GWL_*` removed in 64-bit headers)

```c
// Before
SetWindowLong(hwnd, GWL_WNDPROC, (LONG)proc)
SetClassLong(hwnd, GCL_HICON, (LONG)icon)

// After
SetWindowLongPtr(hwnd, GWLP_WNDPROC, (LONG_PTR)proc)
SetClassLongPtr(hwnd, GCLP_HICON, (LONG_PTR)icon)
```

**3. Dialog message result constant renamed in 64-bit headers**

```c
DWL_MSGRESULT  ->  DWLP_MSGRESULT
```

**4. `MainWndProc` return type** (`LONG` is always 32-bit; `LRESULT` is 64-bit on x64)

```c
// Before
LONG WINAPI MainWndProc(...)

// After
LRESULT WINAPI MainWndProc(...)
```

**5. `SB_SETPARTS` lParam must carry a pointer** (`DWORD` truncates to 32 bits)

```c
// Before
SendMessage(status, SB_SETPARTS, N, (DWORD)(LPINT)arr)

// After
SendMessage(status, SB_SETPARTS, N, (LPARAM)(LPINT)arr)
```

**6. `CharLower` single-character idiom** (signed `char` sign-extends on 64-bit)

```c
// Before
(TCHAR)CharLower((LPTSTR)ch)

// After
(TCHAR)(ULONG_PTR)CharLower((LPTSTR)(ULONG_PTR)(unsigned char)ch)
```

**7. `WM_CTLCOLORBTN` returning `HBRUSH` from a `BOOL CALLBACK` dialog proc**
(`HBRUSH` is a 64-bit pointer; `BOOL` is 32-bit, so it was truncated)

```c
// Before
return (BOOL)hbrush;

// After
SetWindowLongPtr(hwndDlg, DWLP_MSGRESULT, (LONG_PTR)hbrush);
return TRUE;
```

**8. `PROPSHEETHEADER_V1_SIZE` redefinition warning**
(MinGW-W64 headers already define this constant)

```c
// Before
#if defined(__MINGW32__)
#define PROPSHEETHEADER_V1_SIZE ...
#endif

// After
#if defined(__MINGW32__)
#ifndef PROPSHEETHEADER_V1_SIZE
#define PROPSHEETHEADER_V1_SIZE ...
#endif
#endif
```

**9. `ShellExecute` return value cast** (`HINSTANCE` is a pointer, not an `int`)

```c
// Before
int ret = (int)ShellExecute(...)
if (ret <= 32) ...

// After
INT_PTR ret = (INT_PTR)ShellExecute(...)
if (ret <= 32) ...
```

---

### Modernizations

**High-DPI awareness and Common Controls v6** (`metapad.manifest`, `metapad.rc`,
`metapad.c`)

- The manifest embed line in `metapad.rc` was commented out — uncommented so
  the manifest is actually embedded in the executable.
- Fixed `processorArchitecture` from `X86` to `*` to match the 64-bit build.
- Added `PerMonitorV2` / `PerMonitor` DPI awareness to the manifest, eliminating
  the blurry scaled menu bar on high-DPI displays.
- Replaced `InitCommonControls()` with `InitCommonControlsEx()` using
  `ICC_BAR_CLASSES | ICC_STANDARD_CLASSES` to activate Common Controls v6
  visual styles properly.

**Toolbar DPI scaling** (`metapad.c`)

- Added `GetWindowDpi()` helper (tries `GetDpiForWindow` on Windows 10+, falls
  back to `GetDeviceCaps`).
- Added `ScaleToolbarBitmap()` helper (`StretchBlt` with `COLORONCOLOR` mode).
- `CreateToolbar()` now selects `IDB_STD_LARGE_COLOR` (24×24) at DPI > 96 and
  scales the custom toolbar bitmap to match, rather than always using 16×16 icons.

**Hyperlink colour option** (`resource.h`, `metapad.rc`, `metapad.c`)

- Added a **Hyperlink colour** picker to the Options → View tab (alongside the
  existing foreground/background colour buttons). Defaults to `RGB(0, 102, 204)`.
- The chosen colour is persisted to the registry in the same key as all other
  colour options (`REG_BINARY`, key `HyperlinkColour`).
- Applied via `ApplyHyperlinkColour()`, which uses a divide-and-conquer
  algorithm: `EM_GETCHARFORMAT` over a range sets `CFM_LINK` in `dwMask` only
  when the entire range has uniform link status, allowing large homogeneous
  regions to be skipped in one message. Cost is O(R·log N) Rich Edit messages
  rather than O(N), where R is the number of link runs.
- `LockWindowUpdate()` is used during the scan to suppress caret/scroll
  repaints; `WM_SETREDRAW` alone is insufficient because it does not prevent
  Rich Edit from moving the caret or scrolling the viewport.

**Unicode build** (`metapad.c`, `build.sh`, `build.ps1`)

The codebase already contained a `BUILD_METAPAD_UNICODE` conditional-compilation
skeleton. The following changes completed it into a working Unicode (UTF-16LE)
build:

- Added `#define UNICODE` alongside the existing `#define _UNICODE` in the
  `BUILD_METAPAD_UNICODE` block (Win32 API widening requires both).
- Added `-DBUILD_METAPAD_UNICODE` to both build scripts.
- Changed all option-function signatures from `LPCSTR name` to `LPCTSTR name`
  (`LoadOptionString`, `LoadBoundedOptionString`, `LoadOptionNumeric`,
  `LoadOptionBinary`, `SaveOption`).
- Fixed `char` buffers for registry key names, numeric values, and bounded
  strings to `TCHAR`; updated `wsprintf` format strings to `_T(...)`.
- Replaced `strncpy` with `_tcsncpy` and `atoi` with `_ttoi` in the ini-mode
  helper paths.
- Guarded the base64 binary ini-mode paths (`LoadOptionBinary` and
  `SaveOption REG_BINARY`) with `#ifndef UNICODE` — base64 is inherently ASCII
  and the ini fallback is a rarely-used legacy path; registry mode (the
  default) is fully Unicode.
- Wrapped remaining plain string literals in `_T()` (`".exe"`, `"> "`,
  `"\\n"`, `"-"`, `"metapad.ini"`, etc.).
- Replaced `strchr` with `_tcschr` on a `LPCTSTR` argument.
- Fixed two `GetProcAddress` calls to always pass a narrow `"..."` string
  literal — `GetProcAddress` takes `LPCSTR` regardless of the Unicode setting.
- Removed the stub `ASSERT(0)` / `ASSERT(FALSE)` placeholders the original
  author had left in the ini-mode Unicode paths; those paths are now silently
  no-ops (ini mode + binary options is unsupported in the Unicode build).

---

**Source refactoring — multi-file split** (`metapad.h`, `options.c`, `fileio.c`,
`ui.c`, `search.c`, `dialogs.c`, `print.c`)

The original single 8,215-line `metapad.c` was split into a shared header and
seven functional modules. No logic was changed — the split is purely mechanical.

| File | Contents |
|------|----------|
| `metapad.h` | Shared header: Unicode setup, all `#include`s, `#define`s, option struct, `extern` globals, all public forward declarations |
| `metapad.c` | Residual core: global definitions, `GetString`, `EditProc`, `FindProc`, `MainWndProc`, `LoadThread`, `WinMain` |
| `options.c` | Registry/INI load and save: `LoadOptions`, `SaveOptions`, `LoadWindowPlacement`, `LoadMenusAndData`, etc. |
| `fileio.c` | File I/O: `IsBOM`, `LoadFile`, `SaveFile`, `UpdateCaption`, `MakeNewFile`, `SetFileFormat`, `ExpandFilename`, etc. |
| `ui.c` | UI management: `CreateToolbar`, `CreateStatusbar`, `UpdateStatus`, `SetFont`, `PopulateMRUList`, `FixMRUMenus`, `ApplyHyperlinkColour`, etc. |
| `search.c` | Search/replace/navigate: `DoSearch`, `SearchFile`, `SelectWord`, `GotoLine`, `ParseForEscapeSeqs`, `GetShadowBuffer` |
| `dialogs.c` | Settings dialog procs: `AboutDialogProc`, `GotoDialogProc`, `AdvancedPageProc`, `GeneralPageProc`, `SheetInitProc`, etc. |
| `print.c` | Printing and external programs: `PrintContents`, `AbortDlgProc`, `LaunchInViewer`, `LoadAndVerifyLanguagePlugin`, etc. |
