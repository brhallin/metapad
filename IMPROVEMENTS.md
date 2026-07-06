# Metapad — Improvement Suggestions

Generated from code review of the modernised 64-bit branch.
Priority order within each section: highest impact first.

---

## 1. Bugs

### 1.1 `IsBOM()` — bitwise `&` instead of logical `&&`
**File:** `src/fileio.c` lines 6, 12, 18

```c
// Current (wrong)
if ((*pb == 0xEF) & (*(pb+1) == 0xBB) & (*(pb+2) == 0xBF))

// Should be
if ((*pb == 0xEF) && (*(pb+1) == 0xBB) && (*(pb+2) == 0xBF))
```

Bitwise AND does not short-circuit. For the UTF-8 check, if `*pb != 0xEF` the
subsequent bytes are still read. The call site guards on
`*plBufferLength >= SIZEOFBOM_UTF_8`, so the specific path today is safe, but
this is the wrong operator and the fragility is a latent hazard. Fix all three
BOM checks.

---

### 1.2 `SaveFile()` — `szBuffer` leaked on file-open failure
**File:** `src/fileio.c` lines 982–987

```c
szBuffer = GlobalAlloc(GPTR, lFileSize + sizeof(TCHAR));  // allocated first
hFile = CreateFile(...);
if (hFile == INVALID_HANDLE_VALUE) {
    ReportLastError();
    return FALSE;    // ← szBuffer never freed
}
```

`szBuffer` is allocated before the file handle is obtained. Every failed save
(read-only target, disk full, sharing violation) leaks that allocation.

**Fix:** move the `GlobalAlloc` to after the successful `CreateFile`, or add
`GlobalFree(szBuffer)` before every early return.

---

### 1.3 `LoadFileIntoBuffer()` — `GetFileSize()` error not checked before use
**File:** `src/fileio.c` lines 622–628

```c
*plBufferLength = GetFileSize(hFile, NULL);          // returns 0xFFFFFFFF on error
*ppBuffer = GlobalAlloc(GPTR, (*plBufferLength+2) * sizeof(TCHAR));
if (*ppBuffer == NULL)
    ReportLastError();   // logs, but does NOT return — execution continues
ZeroMemory(*ppBuffer, ...);   // NULL dereference → crash
```

`GetFileSize` returns `INVALID_FILE_SIZE` (0xFFFFFFFF) on error.  That enormous
value is passed to `GlobalAlloc`, which returns NULL.  The code then calls
`ZeroMemory(NULL, ...)` and later `ReadFile(hFile, NULL, ...)` — a near-certain
crash on any file that cannot be sized (network disconnection, device removal, etc.).

**Fix:** check `GetLastError()` after `GetFileSize` and return on failure; also
return (not just log) when `GlobalAlloc` returns NULL.

---

### 1.4 Non-atomic file save — data loss on crash
**File:** `src/fileio.c` line 984

```c
hFile = CreateFile(szFilename, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, ...);
```

Opening the target file directly with `OPEN_ALWAYS` and writing in-place means a
crash, power loss, or out-of-disk-space condition mid-save destroys the existing
file and leaves a partial one. The user loses data even though a good copy existed
moments before.

**Fix:** write to a temporary file in the same directory, then use `ReplaceFile()`
(Vista+) to atomically swap it into place. `ReplaceFile` also preserves NTFS
alternate data streams and backup copies.

---

## 2. Performance

### 2.1 `UpdateStatus()` allocates and sends messages on every keypress
**File:** `src/ui.c` lines 371–500

`UpdateStatus` is triggered by `ENM_CHANGE`, which fires on every character typed.
Each call performs a `GlobalAlloc` + `GlobalFree`, 5–8 `SendMessage` calls into
the edit control, and several `wsprintf` calls.  On a large file this is
measurable overhead.

**Fix:** set a short `WM_TIMER` (≈100 ms) on each `EN_CHANGE` notification,
resetting the timer if another change arrives before it fires.  Execute the actual
status update only in `WM_TIMER`. This is a standard debounce pattern.

---

### 2.2 `CalculateFileSize()` calls `GetWindowTextLength()` on every status update
**File:** `src/fileio.c` lines 39–56 (non–Rich Edit path)

`GetWindowTextLength` marshals into the edit control window on every call.  When
`UpdateStatus` is called at keypress frequency, this is redundant.

**Fix:** cache the file-size value; invalidate the cache in `EN_CHANGE` and
recompute lazily (only when the status bar actually needs to display it).

---

## 3. Data Handling Gaps

### 3.1 Files ≥ 4 GB silently truncated
**File:** `src/fileio.c` line 622

```c
*plBufferLength = GetFileSize(hFile, NULL);   // high-word discarded
```

Passing `NULL` as the high-word means files ≥ 4 GB return only the low 32 bits of
the actual size.  For a text editor this is unlikely to matter in practice, but
the correct call is `GetFileSizeEx` with a `LARGE_INTEGER`.

---

### 3.2 UTF-8 without BOM opened as ANSI
**File:** `src/fileio.c` line 633 (encoding detection block)

The BOM-detection path only identifies UTF-8 *with* a BOM.  Files from Linux,
macOS, web servers, and most modern editors are UTF-8 *without* a BOM and are
opened as ANSI, silently corrupting any non-ASCII characters.

**Fix:** after BOM detection fails, run a lightweight UTF-8 validity scan over the
first N KB of the file.  If it parses as valid UTF-8 (and contains multi-byte
sequences), offer to open as UTF-8.  This is the approach used by Notepad++ and
most modern editors.

---

## 4. UX / Feature Gaps

### 4.1 No `WM_DPICHANGED` handler despite PerMonitorV2 manifest
**File:** `src/metapad.c` (main window proc)

The application manifest requests `PerMonitorV2` DPI awareness, which means
Windows sends `WM_DPICHANGED` when the window moves between monitors of different
scaling.  There is no handler for this message, so the toolbar, fonts, and layout
remain sized for the original monitor's DPI.

**Fix:** handle `WM_DPICHANGED`: use the suggested `RECT` from `lParam` to resize
the window, then call `CreateToolbar()` (already handles DPI) and `SetClientFont()`
to re-apply fonts at the new scale.

---

### 4.2 No drag-and-drop onto the editor — DONE
**File:** `src/metapad.c`

Already implemented. The main window is created with the `WS_EX_ACCEPTFILES`
extended style and a `WM_DROPFILES` handler loads the dropped file. No change
needed.

---

### 4.3 Find dialog doesn't highlight all matches simultaneously
**File:** `src/search.c`

Most modern editors (Notepad++, VS Code, etc.) show all matches highlighted in
the document while the Find dialog is open.  With Rich Edit, this is achievable
by iterating `EM_FINDTEXTEX` and applying a distinct background colour via
`EM_SETCHARFORMAT` with `CFM_BACKCOLOR`, undoing the highlights on dialog close.

---

### 4.4 `bWin2k` global — dead code — DONE
**File:** `src/metapad.c` / `include/metapad.h`

Already removed. The global declaration is commented out and the only remaining
mentions sit inside `/* ... */` comment blocks, so no live reference exists. No
change needed.

---

## 5. Quick Wins (Low Risk, High Value)

| # | File | Description | Status |
|---|------|-------------|--------|
| A | `src/fileio.c` | Change `&` → `&&` in all three `IsBOM` conditions | Done |
| B | `src/fileio.c` | Move `GlobalAlloc` to after successful `CreateFile` | Done |
| C | `src/fileio.c` | Check `GetLastError()` after `GetFileSize`; return on failure | Done |
| D | `src/fileio.c` | Return (not just log) when `GlobalAlloc` returns NULL | Done |
| E | `src/metapad.c` | Add `DragAcceptFiles` + `WM_DROPFILES` handler | Already present |
| F | `src/metapad.c` | Remove unused `bWin2k` global | Already removed |
