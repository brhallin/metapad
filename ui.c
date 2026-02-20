#include "metapad.h"

void LoadFileFromMenu(WORD wMenu, BOOL bMRU)
{
	HMENU hmenu = GetMenu(hwnd);
	HMENU hsub = NULL;
	MENUITEMINFO mio;
	TCHAR szBuffer[MAXFN] = _T("\n");

	if (!SaveIfDirty())
		return;

	if (bMRU) {
		if (options.bRecentOnOwn)
			hsub = GetSubMenu(hmenu, 1);
		else
			hsub = GetSubMenu(GetSubMenu(hmenu, 0), RECENTPOS);
	}
	else if (!options.bNoFaves) {
		hsub = GetSubMenu(hmenu, FAVEPOS);
	}
	else {
		return;
	}

	mio.cbSize = sizeof(MENUITEMINFO);
	mio.fMask = MIIM_TYPE;
	mio.fType = MFT_STRING;
	mio.cch = MAXFN;
	mio.dwTypeData = szBuffer;
	GetMenuItemInfo(hsub, wMenu, FALSE, &mio);

	lstrcpy(szFile, szBuffer + 3);

	if (lstrlen(szFile) > 0) {

		if (!bMRU) {
			GetPrivateProfileString(STR_FAV_APPNAME, szFile, _T("error"), szFile, MAXFN, szFav);
			if (lstrcmp(szFile, _T("error")) == 0) {
				ERROROUT(GetString(IDS_ERROR_FAVOURITES));
				MakeNewFile();
				return;
			}
		}

		bLoading = TRUE;
		bHideMessage = FALSE;
		ExpandFilename(szFile);
		lstrcpy(szStatusMessage, GetString(IDS_FILE_LOADING));
		UpdateStatus();
		LoadFile(szFile, FALSE, TRUE);
		if (bLoading) {
			bLoading = FALSE;
			bDirtyFile = FALSE;
			UpdateCaption();
		}
		else {
			MakeNewFile();
		}
	}
}

#ifdef USE_RICH_EDIT
/* Divide-and-conquer: EM_GETCHARFORMAT sets CFM_LINK in dwMask only when the
   entire selection has consistent link status.  Check large ranges first; only
   split when mixed.  Cost: O(R * log N) messages vs the naive O(N), where R is
   the number of link runs (typically a handful for a normal document). */
static void ApplyHyperlinkColourToRange(long start, long end)
{
	CHARFORMAT2 cf;
	long mid;

	if (start >= end) return;

	ZeroMemory(&cf, sizeof(cf));
	cf.cbSize = sizeof(cf);
	SendMessage(client, EM_SETSEL, start, end);
	SendMessage(client, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);

	if (cf.dwMask & CFM_LINK) {
		/* Entire range has uniform link status */
		if (cf.dwEffects & CFE_LINK) {
			ZeroMemory(&cf, sizeof(cf));
			cf.cbSize = sizeof(cf);
			cf.dwMask = CFM_COLOR;
			cf.crTextColor = options.HyperlinkColour;
			/* Selection is already [start, end] from the check above */
			SendMessage(client, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
		}
		return;
	}

	/* Mixed — subdivide */
	mid = start + (end - start) / 2;
	ApplyHyperlinkColourToRange(start, mid);
	ApplyHyperlinkColourToRange(mid, end);
}

void ApplyHyperlinkColour(void)
{
	CHARRANGE cr;
	long len;

	if (!bHyperlinks || !client) return;

	len = GetWindowTextLength(client);
	if (len == 0) return;

	SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
	LockWindowUpdate(client);

	ApplyHyperlinkColourToRange(0, len);

	SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
	LockWindowUpdate(NULL);
	InvalidateRect(client, NULL, FALSE);
}
#endif

int GetStatusHeight(void)
{
	return (bShowStatus ? nStatusHeight : 0);
}

int GetToolbarHeight(void)
{
	return (bShowToolbar ? nToolbarHeight : 0);
}

BOOL GetCheckedState(HMENU hmenu, UINT nID, BOOL bToggle)
{
	MENUITEMINFO mio;

	mio.cbSize = sizeof(MENUITEMINFO);
	mio.fMask = MIIM_STATE;
	GetMenuItemInfo(hmenu, nID, FALSE, &mio);
	if (mio.fState == MFS_CHECKED) {
		if (bToggle) {
			mio.fState = MFS_UNCHECKED;
			SetMenuItemInfo(hmenu, nID, FALSE, &mio);
		}
		return TRUE;
	}
	else {
		if (bToggle) {
			mio.fState = MFS_CHECKED;
			SetMenuItemInfo(hmenu, nID, FALSE, &mio);
		}
		return FALSE;
	}
}

static int GetWindowDpi(HWND hwndTarget) {
	typedef UINT (WINAPI *PFN_GetDpiForWindow)(HWND);
	static PFN_GetDpiForWindow pfnGetDpiForWindow = (PFN_GetDpiForWindow)(void*)-1;
	if (pfnGetDpiForWindow == (PFN_GetDpiForWindow)(void*)-1) {
		pfnGetDpiForWindow = (PFN_GetDpiForWindow)(void*)GetProcAddress(
			GetModuleHandle(TEXT("user32.dll")), "GetDpiForWindow");
	}
	if (pfnGetDpiForWindow)
		return (int)pfnGetDpiForWindow(hwndTarget);
	{
		HDC hdc = GetDC(hwndTarget);
		int dpi = GetDeviceCaps(hdc, LOGPIXELSX);
		ReleaseDC(hwndTarget, hdc);
		return dpi;
	}
}

static HBITMAP ScaleToolbarBitmap(HBITMAP hSrc, int srcIconSize, int dstIconSize, int nIcons) {
	HDC hdcScreen = GetDC(NULL);
	HDC hdcSrc = CreateCompatibleDC(hdcScreen);
	HDC hdcDst = CreateCompatibleDC(hdcScreen);
	int srcW = srcIconSize * nIcons;
	int dstW = dstIconSize * nIcons;
	HBITMAP hDst = CreateCompatibleBitmap(hdcScreen, dstW, dstIconSize);
	HBITMAP hOldSrc = (HBITMAP)SelectObject(hdcSrc, hSrc);
	HBITMAP hOldDst = (HBITMAP)SelectObject(hdcDst, hDst);
	SetStretchBltMode(hdcDst, COLORONCOLOR);
	StretchBlt(hdcDst, 0, 0, dstW, dstIconSize, hdcSrc, 0, 0, srcW, srcIconSize, SRCCOPY);
	SelectObject(hdcSrc, hOldSrc);
	SelectObject(hdcDst, hOldDst);
	DeleteDC(hdcSrc);
	DeleteDC(hdcDst);
	ReleaseDC(NULL, hdcScreen);
	return hDst;
}

void CreateToolbar(void)
{
	DWORD dwStyle = WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS | TBSTYLE_TOOLTIPS;
	int dpi, stdSize;
	UINT stdBmpId;
	HBITMAP hCustomBmp;
	static HBITMAP hScaledCustomBmp = NULL;
	TBADDBITMAP tbab;

	TBBUTTON tbButtons [] = {
		{0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, 0L, 0},
		//{CUSTOMBMPBASE+6, ID_NEW_INSTANCE, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{STD_FILENEW, ID_MYFILE_NEW, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{STD_FILEOPEN, ID_MYFILE_OPEN, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{STD_FILESAVE, ID_MYFILE_SAVE, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{CUSTOMBMPBASE+1, ID_RELOAD_CURRENT, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, 0L, 0},
		{CUSTOMBMPBASE+2, ID_FILE_LAUNCHVIEWER, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{CUSTOMBMPBASE+3, ID_LAUNCH_SECONDARY_VIEWER, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, 0L, 0},
		{STD_PRINT, ID_PRINT, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, 0L, 0},
		{STD_FIND, ID_FIND, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{STD_REPLACE, ID_REPLACE, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, 0L, 0},
		{STD_CUT, ID_MYEDIT_CUT, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{STD_COPY, ID_MYEDIT_COPY, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{STD_PASTE, ID_MYEDIT_PASTE, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, 0L, 0},
		{STD_UNDO, ID_MYEDIT_UNDO, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
#ifdef USE_RICH_EDIT
		{STD_REDOW, ID_MYEDIT_REDO, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
#endif
		{0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, 0L, 0},
		{CUSTOMBMPBASE, ID_EDIT_WORDWRAP, TBSTATE_ENABLED, TBSTYLE_CHECK, 0L, 0},
		{CUSTOMBMPBASE+4, ID_FONT_PRIMARY, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{CUSTOMBMPBASE+5, ID_ALWAYSONTOP, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
		{0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, 0L, 0},
		{STD_PROPERTIES, ID_VIEW_OPTIONS, TBSTATE_ENABLED, TBSTYLE_BUTTON, 0L, 0},
	};

	if (!options.bUnFlatToolbar)
		dwStyle |= TBSTYLE_FLAT;

	/* Choose standard bitmap and size based on DPI */
	dpi = GetWindowDpi(hwnd);
	if (dpi > 96) {
		stdBmpId = IDB_STD_LARGE_COLOR;
		stdSize = 24;
	} else {
		stdBmpId = IDB_STD_SMALL_COLOR;
		stdSize = 16;
	}

	toolbar = CreateToolbarEx(hwnd, dwStyle,
		ID_TOOLBAR, CUSTOMBMPBASE, HINST_COMMCTRL, stdBmpId,
		(LPCTBBUTTON)&tbButtons, NUMBUTTONS, 0, 0, stdSize, stdSize, sizeof(TBBUTTON));

	/* Load and scale custom bitmap to match the standard icon size */
	if (hScaledCustomBmp) {
		DeleteObject(hScaledCustomBmp);
		hScaledCustomBmp = NULL;
	}
	hCustomBmp = LoadBitmap(hinstThis, MAKEINTRESOURCE(IDB_TOOLBAR));
	if (stdSize != 16) {
		hScaledCustomBmp = ScaleToolbarBitmap(hCustomBmp, 16, stdSize, NUMCUSTOMBITMAPS);
		DeleteObject(hCustomBmp);
	} else {
		hScaledCustomBmp = hCustomBmp;
	}
	tbab.hInst = NULL; /* NULL = nID is an HBITMAP, not a resource ID */
	tbab.nID = (UINT_PTR)hScaledCustomBmp;
	if (SendMessage(toolbar, TB_ADDBITMAP, (WPARAM)NUMCUSTOMBITMAPS, (LPARAM)&tbab) < 0)
		ReportLastError();

	{
		RECT rect;
		GetWindowRect(toolbar, &rect);
		nToolbarHeight = rect.bottom - rect.top;
	}
}


void CreateStatusbar(void)
{
	int nPaneSizes[NUMPANES] = {0,0,0};

	status = CreateWindowEx(
		WS_EX_DLGMODALFRAME,
		STATUSCLASSNAME,
		_T(""),
		WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS | SBT_NOBORDERS | SBARS_SIZEGRIP,
		0, 0, 0, 0,
		hwnd,
		(HMENU) ID_STATUSBAR,
		hinstThis,
		NULL);

	/*
	if (!hstatusfont) {
		hstatusfont = CreateFont(8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, VARIABLE_PITCH | FF_SWISS, "MS Sans Serif");
	}
	SendMessage(status, WM_SETFONT, (WPARAM)hstatusfont, 0);
	*/

	SendMessage(status, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), 0);

	{
		RECT rect;
		GetWindowRect(status, &rect);
		nStatusHeight = rect.bottom - rect.top - 5;
	}

	SendMessage(status, SB_SETPARTS, NUMPANES, (LPARAM)(LPINT)nPaneSizes);
}

void CreateClient(HWND hParent, LPCTSTR szText, BOOL bWrap)
{
#ifdef USE_RICH_EDIT
	DWORD dwStyle = 
					ES_AUTOHSCROLL |
					ES_AUTOVSCROLL |
					ES_NOHIDESEL |
					ES_MULTILINE |
					WS_HSCROLL |
					WS_VSCROLL |
					WS_CHILD |
					0;

	if (!options.bHideScrollbars) {
		dwStyle |= ES_DISABLENOSCROLL;
	}

	client = CreateWindowEx(
		WS_EX_CLIENTEDGE,
		RICHEDIT_CLASS,
		szText,
		dwStyle,
		0, 0, 0, 0,
		hParent,
		(HMENU)ID_CLIENT,
		hinstThis,
		NULL);

	if (!client) ReportLastError();

	SendMessage(client, EM_SETTARGETDEVICE, (WPARAM)0, (LPARAM)(LONG) !bWrap);
	SendMessage(client, EM_AUTOURLDETECT, (WPARAM)bHyperlinks, 0);
	SendMessage(client, EM_SETEVENTMASK, 0, (LPARAM)(ENM_LINK | ENM_CHANGE));
	SendMessage(client, EM_EXLIMITTEXT, 0, (LPARAM)(DWORD)0x7fffffff);

	// sort of fixes font problems but cannot set tab size
	//SendMessage(client, EM_SETTEXTMODE, (WPARAM)TM_PLAINTEXT, 0);

	wpOrigEditProc = (WNDPROC) SetWindowLongPtr(client, GWLP_WNDPROC, (LONG_PTR) EditProc);
#else
	DWORD dwStyle = ES_NOHIDESEL | WS_VSCROLL | ES_MULTILINE | WS_CHILD;
	
	if (!bWrap)
		dwStyle |= WS_HSCROLL;

	/*
	if (bReadOnly)
		dwStyle |= ES_READONLY;
	*/

	client = CreateWindowEx(
		WS_EX_CLIENTEDGE,
		_T("EDIT"),
		szText,
		dwStyle,
		0, 0, 0, 0,
		hParent,
		(HMENU)ID_CLIENT,
		hinstThis,
		NULL);

	SendMessage(client, EM_LIMITTEXT, 0, 0);
	wpOrigEditProc = (WNDPROC) SetWindowLongPtr(client, GWLP_WNDPROC, (LONG_PTR) EditProc);
#endif
}

void UpdateStatus(void)
{
	LONG lLine, lLineIndex, lLines;
	TCHAR szPane[50];
	int nPaneSizes[NUMPANES];
	LPTSTR szBuffer;
	long lLineLen, lCol = 1;
	int i = 0;
	CHARRANGE cr;

	if (toolbar && bShowToolbar) {

#ifdef USE_RICH_EDIT
		SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
#else
		SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
#endif
		SendMessage(toolbar, TB_CHECKBUTTON, (WPARAM)ID_EDIT_WORDWRAP, MAKELONG(bWordWrap, 0));
		SendMessage(toolbar, TB_CHECKBUTTON, (WPARAM)ID_FONT_PRIMARY, MAKELONG(bPrimaryFont, 0));
		SendMessage(toolbar, TB_CHECKBUTTON, (WPARAM)ID_ALWAYSONTOP, MAKELONG(bAlwaysOnTop, 0));
		SendMessage(toolbar, TB_ENABLEBUTTON, (WPARAM)ID_RELOAD_CURRENT, MAKELONG(szFile[0] != '\0', 0));
		SendMessage(toolbar, TB_ENABLEBUTTON, (WPARAM)ID_MYEDIT_CUT, MAKELONG((cr.cpMin != cr.cpMax), 0));
		SendMessage(toolbar, TB_ENABLEBUTTON, (WPARAM)ID_MYEDIT_COPY, MAKELONG((cr.cpMin != cr.cpMax), 0));
		SendMessage(toolbar, TB_ENABLEBUTTON, (WPARAM)ID_MYEDIT_UNDO, MAKELONG(SendMessage(client, EM_CANUNDO, 0, 0), 0));
		SendMessage(toolbar, TB_ENABLEBUTTON, (WPARAM)ID_MYEDIT_PASTE, MAKELONG(IsClipboardFormatAvailable(CF_TEXT), 0));
#ifdef USE_RICH_EDIT
		SendMessage(toolbar, TB_ENABLEBUTTON, (WPARAM)ID_MYEDIT_REDO, MAKELONG(SendMessage(client, EM_CANREDO, 0, 0), 0));
#endif
	}

	if (status == NULL || !bShowStatus)
		return;

#ifdef USE_RICH_EDIT
	if (!bUpdated)
		return;
#endif

	nPaneSizes[SBPANE_TYPE] = 4 * options.nStatusFontWidth;

	if (bBinaryFile) {
		wsprintf(szPane, _T("  BIN"));
	}
	else if (nEncodingType == TYPE_UTF_8) {
		wsprintf(szPane, _T(" UTF-8"));
		nPaneSizes[SBPANE_TYPE] = 5 * options.nStatusFontWidth + 4;
	}
	else if (nEncodingType == TYPE_UTF_16) {
		wsprintf(szPane, _T(" Unicode"));
		nPaneSizes[SBPANE_TYPE] = 6 * options.nStatusFontWidth + 4;
	}
	else if (nEncodingType == TYPE_UTF_16_BE) {
		wsprintf(szPane, _T(" Unicode BE"));
		nPaneSizes[SBPANE_TYPE] = 8 * options.nStatusFontWidth + 4;
	}
	else if (bUnix) {
		wsprintf(szPane, _T("UNIX"));
	}
	else {
		wsprintf(szPane, _T(" DOS"));
	}

	SendMessage(status, SB_SETTEXT, (WPARAM) SBPANE_TYPE, (LPARAM)(LPTSTR)szPane);

	lLines = SendMessage(client, EM_GETLINECOUNT, 0, 0);

#ifdef USE_RICH_EDIT
	if (bInsertMode)
		wsprintf(szPane, _T(" INS"));
	else
		wsprintf(szPane, _T("OVR"));
	nPaneSizes[SBPANE_INS] = nPaneSizes[SBPANE_INS - 1] + 4 * options.nStatusFontWidth - 3;
	SendMessage(status, SB_SETTEXT, (WPARAM) SBPANE_INS, (LPARAM)(LPTSTR)szPane);
#else
	wsprintf(szPane, _T(" Bytes: %d "), CalculateFileSize());
	nPaneSizes[SBPANE_INS] = nPaneSizes[SBPANE_INS - 1] + (int)((options.nStatusFontWidth/STATUS_FONT_CONST) * lstrlen(szPane));
	SendMessage(status, SB_SETTEXT, (WPARAM) SBPANE_INS, (LPARAM)(LPTSTR)szPane);
#endif

	/*
	nPaneSizes[SBPANE_READ] = nPaneSizes[SBPANE_READ - 1] + 2 * options.nStatusFontWidth + 4;
	if (bReadOnly)
		wsprintf(szPane, "READ");
	else
		wsprintf(szPane, " WRI");
	SendMessage(status, SB_SETTEXT, (WPARAM) SBPANE_READ, (LPARAM)(LPTSTR)szPane);
	*/

#ifdef USE_RICH_EDIT
	SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
	lLine = SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMax);
#else
	SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
	lLine = SendMessage(client, EM_LINEFROMCHAR, (WPARAM)cr.cpMax, 0);
#endif
	wsprintf(szPane, _T(" Line: %d/%d"), lLine+1, lLines);
	SendMessage(status, SB_SETTEXT, (WPARAM) SBPANE_LINE, (LPARAM)(LPTSTR)szPane);

	nPaneSizes[SBPANE_LINE] = nPaneSizes[SBPANE_LINE - 1] + (int)((options.nStatusFontWidth/STATUS_FONT_CONST) * lstrlen(szPane) + 2);

	lLineLen = SendMessage(client, EM_LINELENGTH, (WPARAM)cr.cpMax, 0);
	szBuffer = (LPTSTR) GlobalAlloc(GPTR, (lLineLen+2) * sizeof(TCHAR));
	*((LPWORD)szBuffer) = (USHORT)(lLineLen + 1);
	SendMessage(client, EM_GETLINE, (WPARAM)lLine, (LPARAM) (LPCTSTR)szBuffer);
	szBuffer[lLineLen] = '\0';
	
	lLineIndex = SendMessage(client, EM_LINEINDEX, (WPARAM)lLine, 0);
	while (lLineLen && szBuffer[i] && i < cr.cpMax - lLineIndex) {
		if (szBuffer[i] == '\t')
			lCol += options.nTabStops - (lCol-1) % options.nTabStops;
		else
			lCol++;
		i++;
	}
	wsprintf(szPane, _T(" Col: %d"), lCol);
	SendMessage(status, SB_SETTEXT, (WPARAM) SBPANE_COL, (LPARAM)(LPTSTR)szPane);
	nPaneSizes[SBPANE_COL] = nPaneSizes[SBPANE_COL - 1] + (int)((options.nStatusFontWidth/STATUS_FONT_CONST) * lstrlen(szPane) + 2);

	/*
	if (bHideMessage)
		szPane[0] = '\0';
	else
		lstrcpy(szPane, szStatusMessage);
	*/

	nPaneSizes[SBPANE_MESSAGE] = nPaneSizes[SBPANE_MESSAGE - 1] + 1000;//(int)((options.nStatusFontWidth/STATUS_FONT_CONST) * lstrlen(szPane));
	SendMessage(status, SB_SETTEXT, (WPARAM) SBPANE_MESSAGE | SBT_NOBORDERS, (LPARAM)(bHideMessage ? _T("") : szStatusMessage));

	SendMessage(status, SB_SETPARTS, NUMPANES, (LPARAM)(LPINT)nPaneSizes);
	GlobalFree((HGLOBAL)szBuffer);
}

void SaveMRUInfo(LPCTSTR szFullPath)
{
	HKEY key = NULL;
	TCHAR szKey[7];
	TCHAR szBuffer[MAXFN];
	TCHAR szTopVal[MAXFN];
	DWORD dwBufferSize;
	UINT i = 1;

	if (options.nMaxMRU == 0)
		return;	

	if (!g_bIniMode && RegCreateKeyEx(HKEY_CURRENT_USER, STR_REGKEY, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, NULL) != ERROR_SUCCESS) {
		ReportLastError();
		return;
	}

	wsprintf(szKey, _T("mru_%d"), nMRUTop);
	dwBufferSize = sizeof(szBuffer);
	LoadOptionNumeric(key, szKey, (LPBYTE)(&szBuffer), dwBufferSize);
	
	if (lstrcmp(szFullPath, szBuffer) != 0) {
		if (++nMRUTop > options.nMaxMRU) {
			nMRUTop = 1;
		}

		SaveOption(key, _T("mru_Top"), REG_DWORD, (LPBYTE)&nMRUTop, sizeof(int));
		wsprintf(szKey, _T("mru_%d"), nMRUTop);
		dwBufferSize = sizeof(szTopVal);
		szTopVal[0] = '\0';
		LoadOptionString(key, szKey, (LPBYTE)&szTopVal, dwBufferSize);
		SaveOption(key, szKey, REG_SZ, (LPBYTE)szFullPath, sizeof(TCHAR) * lstrlen(szFullPath) + 1);

		for (i = 1; i <= options.nMaxMRU; ++i) {
			if (i == nMRUTop) continue;

			szBuffer[0] = szKey[0] = '\0';
			dwBufferSize = sizeof(szBuffer);
			wsprintf(szKey, _T("mru_%d"), i);
			LoadOptionString(key, szKey, (LPBYTE)&szBuffer, dwBufferSize);
			if (lstrcmpi(szBuffer, szFullPath) == 0) {
				SaveOption(key, szKey, REG_SZ, (LPBYTE)szTopVal, sizeof(TCHAR) * lstrlen(szTopVal) + 1);
				break;
			}
		}
	}

	if (key != NULL) {
		RegCloseKey(key);
	}

	PopulateMRUList();
}

void PopulateFavourites(void)
{
	TCHAR szBuffer[MAXFAVESIZE];
	TCHAR szName[MAXFN], szMenu[MAXFN];
	INT i, j, cnt, accel;
	MENUITEMINFO mio;
	HMENU hmenu = GetMenu(hwnd);
	HMENU hsub = GetSubMenu(hmenu, FAVEPOS);

	bHasFaves = FALSE;

	while (GetMenuItemCount(hsub) > 4) {
		DeleteMenu(hsub, 4, MF_BYPOSITION);
	}

	mio.cbSize = sizeof(MENUITEMINFO);
	mio.fMask = MIIM_TYPE | MIIM_ID;
	
	if (GetPrivateProfileString(STR_FAV_APPNAME, NULL, NULL, szBuffer, MAXFAVESIZE, szFav)) {
		bHasFaves = TRUE;
		for (i = 0, j = 0, cnt = accel = 1; /*cnt <= MAXFAVES*/; ++j, ++i) {
			szName[j] = szBuffer[i];
			if (szBuffer[i] == '\0') {
				if (lstrcmp(szName, _T("-")) == 0) {
					mio.fType = MFT_SEPARATOR;
					InsertMenuItem(hsub, cnt + 3, TRUE, &mio);
					++cnt;
					j = -1;
				}
				else {
					mio.fType = MFT_STRING;
					wsprintf(szMenu, (accel < 10 ? _T("&%d ") : _T("%d ")), accel++);
					lstrcat(szMenu, szName);
					j = -1;
					mio.dwTypeData = szMenu;
					mio.wID = ID_FAV_RANGE_BASE + cnt;
					InsertMenuItem(hsub, cnt + 3, TRUE, &mio);
					++cnt;
				}
			}
			if (szBuffer[i] == 0 && szBuffer[i+1] == 0) break;
		}
	}
}

void PopulateMRUList(void)
{
	HKEY key = NULL;
	DWORD nPrevSave = 0;
	TCHAR szBuffer[MAXFN+4];
	TCHAR szBuff2[MAXFN];
	HMENU hmenu = GetMenu(hwnd);
	HMENU hsub;
	TCHAR szKey[7];
	MENUITEMINFO mio;

	if (options.bRecentOnOwn)
		hsub = GetSubMenu(hmenu, 1);
	else
		hsub = GetSubMenu(GetSubMenu(hmenu, 0), RECENTPOS);

	if (options.nMaxMRU == 0) {
		if (options.bRecentOnOwn)
			EnableMenuItem(hmenu, 1, MF_BYPOSITION | MF_GRAYED);
		else
			EnableMenuItem(GetSubMenu(hmenu, 0), RECENTPOS, MF_BYPOSITION | MF_GRAYED);
		return;	
	}
	else {
		if (options.bRecentOnOwn)
			EnableMenuItem(hmenu, 1, MF_BYPOSITION | MF_ENABLED);
		else
			EnableMenuItem(GetSubMenu(hmenu, 0), RECENTPOS, MF_BYPOSITION | MF_ENABLED);
	}

	if (!g_bIniMode && RegCreateKeyEx(HKEY_CURRENT_USER, STR_REGKEY, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, &nPrevSave) != ERROR_SUCCESS)
		ReportLastError();

	if (g_bIniMode || nPrevSave == REG_OPENED_EXISTING_KEY) {
		UINT i, num = 1, cnt = 0;
		DWORD dwBufferSize = sizeof(int);
		
		while (GetMenuItemCount(hsub)) {
			DeleteMenu(hsub, 0, MF_BYPOSITION);
		}

		LoadOptionNumeric(key, _T("mru_Top"), (LPBYTE)&nMRUTop, dwBufferSize);
		mio.cbSize = sizeof(MENUITEMINFO);
		mio.fMask = MIIM_TYPE | MIIM_ID;
		mio.fType = MFT_STRING;

		i = nMRUTop;
		while (cnt < options.nMaxMRU) {
			szBuff2[0] = _T('\0');
			wsprintf(szKey, _T("mru_%d"), i);
			wsprintf(szBuffer, (num < 10 ? _T("&%d ") : _T("%d ")), num);

			dwBufferSize = sizeof(szBuff2);
			LoadOptionString(key, szKey, (LPBYTE)(&szBuff2), dwBufferSize);

			if (lstrlen(szBuff2) > 0) {
				lstrcat(szBuffer, szBuff2);
				mio.dwTypeData = szBuffer;
				mio.wID = ID_MRU_BASE + i;
				InsertMenuItem(hsub, num, TRUE, &mio);
				num++;
			}
			if (i < 2)
				i = options.nMaxMRU;
			else
				i--;
			cnt++;
		}
	}
	if (key != NULL) {
		RegCloseKey(key);
	}
}

void CenterWindow(HWND hwndCenter)
{
	RECT r1, r2;
	GetWindowRect(GetParent(hwndCenter), &r1);
	GetWindowRect(hwndCenter, &r2);
	SetWindowPos(hwndCenter, HWND_TOP, (((r1.right - r1.left) - (r2.right - r2.left)) / 2) + r1.left, (((r1.bottom - r1.top) - (r2.bottom - r2.top)) / 2) + r1.top, 0, 0, SWP_NOZORDER | SWP_NOSIZE | SWP_NOACTIVATE);
}

void SetFont(HFONT* phfnt, BOOL bPrimary)
{
	LOGFONT logfind;

	if (*phfnt)
		DeleteObject(*phfnt);

	if (hfontfind)
		DeleteObject(hfontfind);

	if (bPrimary) {
		if (options.nPrimaryFont == 0) {
			*phfnt = GetStockObject(SYSTEM_FIXED_FONT);
			hfontfind = *phfnt;
			return;
		}
		else {
			*phfnt = CreateFontIndirect(&options.PrimaryFont);
			CopyMemory((PVOID)&logfind, (CONST VOID*)&options.PrimaryFont, sizeof(LOGFONT));
		}
	}
	else {
		if (options.nSecondaryFont == 0) {
			*phfnt = GetStockObject(ANSI_FIXED_FONT);
			hfontfind = *phfnt;
			return;
		}
		else {
			*phfnt = CreateFontIndirect(&options.SecondaryFont);
			CopyMemory((PVOID)&logfind, (CONST VOID*)&options.SecondaryFont, sizeof(LOGFONT));
		}
	}

	{
		HDC clientdc = GetDC(client);
		logfind.lfHeight = -MulDiv(LOWORD(GetDialogBaseUnits())+2, GetDeviceCaps(clientdc, LOGPIXELSY), 72);
		hfontfind = CreateFontIndirect(&logfind);
		ReleaseDC(client, clientdc);
	}
}

BOOL SetClientFont(BOOL bPrimary)
{
#ifdef USE_RICH_EDIT
	HDC clientDC;
	CHARFORMAT cf;
	TCHAR szFace[MAXFONT];
	TEXTMETRIC tm;
	CHARRANGE cr;
	BOOL bUseSystem;

	bUseSystem = bPrimary ? options.bSystemColours : options.bSystemColours2;
	//if (!bPrimary && options.bSecondarySystemColour) bUseSystem = TRUE;

	if (SendMessage(client, EM_CANUNDO, 0, 0)) {
		if (!options.bSuppressUndoBufferPrompt && MessageBox(hwnd, GetString(IDS_FONT_UNDO_WARNING), STR_METAPAD, MB_ICONEXCLAMATION | MB_OKCANCEL) == IDCANCEL) {
			return FALSE;
		}
	}

	SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);

	SendMessage(client, WM_SETREDRAW, (WPARAM)FALSE, 0);

	SetFont(&hfontmain, bPrimary);

	cf.cbSize = sizeof (cf);
	cf.dwMask = CFM_COLOR | CFM_SIZE | CFM_FACE | CFM_BOLD | CFM_CHARSET | CFM_ITALIC;

	SendMessage(client, EM_GETCHARFORMAT, TRUE, (LPARAM)&cf);

	clientDC = GetDC(client);
	SelectObject (clientDC, hfontmain);

	if (!GetTextFace(clientDC, MAXFONT, szFace))
		ReportLastError();

	lstrcpy(cf.szFaceName, szFace);

	if (bPrimary) {
		cf.bCharSet = options.PrimaryFont.lfCharSet;
		cf.bPitchAndFamily = options.PrimaryFont.lfPitchAndFamily;
	}
	else {
		cf.bCharSet = options.SecondaryFont.lfCharSet;
		cf.bPitchAndFamily = options.SecondaryFont.lfPitchAndFamily;
	}

	if (!GetTextMetrics(clientDC, &tm))
		ReportLastError();

	cf.yHeight = 15 * (tm.tmHeight - tm.tmInternalLeading);

	cf.dwEffects = 0;
	if (tm.tmWeight == FW_BOLD) {
		cf.dwEffects |= CFE_BOLD;
	}
	if (tm.tmItalic) {
		cf.dwEffects |= CFE_ITALIC;
	}
	if (bUseSystem)
		cf.dwEffects |= CFE_AUTOCOLOR;
	else
		cf.crTextColor = bPrimary ? options.FontColour : options.FontColour2;

	bLoading = TRUE;
	SendMessage(client, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
	bLoading = FALSE;
	ReleaseDC(client, clientDC);

	UpdateWindowText();
	ApplyHyperlinkColour();

	SendMessage(client, EM_SETBKGNDCOLOR, (WPARAM)bUseSystem, (LPARAM)(bPrimary ? options.BackColour : options.BackColour2));
	SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
	SendMessage(client, WM_SETREDRAW, (WPARAM)TRUE, 0);

	InvalidateRect(hwnd, NULL, TRUE);

	return TRUE;
#else
	SetFont(&hfontmain, bPrimary);
	SendMessage(client, WM_SETFONT, (WPARAM)hfontmain, 0);
	SendMessage(client, EM_SETMARGINS, (WPARAM)EC_LEFTMARGIN, MAKELPARAM(options.nSelectionMarginWidth, 0));
	SetTabStops();
	return TRUE;
#endif
}

void SetTabStops(void)
{
#ifdef USE_RICH_EDIT
	UINT nTmp;
	PARAFORMAT pf;
	int nWidth;
	HDC clientDC;
	BOOL bOldDirty = bDirtyFile;
	CHARRANGE cr, cr2;

	SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);

	SendMessage(client, WM_SETREDRAW, (WPARAM)FALSE, 0);
	cr2.cpMin = 0;
	cr2.cpMax = -1;
	SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr2);

	clientDC = GetDC(client);
	SelectObject (clientDC, hfontmain);

	if (!GetCharWidth(clientDC, (UINT)VK_SPACE, (UINT)VK_SPACE, &nWidth))
		ERROROUT(GetString(IDS_TCHAR_WIDTH_ERROR));

	nTmp = nWidth * 15 * options.nTabStops;

	ZeroMemory(&pf, sizeof(pf)); 
	pf.cbSize = sizeof(PARAFORMAT);
	SendMessage(client, EM_GETPARAFORMAT, 0, (LPARAM)&pf);

	pf.dwMask = PFM_TABSTOPS;
	pf.cTabCount = MAX_TAB_STOPS;
	{
		int itab;
		for (itab = 0; itab < pf.cTabCount; itab++)
			pf.rgxTabs[itab] = (itab+1) * nTmp;
	}
	ReleaseDC(client, clientDC);

	bDirtyFile = TRUE;
	
	if (!SendMessage(client, EM_SETPARAFORMAT, 0, (LPARAM)(PARAFORMAT FAR *)&pf))
		ERROROUT(GetString(IDS_PARA_FORMAT_ERROR));

	bDirtyFile = bOldDirty;

	SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);	
	SendMessage(client, WM_SETREDRAW, (WPARAM)TRUE, 0);
	InvalidateRect(hwnd, NULL, TRUE);
#else
	UINT nTmp = options.nTabStops * 4;

	SendMessage(client, EM_SETTABSTOPS, (WPARAM)1, (LPARAM)&nTmp);
#endif
}

void FixReadOnlyMenu(void)
{
	HMENU hmenu = GetMenu(hwnd);
	if (options.bReadOnlyMenu) {
		MENUITEMINFO mio;
		mio.cbSize = sizeof(MENUITEMINFO);
		mio.fMask = MIIM_TYPE | MIIM_ID | MIIM_STATE;
		mio.fType = MFT_STRING;
		mio.dwTypeData = GetString(IDS_READONLY_MENU);
		mio.wID = ID_READONLY;
		if (bReadOnly)
			mio.fState = MFS_CHECKED;
		else
			mio.fState = 0;

		InsertMenuItem(GetSubMenu(hmenu, 0), READONLYPOS, TRUE, &mio);
	}
	else {
		DeleteMenu(GetSubMenu(hmenu, 0), READONLYPOS, MF_BYPOSITION);
	}
}

void FixMRUMenus(void)
{
	HMENU hmenu = GetMenu(hwnd);
	MENUITEMINFO mio;

	mio.cbSize = sizeof(MENUITEMINFO);
	mio.fMask = MIIM_TYPE | MIIM_SUBMENU;
	mio.fType = MFT_STRING;
	mio.hSubMenu = CreateMenu();	

	if (options.bRecentOnOwn) {
		mio.dwTypeData = GetString(IDS_RECENT_MENU);
		InsertMenuItem(hmenu, 1, TRUE, &mio);
		if (hrecentmenu)
			DestroyMenu(hrecentmenu);
		hrecentmenu = mio.hSubMenu;

		DeleteMenu(GetSubMenu(hmenu, 0), RECENTPOS, MF_BYPOSITION);
		DeleteMenu(GetSubMenu(hmenu, 0), RECENTPOS, MF_BYPOSITION);
	}
	else {
		mio.dwTypeData = GetString(IDS_RECENT_FILES_MENU);
		InsertMenuItem(GetSubMenu(hmenu, 0), RECENTPOS, TRUE, &mio);
		if (hrecentmenu)
			DestroyMenu(hrecentmenu);
		hrecentmenu = mio.hSubMenu;
		mio.hSubMenu = 0;
		mio.fType = MFT_SEPARATOR;
		mio.fMask = MIIM_TYPE;
		InsertMenuItem(GetSubMenu(hmenu, 0), RECENTPOS + 1, TRUE, &mio);
		DeleteMenu(hmenu, 1, MF_BYPOSITION);
	}
	DrawMenuBar(hwnd);
}
