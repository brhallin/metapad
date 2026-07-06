/****************************************************************************/
/*                                                                          */
/*   metapad 3.6                                                            */
/*                                                                          */
/*   Copyright (C) 1999-2011 Alexander Davidson                             */
/*                                                                          */
/*   This program is free software: you can redistribute it and/or modify   */
/*   it under the terms of the GNU General Public License as published by   */
/*   the Free Software Foundation, either version 3 of the License, or      */
/*   (at your option) any later version.                                    */
/*                                                                          */
/*   This program is distributed in the hope that it will be useful,        */
/*   but WITHOUT ANY WARRANTY; without even the implied warranty of         */
/*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the          */
/*   GNU General Public License for more details.                           */
/*                                                                          */
/*   You should have received a copy of the GNU General Public License      */
/*   along with this program.  If not, see <http://www.gnu.org/licenses/>.  */
/*                                                                          */
/****************************************************************************/

#include "metapad.h"

///// Globals /////

SLWA SetLWA = NULL;
HINSTANCE hinstThis = NULL;
HINSTANCE hinstLang = NULL;
HWND hwnd = NULL;
HWND client = NULL;
HWND status = NULL;
HWND toolbar = NULL;
HWND hdlgCancel = NULL;
HWND hdlgFind = NULL;
HANDLE hthread;
HMENU hrecentmenu = NULL;
HFONT hfontmain = NULL;
HFONT hfontfind = NULL;
WNDPROC wpOrigEditProc;
WNDPROC wpOrigFindProc;
TCHAR szCaptionFile[MAXFN], szFile[MAXFN];
TCHAR szFav[MAXFN];
TCHAR szMetapadIni[MAXFN];
TCHAR szDir[MAXFN];
TCHAR szFindText[MAXFIND];
TCHAR szReplaceText[MAXFIND];
TCHAR szStatusMessage[MAXSTRING];
TCHAR _szString[MAXSTRING];
LPTSTR lpszShadow;
BOOL bDirtyFile, bLoading, bMatchCase, bDown, bWholeWord, bUnix, bReadOnly, bBinaryFile;
BOOL bWordWrap, bPrimaryFont, bPrint, bSmartSelect, bShowStatus /*, bWin2k*/;
BOOL bReplacingAll, bShowToolbar, bAlwaysOnTop, bCloseAfterFind, bHasFaves, bNoFindHidden;
BOOL bTransparent;
//BOOL bLinkMenu;
UINT nMRUTop;
UINT nShadowSize;
UINT uFindReplaceMsg;
int nStatusHeight, nToolbarHeight;
TCHAR szCustomFilter[2*MAXSTRING];
BOOL bInsertMode, bHideMessage;
int nReplaceMax;
HWND hwndSheet;
TCHAR FindArray[NUMFINDS][MAXFIND];
TCHAR ReplaceArray[NUMFINDS][MAXFIND];
int nEncodingType;
BOOL g_bDisablePluginVersionChecking;
BOOL g_bIniMode = FALSE;

#ifdef USE_RICH_EDIT
BOOL bUpdated, bHyperlinks;
#endif

#ifndef USE_RICH_EDIT
HBRUSH BackBrush;
BOOL bQuitApp;
#endif

int _fltused = 0x9875; // see CMISCDAT.C for more info on this

CHAR szBOM_UTF_8[] = "\xEF\xBB\xBF";  // 0xEF, 0xBB, 0xBF / "\357\273\277" - leave off _T() macro.
CHAR szBOM_UTF_16[] = "\377\376";  // 0xFF, 0xFE - leave off _T() macro.
CHAR szBOM_UTF_16_BE[] = "\376\377";  // 0xFE, 0xFF - leave off _T() macro.

option_struct options;

///// Implementation /////

LPTSTR GetString(UINT uID)
{
	LoadString(hinstLang, uID, _szString, MAXSTRING);
	return _szString;
}

LRESULT APIENTRY FindProc(HWND hwndFind, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg) {
	case WM_COMMAND:
		if ((LOWORD(wParam) == IDC_ESCAPE || LOWORD(wParam) == IDC_ESCAPE2) && HIWORD(wParam) == BN_CLICKED) {
			HMENU hmenu = LoadMenu(hinstLang, (LPCTSTR)IDR_ESCAPE_SEQUENCES);
			HMENU hsub = GetSubMenu(hmenu, 0);
			RECT rect;
			UINT id;
			TCHAR szText[MAXFIND];

			SendMessage(hwnd, WM_INITMENUPOPUP, (WPARAM)hsub, MAKELPARAM(1, FALSE));
			if (LOWORD(wParam) == IDC_ESCAPE) {
				GetWindowRect(GetDlgItem(hwndFind, IDC_ESCAPE), &rect);
				SendDlgItemMessage(hwndFind, ID_DROP_FIND, WM_GETTEXT, (WPARAM)MAXFIND, (LPARAM)szText);
			}
			else {
				GetWindowRect(GetDlgItem(hwndFind, IDC_ESCAPE2), &rect);
				SendDlgItemMessage(hwndFind, ID_DROP_REPLACE, WM_GETTEXT, (WPARAM)MAXFIND, (LPARAM)szText);
			}

			if (bNoFindHidden) {
				MENUITEMINFO mio;

				mio.cbSize = sizeof(MENUITEMINFO);
				mio.fMask = MIIM_STATE;
				mio.fState = MFS_CHECKED;
				SetMenuItemInfo(hsub, ID_ESCAPE_DISABLE, FALSE, &mio);
				EnableMenuItem(hsub, ID_ESCAPE_NEWLINE, MF_BYCOMMAND | MF_GRAYED);
				EnableMenuItem(hsub, ID_ESCAPE_TAB, MF_BYCOMMAND | MF_GRAYED);
				EnableMenuItem(hsub, ID_ESCAPE_BACKSLASH, MF_BYCOMMAND | MF_GRAYED);
			}

			id = TrackPopupMenuEx(hsub, TPM_RETURNCMD | TPM_TOPALIGN | TPM_LEFTALIGN | TPM_RIGHTBUTTON, rect.left, rect.bottom, hwnd, NULL);

			switch (id) {
			case ID_ESCAPE_NEWLINE:
				lstrcat(szText, _T("\\n"));
				break;
			case ID_ESCAPE_TAB:
				lstrcat(szText, _T("\\t"));
				break;
			case ID_ESCAPE_BACKSLASH:
				lstrcat(szText, _T("\\\\"));
				break;
			case ID_ESCAPE_DISABLE:
				bNoFindHidden = !GetCheckedState(hsub, ID_ESCAPE_DISABLE, TRUE);
				break;
			}

			if (LOWORD(wParam) == IDC_ESCAPE) {
				SendDlgItemMessage(hwndFind, ID_DROP_FIND, WM_SETTEXT, (WPARAM)(BOOL)FALSE, (LPARAM)szText);
			}
			else {
				SendDlgItemMessage(hwndFind, ID_DROP_REPLACE, WM_SETTEXT, (WPARAM)(BOOL)FALSE, (LPARAM)szText);
			}

			DestroyMenu(hmenu);
		}
		break;
	}
	return CallWindowProc(wpOrigFindProc, hwndFind, uMsg, wParam, lParam);
}

LRESULT APIENTRY EditProc(HWND hwndEdit, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg) {
#ifdef USE_RICH_EDIT
	case WM_VSCROLL:
	case WM_HSCROLL:
		if ((uMsg == WM_HSCROLL && LOWORD(wParam) == SB_LINERIGHT || LOWORD(wParam) == SB_PAGERIGHT) ||
		   (uMsg == WM_VSCROLL && LOWORD(wParam) == SB_LINEDOWN || LOWORD(wParam) == SB_PAGEDOWN)) {
			SCROLLINFO si;
			UINT nSbType = (uMsg == WM_VSCROLL ? SB_VERT : SB_HORZ);

			SendMessage(hwndEdit, WM_SETREDRAW, (WPARAM)FALSE, 0);
			if (EnableScrollBar(hwndEdit, nSbType, ESB_ENABLE_BOTH)) {
				EnableScrollBar(hwndEdit, nSbType, ESB_DISABLE_BOTH);
				SendMessage(hwndEdit, WM_SETREDRAW, (WPARAM)TRUE, 0);
				return 0;
			}
			SendMessage(hwndEdit, WM_SETREDRAW, (WPARAM)TRUE, 0);

			si.cbSize = sizeof(si);
			si.fMask = SIF_PAGE|SIF_POS|SIF_RANGE;
			GetScrollInfo(hwndEdit, nSbType, &si);
			if (si.nPos >= si.nMax - (int)si.nPage + 1)
				return 0;

			CallWindowProc(wpOrigEditProc, hwndEdit, uMsg, wParam, lParam);

			if (LOWORD(wParam) == SB_PAGERIGHT) {
				GetScrollInfo(hwndEdit, nSbType, &si);
				SendMessage(hwndEdit, uMsg, MAKEWPARAM(SB_THUMBPOSITION, si.nPos), 0);
			}
		}
		else {
			CallWindowProc(wpOrigEditProc, hwndEdit, uMsg, wParam, lParam);
		}
		return 0;
	case WM_MOUSEWHEEL:
		{
			UINT i, nLines = 3;

			SystemParametersInfo(SPI_GETWHEELSCROLLLINES, 0, &nLines, 0);
			if (nLines > 1000) {
				PostMessage(hwndEdit, WM_VSCROLL, (short)HIWORD(wParam) > 0 ? SB_PAGEUP : SB_PAGEDOWN, 0);
			}
			else {
				for (i = 0; i < nLines; ++i) {
					PostMessage(hwndEdit, WM_VSCROLL, (short)HIWORD(wParam) > 0 ? SB_LINEUP : SB_LINEDOWN, 0);
				}
			}
		}
		return 0;
	case WM_PASTE:
		return 0;
#endif

#ifdef USE_BOOKMARKS
	case WM_PAINT:
		{
			HDC clientDC = GetDC(client);
			TEXTMETRIC tm;
			LRESULT lRes = CallWindowProc(wpOrigEditProc, hwndEdit, uMsg, wParam, lParam);
			INT nFontHeight, nVis;

			INT nLine = 5;

			SelectObject (clientDC, hfontmain);

			if (!GetTextMetrics(clientDC, &tm))
				ReportLastError();

			nFontHeight = (tm.tmHeight /*- tm.tmInternalLeading*/);

			nVis = CallWindowProc(wpOrigEditProc, hwndEdit, EM_GETFIRSTVISIBLELINE, 0, 0);

			if (nVis < nLine) {
				nLine -= nVis;
				SetPixel(clientDC, 4, -(nFontHeight/2) + nFontHeight * nLine, RGB(255, 0, 255));
				SetPixel(clientDC, 3, -(1+nFontHeight/2) + nFontHeight * nLine, RGB(255, 0, 255));
				SetPixel(clientDC, 4, -(1+nFontHeight/2) + nFontHeight * nLine, RGB(255, 0, 255));
				SetPixel(clientDC, 5, -(1+nFontHeight/2) + nFontHeight * nLine, RGB(255, 0, 255));
				SetPixel(clientDC, 4, -(2+nFontHeight/2) + nFontHeight * nLine, RGB(255, 0, 255));
			}

			ReleaseDC(client, clientDC);
			return lRes;
		}
		break;
#endif
	case WM_LBUTTONUP:
	case WM_LBUTTONDOWN:
		{
			LRESULT lRes = CallWindowProc(wpOrigEditProc, hwndEdit, uMsg, wParam, lParam);
			UpdateStatus();
			return lRes;
		}
	case WM_LBUTTONDBLCLK:
#ifndef USE_RICH_EDIT
		if (bSmartSelect) {

			CHARRANGE cr;

			SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
			CallWindowProc(wpOrigEditProc, hwndEdit, uMsg, wParam, lParam);
			SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
			SelectWord(FALSE, TRUE, TRUE);
			return 0;
		}
		else {
			return CallWindowProc(wpOrigEditProc, hwndEdit, uMsg, wParam, lParam);
		}
#else
		{
			CHARRANGE cr;

			SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
			CallWindowProc(wpOrigEditProc, hwndEdit, uMsg, wParam, lParam);
			SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
			SelectWord(FALSE, bSmartSelect, TRUE);
			return 0;
		}
//		if (!bSmartSelect) {
/*		}
		else {
			return CallWindowProc(wpOrigEditProc, hwndEdit, uMsg, wParam, lParam);
		}*/
#endif
	case WM_RBUTTONUP:
		{
			HMENU hmenu = LoadMenu(hinstLang, MAKEINTRESOURCE(IDR_POPUP));
			HMENU hsub = GetSubMenu(hmenu, 0);
			POINT pt;
			UINT id;
			CHARRANGE cr;

#ifndef USE_RICH_EDIT
			DeleteMenu(hsub, 1, MF_BYPOSITION);
#endif

/*			if (bLinkMenu) {
				bLinkMenu = FALSE;
			}
*/
#ifdef USE_RICH_EDIT
			SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
#else
			SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
#endif
			if (options.bContextCursor) {
				if (cr.cpMin == cr.cpMax) {
#ifdef USE_RICH_EDIT
					BOOL bOld = options.bLinkDoubleClick;
					options.bLinkDoubleClick = TRUE;
#endif
					SendMessage(hwndEdit, WM_LBUTTONDOWN, wParam, lParam);
					SendMessage(hwndEdit, WM_LBUTTONUP, wParam, lParam);
#ifdef USE_RICH_EDIT
					options.bLinkDoubleClick = bOld;
#endif
				}
			}
			SendMessage(hwnd, WM_INITMENUPOPUP, (WPARAM)hsub, MAKELPARAM(1, FALSE));
			GetCursorPos(&pt);
			id = TrackPopupMenuEx(hsub, TPM_RETURNCMD | TPM_TOPALIGN | TPM_LEFTALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, hwnd, NULL);
			PostMessage(hwnd, WM_COMMAND, MAKEWPARAM(id, 0), 0);
			DestroyMenu(hmenu);
			return 0;
		}
	case WM_KEYUP:
	case WM_KEYDOWN:
		{
			LRESULT lRes = CallWindowProc(wpOrigEditProc, hwndEdit, uMsg, wParam, lParam);
			UpdateStatus();
			return lRes;
		}
	case WM_CHAR:
		if ((TCHAR) wParam == '\r') {
			CallWindowProc(wpOrigEditProc, hwndEdit, uMsg, wParam, lParam);
			if (options.bAutoIndent) {
				int i = 0;
				LONG lLineLen, lLine;
				LPTSTR szBuffer, szIndent;
				CHARRANGE cr;

#ifdef USE_RICH_EDIT
				CallWindowProc(wpOrigEditProc, client, EM_EXGETSEL, 0, (LPARAM)&cr);
				lLine = CallWindowProc(wpOrigEditProc, client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMin);
#else
				CallWindowProc(wpOrigEditProc, client, EM_GETSEL, (WPARAM)&cr.cpMin, 0);
				lLine = CallWindowProc(wpOrigEditProc, client, EM_LINEFROMCHAR, (WPARAM)cr.cpMin, 0);
#endif
				lLineLen = CallWindowProc(wpOrigEditProc, client, EM_LINELENGTH, (WPARAM)cr.cpMin, 0);

				lLineLen = CallWindowProc(wpOrigEditProc, client, EM_LINELENGTH, (WPARAM)cr.cpMin - 1, 0);

				szBuffer = (LPTSTR) GlobalAlloc(GPTR, (lLineLen+2) * sizeof(TCHAR));
				szIndent = (LPTSTR) GlobalAlloc(GPTR, (lLineLen+2) * sizeof(TCHAR));

				*((LPWORD)szBuffer) = (USHORT)(lLineLen + 1);
				CallWindowProc(wpOrigEditProc, client, EM_GETLINE, (WPARAM)lLine - 1, (LPARAM)(LPCTSTR)szBuffer);
				szBuffer[lLineLen] = '\0';
				while (szBuffer[i] == '\t' || szBuffer[i] == ' ') {
					szIndent[i] = szBuffer[i];
					i++;
				}
				szIndent[i] = '\0';
				CallWindowProc(wpOrigEditProc, client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)szIndent);
				GlobalFree((HGLOBAL)szBuffer);
				GlobalFree((HGLOBAL)szIndent);
			}
			return 0;
		}
		break;
	case EM_REPLACESEL:
		{
			LRESULT lTmp;
			LONG lStartLine, lEndLine;
			CHARRANGE cr;

#ifdef USE_RICH_EDIT
			SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
			lStartLine = SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMin);
			lEndLine = SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMax);
#else
			SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
			lStartLine = SendMessage(client, EM_LINEFROMCHAR, (WPARAM)cr.cpMin, 0);
			lEndLine = SendMessage(client, EM_LINEFROMCHAR, (WPARAM)cr.cpMax, 0);
#endif

			if (cr.cpMin == cr.cpMax || lStartLine == lEndLine) break;

			if (!bReplacingAll)
				SendMessage(hwndEdit, WM_SETREDRAW, (WPARAM)FALSE, 0);
			lTmp = CallWindowProc(wpOrigEditProc, hwndEdit, uMsg, wParam, lParam);
			if (!bReplacingAll)
				SendMessage(hwndEdit, WM_SETREDRAW, (WPARAM)TRUE, 0);
			SetWindowPos(client, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

			return lTmp;
		}
	}
	return CallWindowProc(wpOrigEditProc, hwndEdit, uMsg, wParam, lParam);
}

LRESULT WINAPI MainWndProc(HWND hwndMain, UINT Msg, WPARAM wParam, LPARAM lParam)
{
	if (Msg == WM_COMMAND && ID_FAV_RANGE_BASE < LOWORD(wParam) && LOWORD(wParam) <= ID_FAV_RANGE_MAX) {
		LoadFileFromMenu(LOWORD(wParam), FALSE);
		return FALSE;
	}

	switch(Msg) {
//	case WM_ERASEBKGND:
//		return (LRESULT)1;
	case WM_DESTROY:
		if (options.bSaveWindowPlacement && !options.bStickyWindow)
			SaveWindowPlacement(hwndMain);
		SaveMenusAndData();
		CleanUp();
		PostQuitMessage(0);
		break;
	case WM_ACTIVATE:
		UpdateStatus();
		SetFocus(client);
		break;
	case WM_DROPFILES:
		{
			HDROP hDrop = (HDROP) wParam;

			if (!SaveIfDirty())
				break;

			DragQueryFile(hDrop, 0, szFile, MAXFN);
			DragFinish(hDrop);

			bLoading = TRUE;
			bHideMessage = FALSE;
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
			break;
		}
	case WM_SIZING:
		InvalidateRect(client, NULL, FALSE); // ML: for decreasing window size, update scroll bar
		break;
	case WM_SIZE: {
		if (client == NULL) break;
		SetWindowPos(client, 0, 0, GetToolbarHeight(), LOWORD(lParam), HIWORD(lParam) - GetStatusHeight() - GetToolbarHeight(), SWP_SHOWWINDOW);
		if (bWordWrap) {
			SetWindowLong(client, GWL_STYLE, GetWindowLong(client, GWL_STYLE) & ~WS_HSCROLL);
			SetWindowPos(client, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
			UpdateStatus();
		}
		if (bShowStatus) {
			SendMessage(status, WM_SIZE, 0, 0);
			InvalidateRect(status, NULL, TRUE);
		}

		if (bShowToolbar)
			SendMessage(toolbar, WM_SIZE, 0, 0);

		break;
	}
#ifndef USE_RICH_EDIT
	case WM_CTLCOLOREDIT:
		if ((HWND)lParam == client) {
			/*
			if (!bPrimaryFont && options.bSecondarySystemColour) {
				SetBkColor((HDC)wParam, GetSysColor(COLOR_WINDOW));
				SetTextColor((HDC)wParam, GetSysColor(COLOR_WINDOWTEXT));
				if (BackBrush)
					DeleteObject(BackBrush);
				BackBrush = CreateSolidBrush(GetSysColor(COLOR_WINDOW));
			}
			*/
			SetBkColor((HDC)wParam, bPrimaryFont ? options.BackColour : options.BackColour2);
			SetTextColor((HDC)wParam, bPrimaryFont ? options.FontColour : options.FontColour2);
			if (BackBrush)
				DeleteObject(BackBrush);
			BackBrush = CreateSolidBrush(bPrimaryFont ? options.BackColour : options.BackColour2);
			return (long)BackBrush;
		}
		break;
#endif
	case WM_CLOSE:
		if (!SaveIfDirty())
			break;
		DestroyWindow(hwndMain);
		break;
	case WM_QUERYENDSESSION:
		if (!SaveIfDirty())
			return FALSE;
		else
			return TRUE;
	case WM_INITMENUPOPUP: {
		HMENU hmenuPopup = (HMENU) wParam;
		INT nPos = LOWORD(lParam);
		if ((BOOL)HIWORD(lParam) == TRUE)
			break;

		if (nPos == EDITPOS) {
			CHARRANGE cr;

			if (IsClipboardFormatAvailable(CF_TEXT))
				EnableMenuItem(hmenuPopup, ID_MYEDIT_PASTE, MF_BYCOMMAND | MF_ENABLED);
			else
				EnableMenuItem(hmenuPopup, ID_MYEDIT_PASTE, MF_BYCOMMAND | MF_GRAYED);
/*
#ifdef USE_RICH_EDIT
			if (SendMessage(client, EM_CANPASTE, 0, 0))
				EnableMenuItem(hmenuPopup, ID_MYEDIT_PASTE, MF_BYCOMMAND | MF_ENABLED);
			else
				EnableMenuItem(hmenuPopup, ID_MYEDIT_PASTE, MF_BYCOMMAND | MF_GRAYED);
#endif
*/
			if (bWordWrap)
				EnableMenuItem(hmenuPopup, ID_COMMIT_WORDWRAP, MF_BYCOMMAND | MF_ENABLED);
			else
				EnableMenuItem(hmenuPopup, ID_COMMIT_WORDWRAP, MF_BYCOMMAND | MF_GRAYED);

#ifdef USE_RICH_EDIT
			SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
#else
			SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
#endif
			if (cr.cpMin == cr.cpMax) {
				EnableMenuItem(hmenuPopup, ID_MYEDIT_CUT, MF_BYCOMMAND | MF_GRAYED);
				EnableMenuItem(hmenuPopup, ID_MYEDIT_COPY, MF_BYCOMMAND | MF_GRAYED);
				EnableMenuItem(hmenuPopup, ID_MYEDIT_DELETE, MF_BYCOMMAND | MF_GRAYED);
			}
			else {
				EnableMenuItem(hmenuPopup, ID_MYEDIT_CUT, MF_BYCOMMAND | MF_ENABLED);
				EnableMenuItem(hmenuPopup, ID_MYEDIT_COPY, MF_BYCOMMAND | MF_ENABLED);
				EnableMenuItem(hmenuPopup, ID_MYEDIT_DELETE, MF_BYCOMMAND | MF_ENABLED);
			}
			if (SendMessage(client, EM_CANUNDO, 0, 0))
				EnableMenuItem(hmenuPopup, ID_MYEDIT_UNDO, MF_BYCOMMAND | MF_ENABLED);
			else
				EnableMenuItem(hmenuPopup, ID_MYEDIT_UNDO, MF_BYCOMMAND | MF_GRAYED);
#ifdef USE_RICH_EDIT
			if (SendMessage(client, EM_CANREDO, 0, 0))
				EnableMenuItem(hmenuPopup, ID_MYEDIT_REDO, MF_BYCOMMAND | MF_ENABLED);
			else
				EnableMenuItem(hmenuPopup, ID_MYEDIT_REDO, MF_BYCOMMAND | MF_GRAYED);
#endif
		}
		else if (nPos == 0) {
			if (szFile[0] != '\0') {
				EnableMenuItem(hmenuPopup, ID_RELOAD_CURRENT, MF_BYCOMMAND | MF_ENABLED);
				EnableMenuItem(hmenuPopup, ID_READONLY, MF_BYCOMMAND | MF_ENABLED);
			}
			else {
				EnableMenuItem(hmenuPopup, ID_RELOAD_CURRENT, MF_BYCOMMAND | MF_GRAYED);
				EnableMenuItem(hmenuPopup, ID_READONLY, MF_BYCOMMAND | MF_GRAYED);
			}
		}
		else if (!options.bNoFaves && nPos == FAVEPOS) {
			if (szFile[0] != '\0') {
				EnableMenuItem(hmenuPopup, ID_FAV_ADD, MF_BYCOMMAND | MF_ENABLED);
			}
			else {
				EnableMenuItem(hmenuPopup, ID_FAV_ADD, MF_BYCOMMAND | MF_GRAYED);
			}
			if (bHasFaves) {
				EnableMenuItem(hmenuPopup, ID_FAV_EDIT, MF_BYCOMMAND | MF_ENABLED);
			}
			else {
				EnableMenuItem(hmenuPopup, ID_FAV_EDIT, MF_BYCOMMAND | MF_GRAYED);
			}

		}
		break;
	}
	case WM_NOTIFY: {
		switch (((LPNMHDR)lParam)->code) {
			case TTN_NEEDTEXT: {
				LPTOOLTIPTEXT lpttt = (LPTOOLTIPTEXT)lParam;
				switch (lpttt->hdr.idFrom) {
					/*
					case ID_NEW_INSTANCE:
						lpttt->lpszText = GetString(IDS_NEW_INSTANCE);
						break;
					*/
					case ID_MYFILE_NEW:
						lpttt->lpszText = GetString(IDS_TB_NEWFILE);
						break;
					case ID_MYFILE_OPEN:
						lpttt->lpszText = GetString(IDS_TB_OPENFILE);
						break;
					case ID_MYFILE_SAVE:
						lpttt->lpszText = GetString(IDS_TB_SAVEFILE);
						break;
					case ID_PRINT:
						lpttt->lpszText = GetString(IDS_TB_PRINT);
						break;
					case ID_FIND:
						lpttt->lpszText = GetString(IDS_TB_FIND);
						break;
					case ID_REPLACE:
						lpttt->lpszText = GetString(IDS_TB_REPLACE);
						break;
					case ID_MYEDIT_CUT:
						lpttt->lpszText = GetString(IDS_TB_CUT);
						break;
					case ID_MYEDIT_COPY:
						lpttt->lpszText = GetString(IDS_TB_COPY);
						break;
					case ID_MYEDIT_PASTE:
						lpttt->lpszText = GetString(IDS_TB_PASTE);
						break;
					case ID_MYEDIT_UNDO:
						lpttt->lpszText = GetString(IDS_TB_UNDO);
						break;
#ifdef USE_RICH_EDIT
					case ID_MYEDIT_REDO:
						lpttt->lpszText = GetString(IDS_TB_REDO);
						break;
#endif
					case ID_VIEW_OPTIONS:
						lpttt->lpszText = GetString(IDS_TB_SETTINGS);
						break;
					case ID_RELOAD_CURRENT:
						lpttt->lpszText = GetString(IDS_TB_REFRESH);
						break;
					case ID_EDIT_WORDWRAP:
						lpttt->lpszText = GetString(IDS_TB_WORDWRAP);
						break;
					case ID_FONT_PRIMARY:
						lpttt->lpszText = GetString(IDS_TB_PRIMARYFONT);
						break;
					case ID_ALWAYSONTOP:
						lpttt->lpszText = GetString(IDS_TB_ONTOP);
						break;
					case ID_FILE_LAUNCHVIEWER:
						lpttt->lpszText = GetString(IDS_TB_PRIMARYVIEWER);
						break;
					case ID_LAUNCH_SECONDARY_VIEWER:
						lpttt->lpszText = GetString(IDS_TB_SECONDARYVIEWER);
						break;
				}
				break;
			}
#ifdef USE_RICH_EDIT
			case EN_LINK: {
				ENLINK* pLink = (ENLINK *) lParam;
				switch (pLink->msg) {
					case WM_SETCURSOR: {
						HCURSOR hcur;
						if (options.bLinkDoubleClick)
							hcur = LoadCursor(NULL, IDC_ARROW);
						else
							hcur = LoadCursor(hinstThis, MAKEINTRESOURCE(IDC_MYHAND));
						SetCursor(hcur);
						return (LRESULT)1;
					}
/*
					case WM_RBUTTONDOWN:
						bLinkMenu = TRUE;
						break;
					case WM_RBUTTONUP:
						bLinkMenu = FALSE;
						break;
*/
					case WM_LBUTTONUP:
						if (options.bLinkDoubleClick) break;
					case WM_LBUTTONDBLCLK: {
						TEXTRANGE tr;

						tr.chrg.cpMin = pLink->chrg.cpMin;
						tr.chrg.cpMax = pLink->chrg.cpMax;
						tr.lpstrText = (LPTSTR) GlobalAlloc(GPTR, (pLink->chrg.cpMax - pLink->chrg.cpMin + 1) * sizeof(TCHAR));

						SendMessage(client, EM_GETTEXTRANGE, 0, (LPARAM)&tr);

						ShellExecute(NULL, NULL, tr.lpstrText, NULL, NULL, SW_SHOWNORMAL);
						GlobalFree((HGLOBAL)tr.lpstrText);
						break;
					}
				}
			}
#endif
		}
		break;
	}
	case WM_COMMAND:
		switch LOWORD(wParam) {
			case ID_CLIENT:
				switch (HIWORD(wParam)) {
#ifdef USE_RICH_EDIT
					case EN_UPDATE:
						if (!bUpdated) {
							bUpdated = TRUE;
							UpdateStatus();
						}
						break;
#endif
					case EN_CHANGE: {
						if (!bDirtyFile && !bLoading) {
							int nMax = GetWindowTextLength(hwndMain);
							TCHAR szTmp[MAXFN];
							szTmp[0] = ' ';
							szTmp[1] = '*';
							szTmp[2] = ' ';
							GetWindowText(hwndMain, szTmp + 3, nMax + 1);
							SetWindowText(hwndMain, szTmp);
							bDirtyFile = TRUE;
						}
						bHideMessage = TRUE;
						break;
					}
#ifdef USE_RICH_EDIT
					case EN_STOPNOUNDO:
						ERROROUT(GetString(IDS_CANT_UNDO_WARNING));
						break;
#endif
					case EN_ERRSPACE:
					case EN_MAXTEXT:
#ifdef USE_RICH_EDIT
						{
							TCHAR szBuffer[100];
							wsprintf(szBuffer, GetString(IDS_MEMORY_LIMIT), GetWindowTextLength(client));
							ERROROUT(szBuffer);
						}
#else
						if (bLoading) {
							if (options.bAlwaysLaunch || MessageBox(hwnd, GetString(IDS_QUERY_LAUNCH_VIEWER), STR_METAPAD, MB_ICONQUESTION | MB_YESNO) == IDYES) {
								if (options.szBrowser[0] == '\0') {
									MessageBox(hwnd, GetString(IDS_PRIMARY_VIEWER_MISSING), STR_METAPAD, MB_OK|MB_ICONEXCLAMATION);
									SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(ID_VIEW_OPTIONS, 0), 0);
									szFile[0] = '\0';
									break;
								}
								LaunchPrimaryExternalViewer();
							}
							bLoading = FALSE;
							if (!IsWindowVisible(hwnd))
								bQuitApp = TRUE;
						}
						else {
							MessageBox(hwnd, GetString(IDS_LE_MEMORY_LIMIT), STR_METAPAD, MB_ICONEXCLAMATION | MB_OK);
						}
#endif
				}
				break;
			case ID_SAVE_AND_QUIT:
				if (!SaveCurrentFile())
					break;
				options.bQuickExit = TRUE;
			case ID_MYFILE_QUICK_EXIT:
				if (!options.bQuickExit || bLoading)
					break;
			case ID_MYFILE_EXIT:
				SendMessage(hwndMain, WM_CLOSE, 0, 0L);
				break;
			case ID_FIND_NEXT:
				if (szFindText[0] != '\0') {
					SearchFile(szFindText, bMatchCase, FALSE, TRUE, bWholeWord);
					SendMessage(client, EM_SCROLLCARET, 0, 0);
				}
				else {
					bDown = TRUE;
					SendMessage(hwndMain, WM_COMMAND, MAKEWPARAM(ID_FIND, 0), 0);
				}
				break;
			case ID_FIND_PREV_WORD:
			case ID_FIND_NEXT_WORD:
				SelectWord(TRUE, TRUE, TRUE);
				if (szFindText[0] != '\0') {
					SearchFile(szFindText, bMatchCase, FALSE, (LOWORD(wParam) == ID_FIND_NEXT_WORD ? TRUE : FALSE), bWholeWord);
					SendMessage(client, EM_SCROLLCARET, 0, 0);
				}
				break;
			case ID_FIND_PREV:
				if (szFindText[0] != '\0') {
					SearchFile(szFindText, bMatchCase, FALSE, FALSE, bWholeWord);
					SendMessage(client, EM_SCROLLCARET, 0, 0);
				}
				else {
					bDown = FALSE;
					SendMessage(hwndMain, WM_COMMAND, MAKEWPARAM(ID_FIND, 0), 0);
				}
				break;
			case ID_FIND: {
				static FINDREPLACE fr;

				if (hdlgFind) {
					SetFocus(hdlgFind);
					break;
				}

				lstrcpy(szFindText, FindArray[0]);

				SelectWord(TRUE, TRUE, !options.bNoFindAutoSelect);

				ZeroMemory(&fr, sizeof(FINDREPLACE));
				fr.lStructSize = sizeof(FINDREPLACE);
				fr.hwndOwner = hwndMain;
				fr.lpstrFindWhat = szFindText;
				fr.wFindWhatLen = MAXFIND * sizeof(TCHAR);

				fr.hInstance = hinstLang;
				fr.lpTemplateName = MAKEINTRESOURCE(IDD_FIND);
				fr.Flags = FR_ENABLETEMPLATE;

				if (bWholeWord)
					fr.Flags |= FR_WHOLEWORD;
				if (bDown)
					fr.Flags |= FR_DOWN;
				if (bMatchCase)
					fr.Flags |= FR_MATCHCASE;

				hdlgFind = FindText(&fr);

				wpOrigFindProc = (WNDPROC)SetWindowLongPtr(hdlgFind, GWLP_WNDPROC, (LONG_PTR)FindProc);

				{
					CHARRANGE cr;
					int i;

#ifdef USE_RICH_EDIT
					SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
#else
					SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
#endif
					SendDlgItemMessage(hdlgFind, IDC_CLOSE_AFTER_FIND, BM_SETCHECK, (WPARAM) bCloseAfterFind, 0);

					SetWindowText(GetDlgItem(hdlgFind, 1152), _T("dummy_find"));

					{
						HBITMAP hb = CreateMappedBitmap(hinstThis, IDB_DROP_ARROW, 0, NULL, 0);
						SendDlgItemMessage(hdlgFind, IDC_ESCAPE, BM_SETIMAGE, IMAGE_BITMAP, (LPARAM)(HANDLE)hb);
					}

					if (options.bCurrentFindFont) {
						SendDlgItemMessage(hdlgFind, ID_DROP_FIND, WM_SETFONT, (WPARAM)hfontfind, 0);
					}
					SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_LIMITTEXT, (WPARAM)MAXFIND, 0);

					for (i = 0; i < NUMFINDS; ++i) {
						if (lstrlen(FindArray[i]))
							SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_ADDSTRING, 0, (WPARAM)FindArray[i]);
					}

					if (lstrlen(szFindText)) {
						SendDlgItemMessage(hdlgFind, ID_DROP_FIND, WM_SETTEXT, 0, (LPARAM)szFindText);
						SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_SETEDITSEL, 0, MAKELPARAM(0, -1));
					}
				}
				break;
			}
			case ID_REPLACE: {
				static FINDREPLACE fr;

				if (hdlgFind) {
					SetFocus(hdlgFind);
					break;
				}

				lstrcpy(szFindText, FindArray[0]);
				lstrcpy(szReplaceText, ReplaceArray[0]);

				SelectWord(TRUE, TRUE, !options.bNoFindAutoSelect);

				ZeroMemory(&fr, sizeof(FINDREPLACE));
				fr.lStructSize = sizeof(FINDREPLACE);
				fr.hwndOwner = hwndMain;
				fr.lpstrFindWhat = szFindText;
				fr.wFindWhatLen = MAXFIND * sizeof(TCHAR);
				fr.lpstrReplaceWith = szReplaceText;
				fr.wReplaceWithLen = MAXFIND * sizeof(TCHAR);

				fr.hInstance = hinstLang;
				fr.lpTemplateName = MAKEINTRESOURCE(IDD_REPLACE);
				fr.Flags = FR_ENABLETEMPLATE;

				if (bWholeWord)
					fr.Flags |= FR_WHOLEWORD;
				if (bDown)
					fr.Flags |= FR_DOWN;
				if (bMatchCase)
					fr.Flags |= FR_MATCHCASE;


				hdlgFind = ReplaceText(&fr);

				wpOrigFindProc = (WNDPROC)SetWindowLongPtr(hdlgFind, GWLP_WNDPROC, (LONG_PTR)FindProc);

				{
					CHARRANGE cr;
					int i;
#ifdef USE_RICH_EDIT
					SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
#else
					SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
#endif

					SetWindowText(GetDlgItem(hdlgFind, 1152), _T("dummy_repl"));

					{
						HBITMAP hb = CreateMappedBitmap(hinstThis, IDB_DROP_ARROW, 0, NULL, 0);
						SendDlgItemMessage(hdlgFind, IDC_ESCAPE, BM_SETIMAGE, IMAGE_BITMAP, (LPARAM)(HANDLE)hb);
						SendDlgItemMessage(hdlgFind, IDC_ESCAPE2, BM_SETIMAGE, IMAGE_BITMAP, (LPARAM)(HANDLE)hb);
					}

					SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_LIMITTEXT, (WPARAM)MAXFIND, 0);
					SendDlgItemMessage(hdlgFind, ID_DROP_REPLACE, CB_LIMITTEXT, (WPARAM)MAXFIND, 0);

					for (i = 0; i < NUMFINDS; ++i) {
						if (lstrlen(FindArray[i]))
							SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_ADDSTRING, 0, (LPARAM)FindArray[i]);
						if (lstrlen(ReplaceArray[i]))
							SendDlgItemMessage(hdlgFind, ID_DROP_REPLACE, CB_ADDSTRING, 0, (LPARAM)ReplaceArray[i]);
					}

					if (options.bCurrentFindFont) {
						SendDlgItemMessage(hdlgFind, ID_DROP_FIND, WM_SETFONT, (WPARAM)hfontfind, 0);
						SendDlgItemMessage(hdlgFind, ID_DROP_REPLACE, WM_SETFONT, (WPARAM)hfontfind, 0);
					}
					SendDlgItemMessage(hdlgFind, ID_DROP_REPLACE, CB_SETEDITSEL, 0, 0);

					if (lstrlen(szFindText)) {
						SendDlgItemMessage(hdlgFind, ID_DROP_FIND, WM_SETTEXT, 0, (LPARAM)szFindText);
						SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_SETEDITSEL, 0, MAKELPARAM(0, -1));
					}

#ifdef USE_RICH_EDIT
					if (SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMin) == SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMax))
#else
					if (SendMessage(client, EM_LINEFROMCHAR, (WPARAM)cr.cpMin, 0) == SendMessage(client, EM_LINEFROMCHAR, (WPARAM)cr.cpMax, 0))
#endif
						SendDlgItemMessage(hdlgFind, IDC_RADIO_WHOLE, BM_SETCHECK, (WPARAM)BST_CHECKED, 0);
					else
						SendDlgItemMessage(hdlgFind, IDC_RADIO_SELECTION, BM_SETCHECK, (WPARAM)BST_CHECKED, 0);
				}
				break;
			}
			case ID_MYEDIT_DELETE:
				SendMessage(client, WM_CLEAR, 0, 0);
				UpdateStatus();
				break;
#ifdef USE_RICH_EDIT
			case ID_MYEDIT_REDO:
				SendMessage(client, EM_REDO, 0, 0);
				UpdateStatus();
				break;
#endif
			case ID_MYEDIT_UNDO: {
				/*
				BOOL bOldDirty = FALSE;
				if (bDirtyFile)
					bOldDirty = TRUE;
				*/
				SendMessage(client, EM_UNDO, 0, 0);
				/*
				if (bOldDirty && bDirtyFile && !SendMessage(client, EM_CANUNDO, 0, 0)) {
					TCHAR szBuffer[MAXFN];

					bDirtyFile = FALSE;
					GetWindowText(hwndMain, szBuffer, GetWindowTextLength(hwndMain) + 1);
					SetWindowText(hwndMain, szBuffer + 3);
					bLoading = FALSE;
				}
				*/
				UpdateStatus();
				break;
			}
#ifdef USE_RICH_EDIT
			case ID_MYEDIT_CUT:
			case ID_MYEDIT_COPY:
				{
#if TRUE // new cut/copy (for chinese crash)
					HGLOBAL hMem, hMem2;
					LPTSTR szOrig, szNew;

					if (LOWORD(wParam) == ID_MYEDIT_CUT) {
						SendMessage(client, WM_CUT, 0, 0);
					}
					else {
						SendMessage(client, WM_COPY, 0, 0);
					}

					if (!OpenClipboard(hwnd)) {
						// unknown error - used to popup a message here
						// but removed it since it was happening spuriously
						// and did not actually affect the copy (multiple incoming copy msgs?)
						break;
					}
					else {
						hMem = GetClipboardData(CF_TEXT);
						if (hMem) {
							DWORD dwLastError;
							szOrig = GlobalLock(hMem);

							hMem2 = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, sizeof(TCHAR) * (lstrlen(szOrig) + 2));
							szNew = GlobalLock(hMem2);
							if (szNew && szOrig) {
								lstrcpy(szNew, szOrig);
							}
							else {
								ERROROUT(GetString(IDS_GLOBALLOCK_ERROR));
								break;
							}
							SetLastError(NO_ERROR);
							if (!GlobalUnlock(hMem) && (dwLastError = GetLastError()) != NO_ERROR) {
								ERROROUT(GetString(IDS_CLIPBOARD_UNLOCK_ERROR));
								SetLastError(dwLastError);
								ReportLastError();
								break;
							}
							if (!GlobalUnlock(hMem2) && (dwLastError = GetLastError()) != NO_ERROR) {
								ERROROUT(GetString(IDS_CLIPBOARD_UNLOCK_ERROR));
								SetLastError(dwLastError);
								ReportLastError();
								break;
							}
							if (!EmptyClipboard()) {
								ReportLastError();
								break;
							}
							if (!SetClipboardData(CF_TEXT, hMem2)) {
								ReportLastError();
								break;
							}
						}
						CloseClipboard();
					}
#else // old cut/copy

					HGLOBAL hMem;
					LPTSTR strTmp;
					LPTSTR szSrc;
					CHARRANGE cr;
					DWORD dwLastError;

					SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
					if (cr.cpMin == cr.cpMax) break;
/*
{
	TCHAR str[100];
	wsprintf(str, "Selection length = %d", cr.cpMax - cr.cpMin);
	ERROROUT(str);
}
*/
					szSrc = (LPTSTR) GlobalAlloc(GPTR, (cr.cpMax - cr.cpMin + 1) * sizeof(TCHAR));
					SendMessage(client, EM_GETSELTEXT, 0, (LPARAM)szSrc);

//DBGOUT(szSrc, "original string");
					RichModeToDos(&szSrc);

//DBGOUT(szSrc, "modified string");

					hMem = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, sizeof(TCHAR) * (lstrlen(szSrc) + 2));
					strTmp = GlobalLock(hMem);
					if (strTmp) {
						lstrcpy(strTmp, szSrc);
					}
					else {
						ERROROUT(GetString(IDS_GLOBALLOCK_ERROR));
						break;
					}

//DBGOUT(strTmp, "adding to clipboard");

/*
{
	TCHAR str[100];
	wsprintf(str, "hMem = %d", hMem);
	ERROROUT(str);
}
*/
					SetLastError(NO_ERROR);

					if (!GlobalUnlock(hMem) && (dwLastError = GetLastError()) != NO_ERROR) {
						ERROROUT(GetString(IDS_CLIPBOARD_UNLOCK_ERROR));
						SetLastError(dwLastError);
						ReportLastError();
						break;
					}

					if (OpenClipboard(NULL)) {
						EmptyClipboard();
						SetClipboardData(CF_TEXT, hMem);
						CloseClipboard();
					}
					else {
						ERROROUT(GetString(IDS_CLIPBOARD_OPEN_ERROR));
					}

					GlobalFree((HGLOBAL)szSrc);
/*
{
	HGLOBAL hMem;
	LPTSTR szTmp;
	OpenClipboard(NULL);
	hMem = GetClipboardData(CF_TEXT);
	if (hMem) {
		szTmp = GlobalLock(hMem);
		DBGOUT(szTmp, "clipboard contents");
		GlobalUnlock(hMem);
	}
	CloseClipboard();
}
*/
					if (LOWORD(wParam) == ID_MYEDIT_CUT) {
						SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)NULL);
						InvalidateRect(client, NULL, TRUE);
					}
#endif
				}
				UpdateStatus();
				break;
#else
			case ID_MYEDIT_CUT:
				SendMessage(client, WM_CUT, 0, 0);
				UpdateStatus();
				break;
			case ID_MYEDIT_COPY:
				SendMessage(client, WM_COPY, 0, 0);
				UpdateStatus();
				break;
#endif
			case ID_MYEDIT_PASTE: {
#ifdef USE_RICH_EDIT
				HGLOBAL hMem;
				LPTSTR szTmp;
				OpenClipboard(NULL);
				hMem = GetClipboardData(CF_TEXT);
				if (hMem) {
					szTmp = GlobalLock(hMem);
					SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)szTmp);
					GlobalUnlock(hMem);
				}
				CloseClipboard();
				InvalidateRect(client, NULL, TRUE);
#else
				SendMessage(client, WM_PASTE, 0, 0);
#endif
				UpdateStatus();
				break;
			}
			case ID_HOME:
				{
					LONG lStartLine, lStartLineIndex, lLineLen, i;
					CHARRANGE cr;
					TCHAR* szTemp;

					if (options.bNoSmartHome) {
						SendMessage(client, WM_KEYDOWN, (WPARAM)VK_HOME, 0);
						SendMessage(client, WM_KEYUP, (WPARAM)VK_HOME, 0);
						break;
					}

#ifdef USE_RICH_EDIT
					SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
					lStartLine = SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMin);
#else
					SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
					lStartLine = SendMessage(client, EM_LINEFROMCHAR, (WPARAM)cr.cpMin, 0);
#endif
					lStartLineIndex = SendMessage(client, EM_LINEINDEX, (WPARAM)lStartLine, 0);
					lLineLen = SendMessage(client, EM_LINELENGTH, (WPARAM)lStartLineIndex, 0);

					szTemp = (LPTSTR) GlobalAlloc(GPTR, (lLineLen+2) * sizeof(TCHAR));
					*((LPWORD)szTemp) = (USHORT)(lLineLen + 1);
					SendMessage(client, EM_GETLINE, (WPARAM)lStartLine, (LPARAM)(LPCTSTR)szTemp);
					szTemp[lLineLen] = '\0';

					for (i = 0; i < lLineLen; ++i)
						if (szTemp[i] != '\t' && szTemp[i] != ' ')
							break;

					if (cr.cpMin - lStartLineIndex == i)
						cr.cpMin = cr.cpMax = lStartLineIndex;
					else
						cr.cpMin = cr.cpMax = lStartLineIndex + i;

#ifdef USE_RICH_EDIT
					SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
					SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
					GlobalFree((HGLOBAL)szTemp);
					SendMessage(client, EM_SCROLLCARET, 0, 0);
				}
				break;
			case ID_MYEDIT_SELECTALL: {
				CHARRANGE cr;
				cr.cpMin = 0;
				cr.cpMax = -1;

#ifdef USE_RICH_EDIT
				SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
				SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
				UpdateStatus();
				break;
			}
#ifdef USE_RICH_EDIT
			case ID_SHOWHYPERLINKS:
				{
					CHARRANGE cr;
					HCURSOR hcur;

					if (SendMessage(client, EM_CANUNDO, 0, 0)) {
						if (!options.bSuppressUndoBufferPrompt && MessageBox(hwnd, GetString(IDS_UNDO_HYPERLINKS_WARNING), STR_METAPAD, MB_ICONEXCLAMATION | MB_OKCANCEL) == IDCANCEL) {
							break;
						}
					}
					hcur = SetCursor(LoadCursor(NULL, IDC_WAIT));
					bHyperlinks = !GetCheckedState(GetMenu(hwndMain), ID_SHOWHYPERLINKS, TRUE);
					SendMessage(client, EM_AUTOURLDETECT, (WPARAM)bHyperlinks, 0);

					SendMessage(client, WM_SETREDRAW, (WPARAM)FALSE, 0);
					SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
					UpdateWindowText();
					ApplyHyperlinkColour();
					SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
					SendMessage(client, WM_SETREDRAW, (WPARAM)TRUE, 0);
					InvalidateRect(client, NULL, FALSE);
					SetCursor(hcur);
				}
				break;
#endif
			case ID_SMARTSELECT:
				bSmartSelect = !GetCheckedState(GetMenu(hwndMain), ID_SMARTSELECT, TRUE);
				break;
			case ID_ALWAYSONTOP:
				bAlwaysOnTop = !GetCheckedState(GetMenu(hwndMain), ID_ALWAYSONTOP, TRUE);
				SetWindowPos(hwnd, (bAlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
				UpdateStatus();
				break;
			case ID_TRANSPARENT: {
				if (SetLWA) {
					bTransparent = !GetCheckedState(GetMenu(hwndMain), ID_TRANSPARENT, TRUE);
					if (bTransparent) {
						SetWindowLong(hwnd, GWL_EXSTYLE, GetWindowLong(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED);
						SetLWA(hwnd, 0, (BYTE)((255 * (100 - options.nTransparentPct)) / 100), LWA_ALPHA);
					}
					else {
						SetWindowLong(hwnd, GWL_EXSTYLE, GetWindowLong(hwnd, GWL_EXSTYLE) & ~WS_EX_LAYERED);
						RedrawWindow(hwnd, NULL, NULL, RDW_UPDATENOW | RDW_ALLCHILDREN | RDW_ERASE | RDW_INVALIDATE | RDW_FRAME);
					}
				}
				break;
			}
			case ID_SHOWTOOLBAR: {
				RECT rect;

				if (!IsWindow(toolbar))
					CreateToolbar();

				bShowToolbar = !GetCheckedState(GetMenu(hwndMain), ID_SHOWTOOLBAR, TRUE);
				if (bShowToolbar) {
					UpdateStatus();
					ShowWindow(toolbar, SW_SHOW);
				}
				else
					ShowWindow(toolbar, SW_HIDE);

				SendMessage(toolbar, WM_SIZE, 0, 0);
				GetClientRect(hwndMain, &rect);
				SetWindowPos(client, 0, 0, bShowToolbar ? GetToolbarHeight() : rect.top - GetToolbarHeight(), rect.right - rect.left, rect.bottom - rect.top - GetStatusHeight() - GetToolbarHeight(), SWP_NOZORDER | SWP_SHOWWINDOW);
				break;
			}
			case ID_INSERT_FILE: {
				OPENFILENAME ofn;
				TCHAR szDefExt[] = _T("txt");
				TCHAR szFilename[MAXFN] = _T("");

				ofn.lStructSize = sizeof(OPENFILENAME);
				ofn.hwndOwner = client;
				ofn.lpstrFilter = szCustomFilter;
				ofn.lpstrCustomFilter = (LPTSTR)NULL;
				ofn.nMaxCustFilter = 0L;
				ofn.nFilterIndex = 1L;
				ofn.lpstrFile = szFilename;
				ofn.nMaxFile = sizeof(szFilename);
				ofn.lpstrFileTitle = (LPTSTR)NULL;
				ofn.nMaxFileTitle = 0L;
				ofn.lpstrInitialDir = szDir;
				ofn.lpstrTitle = (LPTSTR)NULL;
				ofn.Flags = OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
				ofn.nFileOffset = 0;
				ofn.nFileExtension = 0;
				ofn.lpstrDefExt = szDefExt;

				if (GetOpenFileName(&ofn)) {
					HANDLE hFile = NULL;
					ULONG lBufferLength;
					PBYTE pBuffer = NULL;
					DWORD dwActualBytesRead;
					HCURSOR hcur;
					INT nFileEncoding;

					hcur = SetCursor(LoadCursor(NULL, IDC_WAIT));

					hFile = (HANDLE)CreateFile(szFilename, GENERIC_READ, FILE_SHARE_WRITE | FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
					if (hFile == INVALID_HANDLE_VALUE) {
						ERROROUT(GetString(IDS_FILE_READ_ERROR));
						goto endinsertfile;
					}

					dwActualBytesRead = LoadFileIntoBuffer(hFile, &pBuffer, &lBufferLength, &nFileEncoding);
#ifndef BUILD_METAPAD_UNICODE
					if (memchr((const void*)pBuffer, '\0', lBufferLength) != NULL) {
						if (options.bNoWarningPrompt || MessageBox(hwnd, GetString(IDS_BINARY_FILE_WARNING), STR_METAPAD, MB_ICONQUESTION|MB_YESNO) == IDYES) {
							UINT i;
							for (i = 0; i < lBufferLength; i++) {
								if (pBuffer[i] == '\0')
									pBuffer[i] = ' ';
							}
						}
						else goto endinsertfile;
					}
#endif

					if (nFileEncoding != TYPE_UTF_16 && nFileEncoding != TYPE_UTF_16_BE) {
#ifdef USE_RICH_EDIT
						FixTextBuffer((LPTSTR)pBuffer);
#else
						FixTextBufferLE((LPTSTR*)&pBuffer);
#endif
					}
					SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)(LPTSTR)pBuffer);
#ifdef USE_RICH_EDIT
					InvalidateRect(client, NULL, TRUE);
#endif
endinsertfile:
					CloseHandle(hFile);
					if (pBuffer) GlobalFree((HGLOBAL) pBuffer);
					SetCursor(hcur);
				}
				break;
			}
			case ID_SHOWSTATUS: {
				RECT rect;

				if (!IsWindow(status))
					CreateStatusbar();

				bShowStatus = !GetCheckedState(GetMenu(hwndMain), ID_SHOWSTATUS, TRUE);
				if (bShowStatus) {
					UpdateStatus();
					ShowWindow(status, SW_SHOW);
				}
				else
					ShowWindow(status, SW_HIDE);

				GetClientRect(hwndMain, &rect);
				SetWindowPos(client, 0, 0, GetToolbarHeight(), rect.right - rect.left, rect.bottom - rect.top - GetStatusHeight() - GetToolbarHeight(), SWP_NOMOVE | SWP_NOZORDER | SWP_SHOWWINDOW);
				SendMessage(status, WM_SIZE, 0, 0);
				break;
			}
			case ID_READONLY:
				{
					TCHAR szTmp[MAXFN];
					int nRes;

					if (!options.bReadOnlyMenu) break;

					bReadOnly = !GetCheckedState(GetMenu(hwndMain), ID_READONLY, FALSE);
					if (bReadOnly)
						nRes = SetFileAttributes(szFile, GetFileAttributes(szFile) | FILE_ATTRIBUTE_READONLY);
					else
						nRes = SetFileAttributes(szFile, ((GetFileAttributes(szFile) & ~FILE_ATTRIBUTE_READONLY) == 0 ? FILE_ATTRIBUTE_NORMAL : GetFileAttributes(szFile) & ~FILE_ATTRIBUTE_READONLY));

					if (nRes == 0) {
						DWORD dwError = GetLastError();
						if (dwError == ERROR_ACCESS_DENIED) {
							ERROROUT(GetString(IDS_CHANGE_READONLY_ERROR));
						}
						else {
							ReportLastError();
						}
						bReadOnly = !bReadOnly;
						break;
					}

					GetWindowText(hwndMain, szTmp, GetWindowTextLength(hwndMain) + 1);

					if (bReadOnly) {
						lstrcat(szTmp, _T(" "));
						lstrcat(szTmp, GetString(IDS_READONLY_INDICATOR));
						SetWindowText(hwndMain, szTmp);
					}
					else
						//szTmp[GetWindowTextLength(hwndMain) - 12] = '\0';
						UpdateCaption();

					SwitchReadOnly(bReadOnly);

					UpdateStatus();
				}
				break;
			case ID_FONT_PRIMARY:
				bPrimaryFont = !GetCheckedState(GetMenu(hwndMain), ID_FONT_PRIMARY, TRUE);
				if (!SetClientFont(bPrimaryFont)) {
					GetCheckedState(GetMenu(hwndMain), ID_FONT_PRIMARY, TRUE);
					bPrimaryFont = !bPrimaryFont;
				}
#ifndef USE_RICH_EDIT
				UpdateStatus();
#endif
				break;
			case ID_VIEW_OPTIONS:
				{
					PROPSHEETHEADER psh;
					PROPSHEETPAGE pages[4];

					ZeroMemory(&pages[0], sizeof(pages[0]));
					pages[0].dwSize = sizeof(PROPSHEETPAGE);
					//pages[0].dwSize = PROPSHEETPAGE_V1_SIZE;

					pages[0].dwFlags = PSP_DEFAULT;
					pages[0].hInstance = hinstLang;
					pages[0].pszTemplate = MAKEINTRESOURCE(IDD_PROPPAGE_GENERAL);
					pages[0].pfnDlgProc = (DLGPROC)GeneralPageProc;

					ZeroMemory(&pages[1], sizeof(pages[1]));
					pages[1].dwSize = sizeof(PROPSHEETPAGE);
					//pages[1].dwSize = PROPSHEETPAGE_V1_SIZE;

					pages[1].hInstance = hinstLang;
					pages[1].dwFlags = PSP_DEFAULT;
					pages[1].pszTemplate = MAKEINTRESOURCE(IDD_PROPPAGE_VIEW);
					pages[1].pfnDlgProc = (DLGPROC)ViewPageProc;

					ZeroMemory(&pages[2], sizeof(pages[2]));
					pages[2].dwSize = sizeof(PROPSHEETPAGE);
					//pages[2].dwSize = PROPSHEETPAGE_V1_SIZE;

					pages[2].hInstance = hinstLang;
					pages[2].dwFlags = PSP_DEFAULT;
					pages[2].pszTemplate = MAKEINTRESOURCE(IDD_PROPPAGE_A2);
					pages[2].pfnDlgProc = (DLGPROC)Advanced2PageProc;

					ZeroMemory(&pages[3], sizeof(pages[3]));
					pages[3].dwSize = sizeof(PROPSHEETPAGE);
					//pages[3].dwSize = PROPSHEETPAGE_V1_SIZE;

					pages[3].hInstance = hinstLang;
					pages[3].dwFlags = PSP_DEFAULT;
#ifdef USE_RICH_EDIT
					pages[3].pszTemplate = MAKEINTRESOURCE(IDD_PROPPAGE_A1);
#else
					pages[3].pszTemplate = MAKEINTRESOURCE(IDD_PROPPAGE_A1_LE);
#endif
					pages[3].pfnDlgProc = (DLGPROC)AdvancedPageProc;

					ZeroMemory(&psh, sizeof(psh));
					psh.dwSize = sizeof(PROPSHEETHEADER);

					//psh.dwSize = PROPSHEETHEADER_V1_SIZE;

					psh.dwFlags = PSH_USECALLBACK | PSH_NOAPPLYNOW | PSH_PROPSHEETPAGE;
					psh.hwndParent = hwndMain;
					psh.nPages = 4;
					psh.pszCaption = GetString(IDS_SETTINGS_TITLE);
					psh.ppsp = (LPCPROPSHEETPAGE) pages;
					psh.pfnCallback = SheetInitProc;

					{
						int retval;
/*
						BOOL bOldMRU = options.bRecentOnOwn;
						int nOldFontOption, nOldTabs = options.nTabStops;
						LOGFONT oldFont;
						BOOL bOldReadOnlyMenu = options.bReadOnlyMenu;
						BOOL bOldFlatToolbar = options.bUnFlatToolbar;
						BOOL bOldSystemColours = options.bSystemColours;
						BOOL bOldSystemColours2 = options.bSystemColours2;
						BOOL bOldNoFaves = options.bNoFaves;
#ifdef USE_RICH_EDIT
						BOOL bOldHideScrollbars = options.bHideScrollbars;
#endif
						COLORREF oldBackColour = options.BackColour, oldFontColour = options.FontColour;
						COLORREF oldBackColour2 = options.BackColour2, oldFontColour2 = options.FontColour2;
						TCHAR szOldLangPlugin[MAXFN];

						lstrcpy(szOldLangPlugin, options.szLangPlugin);
*/
						option_struct oldOptions;
						memcpy(&oldOptions, &options, sizeof(option_struct));
						LoadOptions();
/*
						if (bPrimaryFont) {
							nOldFontOption = options.nPrimaryFont;
							oldFont = options.PrimaryFont;
						}
						else {
							nOldFontOption = options.nSecondaryFont;
							oldFont = options.SecondaryFont;
						}
*/
						retval = PropertySheet(&psh);
						if (retval) {
							SaveOptions();

							if (options.bLaunchClose && options.nLaunchSave == 2) {
								MessageBox(hwndMain, GetString(IDS_LAUNCH_WARNING), STR_METAPAD, MB_ICONEXCLAMATION);
							}

							if (options.bReadOnlyMenu != oldOptions.bReadOnlyMenu)
								FixReadOnlyMenu();

							if (options.bRecentOnOwn != oldOptions.bRecentOnOwn) {
								FixMRUMenus();
								PopulateMRUList();
							}

							if (oldOptions.bUnFlatToolbar != options.bUnFlatToolbar) {
								DestroyWindow(toolbar);
								CreateToolbar();
							}

							if ((memcmp((LPVOID)(LPVOID)(bPrimaryFont ? &oldOptions.PrimaryFont : &oldOptions.SecondaryFont), (LPVOID)(bPrimaryFont ? &options.PrimaryFont : &options.SecondaryFont), sizeof(LOGFONT)) != 0) ||
								(oldOptions.nTabStops != options.nTabStops) ||
								((bPrimaryFont && oldOptions.nPrimaryFont != options.nPrimaryFont) || (!bPrimaryFont && oldOptions.nSecondaryFont != options.nSecondaryFont)) ||
								(oldOptions.bSystemColours != options.bSystemColours) ||
								(oldOptions.bSystemColours2 != options.bSystemColours2) ||
								(memcmp((LPVOID)&oldOptions.BackColour, (LPVOID)&options.BackColour, sizeof(COLORREF)) != 0) ||
								(memcmp((LPVOID)&oldOptions.FontColour, (LPVOID)&options.FontColour, sizeof(COLORREF)) != 0) ||
								(memcmp((LPVOID)&oldOptions.BackColour2, (LPVOID)&options.BackColour2, sizeof(COLORREF)) != 0) ||
								(memcmp((LPVOID)&oldOptions.FontColour2, (LPVOID)&options.FontColour2, sizeof(COLORREF)) != 0))
								if (!SetClientFont(bPrimaryFont)) {
									options.nTabStops = oldOptions.nTabStops;
									if (bPrimaryFont) {
										options.nPrimaryFont = oldOptions.nPrimaryFont;
										memcpy((LPVOID)&options.PrimaryFont, (LPVOID)&oldOptions.PrimaryFont, sizeof(LOGFONT));
									}
									else {
										options.nSecondaryFont = oldOptions.nSecondaryFont;
										memcpy((LPVOID)&options.SecondaryFont, (LPVOID)&oldOptions.SecondaryFont, sizeof(LOGFONT));
									}
								}

							if (szFile[0] != '\0') {
								UpdateCaption();
							}

							SendMessage(client, EM_SETMARGINS, (WPARAM)EC_LEFTMARGIN, MAKELPARAM(options.nSelectionMarginWidth, 0));

							if (bTransparent) {
								SetLWA(hwnd, 0, (BYTE)((255 * (100 - options.nTransparentPct)) / 100), LWA_ALPHA);
							}
#ifdef USE_RICH_EDIT
							if (oldOptions.bHideScrollbars != options.bHideScrollbars) {
								ERROROUT(GetString(IDS_RESTART_HIDE_SB));
							}
#endif
							if (oldOptions.bNoFaves != options.bNoFaves) {
								ERROROUT(GetString(IDS_RESTART_FAVES));
							}

							if (lstrcmp(oldOptions.szLangPlugin, options.szLangPlugin) != 0) {
								ERROROUT(GetString(IDS_RESTART_LANG));
							}

							PopulateMRUList();
							UpdateStatus();
						}
						else if (retval < 0) {
							ReportLastError();
						}
					}
					break;
				}
			case ID_HELP_ABOUT:
				DialogBox(hinstThis, MAKEINTRESOURCE(IDD_ABOUT), hwndMain, (DLGPROC)AboutDialogProc);
				break;
			case ID_ABOUT_PLUGIN:
				if (hinstThis != hinstLang)
					DialogBox(hinstLang, MAKEINTRESOURCE(IDD_ABOUT_PLUGIN), hwndMain, (DLGPROC)AboutPluginDialogProc);
				break;
			case ID_MYFILE_OPEN: {
				OPENFILENAME ofn;
				TCHAR szDefExt[] = _T("txt");
				TCHAR szTmp[MAXFN] = _T("");

				SetCurrentDirectory(szDir);
				if (!SaveIfDirty())
					break;

				ofn.lStructSize = sizeof(OPENFILENAME);
				ofn.hwndOwner = client;
				ofn.lpstrFilter = szCustomFilter;
				ofn.lpstrCustomFilter = (LPTSTR)NULL;
				ofn.nMaxCustFilter = 0L;
				ofn.nFilterIndex = 1L;
				ofn.lpstrFile = szTmp;
				ofn.nMaxFile = sizeof(szTmp);
				ofn.lpstrFileTitle = (LPTSTR)NULL;
				ofn.nMaxFileTitle = 0L;
				ofn.lpstrInitialDir = szDir;
				ofn.lpstrTitle = (LPTSTR)NULL;
				ofn.Flags = OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
				ofn.nFileOffset = 0;
				ofn.nFileExtension = 0;
				ofn.lpstrDefExt = szDefExt;

				if (GetOpenFileName(&ofn)) {
					GetCurrentDirectory(MAXFN, szDir);
					bLoading = TRUE;
					bHideMessage = FALSE;
					lstrcpy(szStatusMessage, GetString(IDS_FILE_LOADING));
					UpdateStatus();
					lstrcpy(szFile, szTmp);
					LoadFile(szFile, FALSE, TRUE);
					if (bLoading) {
						/*
						bLoading = FALSE;
						ExpandFilename(szFile);
						wsprintf(szTmp, STR_CAPTION_FILE, szCaptionFile);
						SetWindowText(hwndMain, szTmp);
						bDirtyFile = FALSE;
						*/
						bLoading = FALSE;
						bDirtyFile = FALSE;
						UpdateCaption();
					}
					else {
						MakeNewFile();
					}
				}
				UpdateStatus();
				break;
			}
			case ID_MYFILE_NEW: {
				if (!SaveIfDirty())
					break;
				MakeNewFile();
				break;
			}
			case ID_EDIT_SELECTWORD: {
				CHARRANGE cr;

#ifdef USE_RICH_EDIT
				SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
				cr.cpMin = cr.cpMax;
				SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
				SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
				cr.cpMin = cr.cpMax;
				SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
				SelectWord(FALSE, bSmartSelect, TRUE);
				break;
			}
			case ID_GOTOLINE: {
				DialogBox(hinstLang, MAKEINTRESOURCE(IDD_GOTO), hwndMain, (DLGPROC)GotoDialogProc);
				break;
			}
			case ID_EDIT_WORDWRAP:
				{
					HCURSOR hcur = SetCursor(LoadCursor(NULL, IDC_WAIT));
#ifdef USE_RICH_EDIT
					bWordWrap = !GetCheckedState(GetMenu(hwndMain), ID_EDIT_WORDWRAP, TRUE);
					SendMessage(client, EM_SETTARGETDEVICE, (WPARAM)0, (LPARAM)(LONG) !bWordWrap);

					SendMessage(client, WM_HSCROLL, (WPARAM)SB_LEFT, 0);
					SendMessage(client, EM_SCROLLCARET, 0, 0);

					if (bWordWrap)
						SetWindowLong(client, GWL_STYLE, GetWindowLong(client, GWL_STYLE) & ~WS_HSCROLL);
					else if (!options.bHideScrollbars)
						SetWindowLong(client, GWL_STYLE, GetWindowLong(client, GWL_STYLE) | WS_HSCROLL);

					SetWindowPos(client, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
#else
					LONG lFileSize = GetWindowTextLength(client);
					LPTSTR szBuffer;
					RECT rect;
					CHARRANGE cr;

					szBuffer = (LPTSTR) GlobalAlloc(GPTR, (lFileSize+1) * sizeof(TCHAR));

					bWordWrap = !GetCheckedState(GetMenu(hwnd), ID_EDIT_WORDWRAP, TRUE);

					SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);

					GetWindowText(client, szBuffer, lFileSize+1);
					if (!DestroyWindow(client))
						ReportLastError();

					CreateClient(hwnd, _T(""), bWordWrap);

					SetWindowText(client, szBuffer);

					SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);

					GlobalFree((HGLOBAL)szBuffer);
					SetClientFont(bPrimaryFont);

					GetClientRect(hwnd, &rect);
					SetWindowPos(client, 0, 0, bShowToolbar ? GetToolbarHeight() : rect.top - GetToolbarHeight(), rect.right - rect.left, rect.bottom - rect.top - GetStatusHeight() - GetToolbarHeight(), SWP_NOZORDER | SWP_SHOWWINDOW);
					SetFocus(client);
					SendMessage(client, EM_SCROLLCARET, 0, 0);
#endif
					SetCursor(hcur);
					UpdateStatus();
					break;
				}
			case ID_FILE_LAUNCHVIEWER:
				LaunchInViewer(TRUE, FALSE);
				break;
			case ID_LAUNCH_SECONDARY_VIEWER:
				LaunchInViewer(TRUE, TRUE);
				break;
			case ID_MYFILE_SAVE:
				SaveCurrentFile();
				break;
			case ID_MYFILE_SAVEAS:
				SaveCurrentFileAs();
				break;
			/*
			case ID_RUN_HELP:
				{
					TCHAR* pch;
					TCHAR buf[200];

					GetModuleFileName(hinst, buf, MAXFN);

					pch = _tcsrchr(buf, _T('\\'));
					++pch;
					*pch = '\0';

					lstrcat(buf, "metapad.chm");

					ShellExecute(NULL, NULL, buf, NULL, szDir, SW_SHOWNORMAL);
				}
				break;
			*/
			case ID_STRIPCHAR:
			case ID_INDENT:
			case ID_UNINDENT: {
				LONG lStartLine, lEndLine, lStartLineIndex, lEndLineIndex, lMaxLine, lEndLineLen;
				BOOL bIndent = LOWORD(wParam) == ID_INDENT;
				LPTSTR szPrefix = (LPTSTR) GlobalAlloc(GPTR, (options.nTabStops+1) * sizeof(TCHAR));
				BOOL bEnd = FALSE;
				BOOL bStrip = LOWORD(wParam) == ID_STRIPCHAR;
				CHARRANGE cr;
				BOOL bRewrap = FALSE;

#ifdef USE_RICH_EDIT
				SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
				lStartLine = SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMin);
				lEndLine = SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMax);
#else
				SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
				lStartLine = SendMessage(client, EM_LINEFROMCHAR, (WPARAM)cr.cpMin, 0);
				lEndLine = SendMessage(client, EM_LINEFROMCHAR, (WPARAM)cr.cpMax, 0);
#endif

				if (bWordWrap && !bStrip && lStartLine != lEndLine) {
					SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(ID_EDIT_WORDWRAP, 0), 0);
#ifdef USE_RICH_EDIT
					SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
					lStartLine = SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMin);
					lEndLine = SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMax);
#else
					SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
					lStartLine = SendMessage(client, EM_LINEFROMCHAR, (WPARAM)cr.cpMin, 0);
					lEndLine = SendMessage(client, EM_LINEFROMCHAR, (WPARAM)cr.cpMax, 0);
#endif
					bRewrap = TRUE;
					//ERROROUT(_T("This function will not work with word wrap enabled."));
					//break;
				}

				lStartLineIndex = SendMessage(client, EM_LINEINDEX, (WPARAM)lStartLine, 0);
				lEndLineIndex = SendMessage(client, EM_LINEINDEX, (WPARAM)lEndLine, 0);
				lMaxLine = SendMessage(client, EM_GETLINECOUNT, 0, 0) - 1;

				if (options.bInsertSpaces) {
					memset(szPrefix, ' ', options.nTabStops);
					if (cr.cpMin == cr.cpMax) {
						szPrefix[options.nTabStops - (cr.cpMax - lEndLineIndex) % options.nTabStops] = '\0';
					}
					else
						szPrefix[options.nTabStops] = '\0';
				}
				else {
					lstrcpy(szPrefix, _T("\t"));
				}

				lEndLineLen = SendMessage(client, EM_LINELENGTH, (WPARAM)lEndLineIndex, 0);
				if ((lEndLine == lMaxLine) && (cr.cpMin != cr.cpMax) && (cr.cpMax != lEndLineIndex) &&
					((lEndLine != lStartLine) || (cr.cpMin == lEndLineIndex && (cr.cpMax - cr.cpMin - 1) == lEndLineLen))) {
					bEnd = TRUE;
				}
				if (lStartLine != lEndLine || bEnd || bStrip) {
					ULONG lFileSize = GetWindowTextLength(client);
					LPTSTR szBuffer;
					int i, j = 0, diff = 0;
					LPTSTR szTemp;
					LONG lLineLen, iIndex, lBefore;
					if (lEndLineIndex != cr.cpMax || (bStrip && cr.cpMin == cr.cpMax && lEndLineIndex == cr.cpMax)) {
						long lTmp = SendMessage(client, EM_LINEINDEX, (WPARAM)lEndLine+1, 0);
						lEndLineIndex = lTmp;
						++lEndLine;
					}
					szBuffer = (LPTSTR) GlobalAlloc(GPTR, (1 + lFileSize + (lMaxLine + 1) * options.nTabStops) * sizeof(TCHAR));
					szBuffer[0] = '\0';

					for (i = lStartLine; i < lEndLine; i++) {
						iIndex = SendMessage(client, EM_LINEINDEX, (WPARAM)i, 0);
						lLineLen = SendMessage(client, EM_LINELENGTH, (WPARAM)iIndex, 0);

						diff = 0;
						szTemp = (LPTSTR) GlobalAlloc(GPTR, (lLineLen+2) * sizeof(TCHAR));
						*((LPWORD)szTemp) = (USHORT)(lLineLen + 1); // + 1 to fix weird xp bug (skipping length 1 lines)!!
						SendMessage(client, EM_GETLINE, (WPARAM)i, (LPARAM)(LPCTSTR)szTemp);
						szTemp[lLineLen] = '\0';
						if (bIndent) {
							lstrcat(szBuffer, szPrefix);
							lstrcat(szBuffer, szTemp);
							diff = -(lstrlen(szPrefix));
						}
						else {
							if ((bStrip && lLineLen > 0) || szTemp[0] == '\t') {
								diff = 1;
							}
							else if (szTemp[0] == ' ') {
								diff = 1;
								while (szTemp[diff] == ' ' && diff < options.nTabStops)
									diff++;
							}
							lstrcpy(szBuffer+j, szTemp + diff);
						}
						if (bEnd && i == lEndLine - 1) {
							j += lLineLen - diff;
						}
						else {
							szBuffer[lLineLen+j-diff] = '\r';
							szBuffer[lLineLen+j+1-diff] = '\n';
							j += lLineLen + 2 - diff;
						}
						GlobalFree((HGLOBAL)szTemp);
					}

					lBefore = SendMessage(client, EM_GETLINECOUNT, 0, 0);
					cr.cpMin = lStartLineIndex;
					cr.cpMax = lEndLineIndex;
#ifdef USE_RICH_EDIT
					SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
					SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
					SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)szBuffer);
					if (SendMessage(client, EM_GETLINECOUNT, 0, 0) > lBefore) {
						SendMessage(client, EM_UNDO, 0, 0);
					}
					else {
						lEndLineIndex = SendMessage(client, EM_LINEINDEX, (WPARAM)lEndLine, 0);
						cr.cpMin = lStartLineIndex;
						cr.cpMax = lEndLineIndex;
#ifdef USE_RICH_EDIT
						SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
						SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
					}
					GlobalFree((HGLOBAL)szBuffer);
				}
				else {
					if (bIndent) {
						SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)szPrefix);
					}
				}
				GlobalFree((HGLOBAL)szPrefix);

				if (bRewrap) {
					SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(ID_EDIT_WORDWRAP, 0), 0);
				}

#ifdef USE_RICH_EDIT
				InvalidateRect(client, NULL, TRUE);
#endif
				UpdateStatus();
				break;
			}
#ifdef USE_RICH_EDIT
			case ID_INSERT_MODE:
				bInsertMode = !bInsertMode;
				SendMessage(client, WM_KEYDOWN, (WPARAM)VK_INSERT, (LPARAM)0x510001);
				SendMessage(client, WM_KEYUP, (WPARAM)VK_INSERT, (LPARAM)0xC0510001);
				UpdateStatus();
				break;
#endif
			case ID_DATE_TIME_LONG:
			case ID_DATE_TIME: {
				TCHAR szTime[100], szDate[100];
				if (bLoading) {
					szTime[0] = '\r';
					szTime[1] = '\n';
					szTime[2] = '\0';
				}
				else {
					szTime[0] = '\0';
				}
				if (!options.bDontInsertTime) {
					GetTimeFormat(LOCALE_USER_DEFAULT, TIME_NOSECONDS, NULL, NULL, (bLoading ? szTime + 2 : szTime), 100);
					lstrcat(szTime, _T(" "));
				}
				GetDateFormat(LOCALE_USER_DEFAULT, (LOWORD(wParam) == ID_DATE_TIME_LONG ? DATE_LONGDATE : 0), NULL, NULL, szDate, 100);
				lstrcat(szTime, szDate);
				if (bLoading) {
					lstrcat(szTime, _T("\r\n"));
				}
				SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)szTime);
#ifdef USE_RICH_EDIT
				InvalidateRect(client, NULL, TRUE);
#endif

				if (bLoading)
					bDirtyFile = FALSE;
				UpdateStatus();
				break;
			}
			case ID_PAGESETUP:
				{
					LPTSTR szLocale = _T("1");
					BOOL bMetric;
					PAGESETUPDLG psd;

					ZeroMemory(&psd, sizeof(PAGESETUPDLG));
					psd.lStructSize = sizeof(PAGESETUPDLG);
					psd.Flags |= /*PSD_INTHOUSANDTHSOFINCHES | */PSD_DISABLEORIENTATION | PSD_DISABLEPAPER | PSD_DISABLEPRINTER | PSD_ENABLEPAGESETUPTEMPLATE | PSD_MARGINS;
					psd.hwndOwner = hwndMain;
					psd.hInstance = hinstLang;
					psd.rtMargin = options.rMargins;
					psd.lpPageSetupTemplateName = MAKEINTRESOURCE(IDD_PAGE_SETUP);

					if (!GetLocaleInfo(LOCALE_USER_DEFAULT, LOCALE_IMEASURE, (LPTSTR)&szLocale, sizeof(szLocale))) {
						ReportLastError();
					}
					bMetric = (lstrcmp(szLocale, _T("0")) == 0);

					if (bMetric) {
						psd.rtMargin.bottom = (long)(psd.rtMargin.bottom * 2.54);
						psd.rtMargin.top = (long)(psd.rtMargin.top * 2.54);
						psd.rtMargin.left = (long)(psd.rtMargin.left * 2.54);
						psd.rtMargin.right = (long)(psd.rtMargin.right * 2.54);
					}

					if (PageSetupDlg(&psd)) {

						if (bMetric) {
							psd.rtMargin.bottom = (long)(psd.rtMargin.bottom * 0.3937);
							psd.rtMargin.top = (long)(psd.rtMargin.top * 0.3937);
							psd.rtMargin.left = (long)(psd.rtMargin.left * 0.3937);
							psd.rtMargin.right = (long)(psd.rtMargin.right * 0.3937);
						}

						options.rMargins = psd.rtMargin;
						SaveOptions();
					}
				}
				break;
			case ID_PRINT: {
				BOOL bFontChanged = FALSE;
				if (options.bPrintWithSecondaryFont && bPrimaryFont) {
					SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(ID_FONT_PRIMARY, 0), 0);
					bFontChanged = TRUE;
				}
				PrintContents();
				if (bFontChanged) {
					SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(ID_FONT_PRIMARY, 0), 0);
				}
				break;
			}
			case ID_HACKER:
			case ID_TABIFY:
			case ID_UNTABIFY:
			case ID_QUOTE:
			case ID_STRIP_CR:
			case ID_STRIP_CR_SPACE:
			case ID_STRIP_TRAILING_WS:
			case ID_MAKE_LOWER:
			case ID_MAKE_UPPER:
			case ID_MAKE_INVERSE:
			case ID_MAKE_SENTENCE:
			case ID_MAKE_TITLE:
			case ID_MAKE_OEM:
			case ID_MAKE_ANSI: {
				CHARRANGE cr;
				LPTSTR szSrc;
				LPTSTR szDest;
				LONG nSize;
				HCURSOR hcur = SetCursor(LoadCursor(NULL, IDC_WAIT));

#ifdef USE_RICH_EDIT
				SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
#else
				SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
#endif
				if (cr.cpMin == cr.cpMax) {
					ERROROUT(GetString(IDS_NO_SELECTED_TEXT));
					break;
				}
				nSize = cr.cpMax - cr.cpMin + 1;

				szSrc = (LPTSTR) GlobalAlloc(GPTR, nSize * sizeof(TCHAR));
				szDest = (LPTSTR) GlobalAlloc(GPTR, nSize * sizeof(TCHAR));

#ifdef USE_RICH_EDIT
				SendMessage(client, EM_GETSELTEXT, 0, (LPARAM)szSrc);
#else
				GetClientRange(cr.cpMin, cr.cpMax, szSrc);
#endif
				switch (LOWORD(wParam)) {
				case ID_UNTABIFY:
				case ID_TABIFY:
					{
						CHARRANGE cr2 = cr;
						TCHAR szFnd[101], szRepl[101];

						if (LOWORD(wParam) == ID_UNTABIFY) {
							lstrcpy(szFnd, _T("\t"));
							memset(szRepl, ' ', options.nTabStops);
							szRepl[options.nTabStops] = '\0';
						}
						else {
							lstrcpy(szRepl, _T("\t"));
							memset(szFnd, ' ', options.nTabStops);
							szFnd[options.nTabStops] = '\0';
						}

						nReplaceMax = cr.cpMax;
						cr2.cpMax = cr2.cpMin;

#ifdef USE_RICH_EDIT
						SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr2);
#else
						SendMessage(client, EM_SETSEL, (WPARAM)cr2.cpMin, (LPARAM)cr2.cpMax);
#endif
						SendMessage(client, WM_SETREDRAW, (WPARAM)FALSE, 0);
						bReplacingAll = TRUE;
						while (SearchFile(szFnd, FALSE, TRUE, TRUE, FALSE)) {
							SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)szRepl);
							nReplaceMax -= lstrlen(szFnd) - lstrlen(szRepl);
						}
						bReplacingAll = FALSE;
						cr.cpMax = nReplaceMax;
						nReplaceMax = -1;
						SendMessage(client, WM_SETREDRAW, (WPARAM)TRUE, 0);
						InvalidateRect(hwnd, NULL, TRUE);
					}
					break;
				case ID_QUOTE:
					{
						LONG i, j, nLines = 1;
						INT nQuoteLen = lstrlen(options.szQuote);

						for (i = 0; i < nSize-1; ++i) {
#ifdef USE_RICH_EDIT
							if (szSrc[i] == '\r') ++nLines;
#else
							if (szSrc[i] == '\n') ++nLines;
#endif
						}

						GlobalFree((HGLOBAL)szDest);
						szDest = (LPTSTR) GlobalAlloc(GPTR, nSize * sizeof(TCHAR) + nLines * nQuoteLen);

						lstrcpy(szDest, options.szQuote);
						for (i = 0, j = nQuoteLen; i < nSize-1; ++i) {
							szDest[j++] = szSrc[i];
#ifdef USE_RICH_EDIT
							if (szSrc[i] == '\r') {
#else
							if (szSrc[i] == '\n') {
#endif
								if (i == nSize - 2) {
									--nLines;
									break;
								}
								lstrcat(szDest, options.szQuote);
								j += nQuoteLen;
							}
						}

						cr.cpMax += nLines * nQuoteLen;
					}
					break;
				case ID_STRIP_CR_SPACE:
				case ID_STRIP_CR:
					{
						LONG i, j;
						for (i = 0, j = 0; i < nSize; ++i) {
#ifdef USE_RICH_EDIT
							if (szSrc[i] != '\r') {
								szDest[j++] = szSrc[i];
							}
							else if (szSrc[i+1] == '\r') {
								szDest[j++] = szSrc[i++];
								szDest[j++] = szSrc[i];
							}
							else if (LOWORD(wParam) == ID_STRIP_CR_SPACE){
								szDest[j++] = ' ';
							}
#else
							if (szSrc[i] != '\n' && szSrc[i] != '\r') {
								szDest[j++] = szSrc[i];
							}
							else if (szSrc[i] == '\r' && szSrc[i+1] == '\n' && szSrc[i+2] == '\r' && szSrc[i+3] == '\n') {
								szDest[j++] = szSrc[i++];
								szDest[j++] = szSrc[i++];
								szDest[j++] = szSrc[i++];
								szDest[j++] = szSrc[i];
							}
							else if (LOWORD(wParam) == ID_STRIP_CR_SPACE && szSrc[i] == '\n') {
								szDest[j++] = ' ';
							}
#endif
						}
						cr.cpMax -= i - j;
					}
					break;
				case ID_STRIP_TRAILING_WS:
					{
						INT i, j;
						BOOL bStrip = TRUE;

						szDest[lstrlen(szSrc)] = '\0';
						for (i = lstrlen(szSrc)-1, j = i; i >= 0; --i) {

							if (bStrip) {
								if (szSrc[i] == '\t' || szSrc[i] == ' ') {
									continue;
								}
								else if (szSrc[i] != '\r' && szSrc[i] != '\n') {
									bStrip = FALSE;
								}
							}
							else {
								if (szSrc[i] == '\r') {
									bStrip = TRUE;
								}
							}
							szDest[j--] = szSrc[i];
						}
						cr.cpMax -= j + 1;
						lstrcpy(szDest, szDest + j + 1);
					}
					break;
				case ID_HACKER:
					{
						LONG i;
						lstrcpy(szDest, szSrc);

						for (i = 0; i < nSize; i++) {
							if (_istascii(szDest[i])) {
								switch ((TCHAR)(ULONG_PTR)CharLower((LPTSTR)(ULONG_PTR)(unsigned char)szDest[i])) {
								case 'a':
									szDest[i] = '4';
									break;
								case 't':
									szDest[i] = '7';
									break;
								case 'e':
									szDest[i] = '3';
									break;
								case 'l':
									szDest[i] = '1';
									break;
								case 's':
									szDest[i] = '5';
									break;
								case 'g':
									szDest[i] = '6';
									break;
								case 'o':
									szDest[i] = '0';
									break;
								}
							}
						}
					}
					break;
				case ID_MAKE_LOWER:
					lstrcpy(szDest, szSrc);
					CharLowerBuff(szDest, nSize);
					break;
				case ID_MAKE_UPPER:
					lstrcpy(szDest, szSrc);
					CharUpperBuff(szDest, nSize);
					break;
				case ID_MAKE_INVERSE:
					{
						LONG i;

						lstrcpy(szDest, szSrc);
						for (i = 0; i < nSize; i++) {
							if (IsCharAlpha(szDest[i])) {
								if (IsCharUpper(szDest[i])) {
									CharLowerBuff(szDest + i, 1);
									//szDest[i] = (TCHAR)_tolower(szDest[i]);
								}
								else if (IsCharLower(szDest[i])) {
									CharUpperBuff(szDest + i, 1);
									//szDest[i] = (TCHAR)_toupper(szDest[i]);
								}
							}
						}
					}
					break;
				case ID_MAKE_TITLE:
				case ID_MAKE_SENTENCE:
					{
						LONG i;
						BOOL bNextUpper = TRUE;

						lstrcpy(szDest, szSrc);
						for (i = 0; i < nSize; i++) {
							if (IsCharAlpha(szDest[i])) {
								if (bNextUpper) {
									bNextUpper = FALSE;
									if (IsCharLower(szDest[i])) {
										CharUpperBuff(szDest + i, 1);
										//szDest[i] = (TCHAR)_toupper(szDest[i]);
									}
								}
								else {
									if (IsCharUpper(szDest[i])) {
										CharLowerBuff(szDest + i, 1);
										//szDest[i] = (TCHAR)_tolower(szDest[i]);
									}
								}
							}
							else {
								if (LOWORD(wParam) == ID_MAKE_TITLE && szDest[i] != '\'') {
									bNextUpper = TRUE;
								}
								else if (szDest[i] == '.'
									|| szDest[i] == '?'
									|| szDest[i] == '!'
									|| szDest[i] == '\r') {
									bNextUpper = TRUE;
								}

							}
						}
					}
					break;
				case ID_MAKE_OEM:
#ifdef BUILD_METAPAD_UNICODE
					ERROROUT(_T("Not supported in UNICODE version."));
#else
					CharToOemBuff(szSrc, szDest, nSize);
#endif
					break;
				case ID_MAKE_ANSI:
#ifdef BUILD_METAPAD_UNICODE
					ERROROUT(_T("Not supported in UNICODE version."));
#else
					OemToCharBuff(szSrc, szDest, nSize);
#endif
					break;
				}

				if (LOWORD(wParam) != ID_UNTABIFY && LOWORD(wParam) != ID_TABIFY) {
					if (lstrcmp(szSrc, szDest) != 0) {
						SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)szDest);
					}
				}
#ifdef USE_RICH_EDIT
				SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
				InvalidateRect(client, NULL, TRUE);
#else
				SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
				GlobalFree((HGLOBAL)szDest);
				GlobalFree((HGLOBAL)szSrc);
				SetCursor(hcur);
				break;
			}
			case ID_NEW_INSTANCE:
				{
					TCHAR szBuffer[MAXFN];
					GetModuleFileName(hinstThis, szBuffer, MAXFN);
					//ShellExecute(NULL, NULL, szBuffer, NULL, szDir, SW_SHOWNORMAL);
					ExecuteProgram(szBuffer, _T(""));
				}
				break;
			case ID_LAUNCH_ASSOCIATED_VIEWER:
				LaunchInViewer(FALSE, FALSE);
				break;
			case ID_UTF_8_FILE:
			case ID_UNICODE_FILE:
			case ID_UNICODE_BE_FILE:
			case ID_DOS_FILE:
			case ID_UNIX_FILE: {
				HMENU hmenu = GetSubMenu(GetSubMenu(GetMenu(hwndMain), 0), FILEFORMATPOS);

				bBinaryFile = FALSE;
				if (!bLoading) {
					if (LOWORD(wParam) == ID_UTF_8_FILE && nEncodingType == TYPE_UTF_8)
						break;
					else if (LOWORD(wParam) == ID_UNICODE_FILE && nEncodingType == TYPE_UTF_16)
						break;
					else if (LOWORD(wParam) == ID_UNICODE_BE_FILE && nEncodingType == TYPE_UTF_16_BE)
						break;
					else if (LOWORD(wParam) == ID_UNIX_FILE && bUnix && nEncodingType == TYPE_UNKNOWN)
						break;
					else if (LOWORD(wParam) == ID_DOS_FILE && !bUnix && nEncodingType == TYPE_UNKNOWN)
						break;
				}

				bUnix = LOWORD(wParam) == ID_UNIX_FILE;

				if (LOWORD(wParam) == ID_UTF_8_FILE)
					nEncodingType = TYPE_UTF_8;
				else if (LOWORD(wParam) == ID_UNICODE_FILE)
					nEncodingType = TYPE_UTF_16;
				else if (LOWORD(wParam) == ID_UNICODE_BE_FILE)
					nEncodingType = TYPE_UTF_16_BE;
				else
					nEncodingType = TYPE_UNKNOWN;

				CheckMenuRadioItem(hmenu, ID_DOS_FILE, ID_UTF_8_FILE, LOWORD(wParam), MF_BYCOMMAND);

				if (!bDirtyFile && !bLoading) {
					TCHAR szTmp[MAXFN];
					szTmp[0] = ' ';
					szTmp[1] = '*';
					szTmp[2] = ' ';
					GetWindowText(hwndMain, szTmp + 3, GetWindowTextLength(hwndMain) + 1);
					SetWindowText(hwndMain, szTmp);
					bDirtyFile = TRUE;
				}
				if (!bLoading) {
					bHideMessage = TRUE;
					UpdateStatus();
				}
				break;
			}
			case ID_RELOAD_CURRENT: {
				if (szFile[0] != '\0') {
					CHARRANGE cr;

					if (!SaveIfDirty())
						break;

					bHideMessage = FALSE;
					lstrcpy(szStatusMessage, GetString(IDS_FILE_LOADING));
					UpdateStatus();

					bLoading = TRUE;

#ifdef USE_RICH_EDIT
					SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
					LoadFile(szFile, FALSE, FALSE);
					SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
					SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
					LoadFile(szFile, FALSE, FALSE);
					SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
					SendMessage(client, EM_SCROLLCARET, 0, 0);
#endif

					UpdateStatus();
					if (bLoading) {
						/*
						TCHAR szBuffer[MAXFN];
						wsprintf(szBuffer, STR_CAPTION_FILE, szCaptionFile);
						SetWindowText(hwndMain, szBuffer);
						bLoading = FALSE;
						bDirtyFile = FALSE;
						*/
						bLoading = FALSE;
						bDirtyFile = FALSE;
						UpdateCaption();
					}
				}
				break;
			}
#ifdef USE_RICH_EDIT
			case ID_SHOWFILESIZE:
				{
					HCURSOR hcur = SetCursor(LoadCursor(NULL, IDC_WAIT));

					bHideMessage = FALSE;
					wsprintf(szStatusMessage, GetString(IDS_BYTE_LENGTH), CalculateFileSize());
					UpdateStatus();
					if (!bShowStatus)
						SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(ID_SHOWSTATUS, 0), 0);
					SetCursor(hcur);
				}
				break;
#endif
			case ID_MRU_1:
			case ID_MRU_2:
			case ID_MRU_3:
			case ID_MRU_4:
			case ID_MRU_5:
			case ID_MRU_6:
			case ID_MRU_7:
			case ID_MRU_8:
			case ID_MRU_9:
			case ID_MRU_10:
			case ID_MRU_11:
			case ID_MRU_12:
			case ID_MRU_13:
			case ID_MRU_14:
			case ID_MRU_15:
			case ID_MRU_16:
				LoadFileFromMenu(LOWORD(wParam), TRUE);
				break;
			case ID_SET_MACRO_1:
			case ID_SET_MACRO_2:
			case ID_SET_MACRO_3:
			case ID_SET_MACRO_4:
			case ID_SET_MACRO_5:
			case ID_SET_MACRO_6:
			case ID_SET_MACRO_7:
			case ID_SET_MACRO_8:
			case ID_SET_MACRO_9:
			case ID_SET_MACRO_10: {
				CHARRANGE cr;
				int macroIndex = LOWORD(wParam) - ID_SET_MACRO_1;

#ifdef USE_RICH_EDIT
				SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
#else
				SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
#endif
				if (cr.cpMax - cr.cpMin > MAXMACRO - 1) {
					ERROROUT(GetString(IDS_MACRO_LENGTH_ERROR));
					break;
				}
#ifdef USE_RICH_EDIT
				SendMessage(client, EM_GETSELTEXT, 0, (LPARAM)options.MacroArray[macroIndex]);
#else
				GetClientRange(cr.cpMin, cr.cpMax, options.MacroArray[macroIndex]);
#endif

				if (!EncodeWithEscapeSeqs(options.MacroArray[macroIndex])) {
					ERROROUT(GetString(IDS_MACRO_LENGTH_ERROR));
					break;
				}
				else {
					HKEY key;

					if (!g_bIniMode) {
						RegCreateKeyEx(HKEY_CURRENT_USER, STR_REGKEY, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, NULL);
						RegSetValueEx(key, _T("MacroArray"), 0, REG_BINARY, (LPBYTE)&options.MacroArray, sizeof(options.MacroArray));
						RegCloseKey(key);
					}
					else {
						TCHAR entry[14];
						wsprintf(entry, _T("szMacroArray%d"), macroIndex);
						if (!SaveOption(NULL, entry, REG_SZ, (LPBYTE)&options.MacroArray[macroIndex], MAXMACRO)) {
							ReportLastError();
						}
					}
				}

				break;
			}
			case ID_MACRO_1:
			case ID_MACRO_2:
			case ID_MACRO_3:
			case ID_MACRO_4:
			case ID_MACRO_5:
			case ID_MACRO_6:
			case ID_MACRO_7:
			case ID_MACRO_8:
			case ID_MACRO_9:
			case ID_MACRO_10: {
				TCHAR szMacro[MAXMACRO];
				lstrcpy(szMacro, options.MacroArray[LOWORD(wParam) - ID_MACRO_1]);
				ParseForEscapeSeqs(szMacro);
				SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)szMacro);
#ifdef USE_RICH_EDIT
				InvalidateRect(client, NULL, TRUE);
#endif
				break;
			}
			case ID_COMMIT_WORDWRAP:
				if (bWordWrap) {
					LONG lFileSize;
					LONG lLineLen, lMaxLine;
					LPTSTR szBuffer;
					LONG i, iIndex;
					LPTSTR szTemp;
					CHARRANGE cr;
					HCURSOR hcur = SetCursor(LoadCursor(NULL, IDC_WAIT));

					lFileSize = GetWindowTextLength(client);
					lMaxLine = SendMessage(client, EM_GETLINECOUNT, 0, 0);
					szBuffer = (LPTSTR) GlobalAlloc(GPTR, (lFileSize + lMaxLine + 1) * sizeof(TCHAR));

					for (i = 0; i < lMaxLine; i++) {
						iIndex = SendMessage(client, EM_LINEINDEX, (WPARAM)i, 0);
						lLineLen = SendMessage(client, EM_LINELENGTH, (WPARAM)iIndex, 0);

						szTemp = (LPTSTR) GlobalAlloc(GPTR, (lLineLen+3) * sizeof(TCHAR));
						*((LPWORD)szTemp) = (USHORT)(lLineLen + 1);
						SendMessage(client, EM_GETLINE, (WPARAM)i, (LPARAM)(LPCTSTR)szTemp);
						szTemp[lLineLen] = '\0';
						lstrcat(szBuffer, szTemp);
						if (i < lMaxLine - 1) {
#ifdef USE_RICH_EDIT
							lstrcat(szBuffer, _T("\r"));
#else
							lstrcat(szBuffer, _T("\r\n"));
#endif
						}
						GlobalFree((HGLOBAL)szTemp);
					}

					cr.cpMin = 0;
					cr.cpMax = -1;
					SendMessage(client, WM_SETREDRAW, (WPARAM)FALSE, 0);

#ifdef USE_RICH_EDIT
					SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
					SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
					SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)szBuffer);
					cr.cpMax = 0;
#ifdef USE_RICH_EDIT
					SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
					SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
					SendMessage(client, WM_SETREDRAW, (WPARAM)TRUE, 0);
					GlobalFree((HGLOBAL)szBuffer);
					InvalidateRect(client, NULL, TRUE);
					SetCursor(hcur);
				}
				break;
			case ID_SHIFT_ENTER:
			case ID_CONTROL_SHIFT_ENTER:
#ifdef USE_RICH_EDIT
			{
				BYTE keys[256];
				GetKeyboardState(keys);
				keys[VK_SHIFT] &= 0x7F;
				SetKeyboardState(keys);
				SendMessage(client, WM_KEYDOWN, (WPARAM)VK_RETURN, 0);
				keys[VK_SHIFT] |= 0x80;
				SetKeyboardState(keys);
			}
#else
				SendMessage(client, WM_CHAR, (WPARAM)'\r', 0);
#endif
				break;
			case ID_CONTEXTMENU:
				SendMessage(client, WM_RBUTTONUP, 0, 0);
				break;
			case ID_SCROLLUP:
				PostMessage(client, WM_VSCROLL, (WPARAM)SB_LINEUP, 0);
				break;
			case ID_SCROLLDOWN:
				PostMessage(client, WM_VSCROLL, (WPARAM)SB_LINEDOWN, 0);
				break;
			case ID_SCROLLLEFT:
				PostMessage(client, WM_HSCROLL, (WPARAM)SB_PAGELEFT, 0);
//				SendMessage(client, WM_SYSKEYUP, (WPARAM)VK_MENU, (LPARAM)0);
				break;
			case ID_SCROLLRIGHT:
				PostMessage(client, WM_HSCROLL, (WPARAM)SB_PAGERIGHT, 0);
//				SendMessage(client, WM_CHAR, (WPARAM)VK_MENU, (LPARAM)0);
				break;
			case ID_FAV_ADD:
				DialogBox(hinstLang, MAKEINTRESOURCE(IDD_FAV_NAME), hwndMain, (DLGPROC)AddFavDialogProc);
				break;
			case ID_FAV_EDIT: {
				TCHAR szBuffer[MAXFN];
				GetModuleFileName(hinstThis, szBuffer, MAXFN);
				//ShellExecute(NULL, NULL, szBuffer, szFav, szDir, SW_SHOWNORMAL);
				ExecuteProgram(szBuffer, szFav);
				break;
			}
			case ID_FAV_RELOAD:
				PopulateFavourites();
				break;
		}
		break;
	default:
		if (Msg == uFindReplaceMsg) {
			LPFINDREPLACE lpfr = (LPFINDREPLACE)lParam;
			TCHAR szBuffer[MAXFIND];
			int i, nIdx;
			BOOL bFinding = FALSE;
#ifdef USE_RICH_EDIT
			BOOL bFixCRProblem = FALSE;
			TCHAR szFindHold[MAXFIND];
			TCHAR szReplaceHold[MAXFIND];
#endif

			if (lpfr->Flags & FR_DIALOGTERM) {
				for (i = 0; i < NUMFINDS; i++) {
					SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_GETLBTEXT, i, (WPARAM)FindArray[i]);
					if (lpfr->lpstrReplaceWith != NULL)
						SendDlgItemMessage(hdlgFind, ID_DROP_REPLACE, CB_GETLBTEXT, i, (WPARAM)ReplaceArray[i]);
				}
				hdlgFind = NULL;
				return FALSE;
			}

			bFinding = (lstrcmp(lpfr->lpstrFindWhat, _T("dummy_find")) == 0);

			SendDlgItemMessage(hdlgFind, ID_DROP_FIND, WM_GETTEXT, MAXFIND, (WPARAM)szBuffer);
			lstrcpy(lpfr->lpstrFindWhat, szBuffer);

			nIdx = SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_FINDSTRINGEXACT, 0, (WPARAM)szBuffer);
			if (nIdx == CB_ERR) {
				if (SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_GETCOUNT, 0, 0) >= NUMFINDS) {
					SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_DELETESTRING, (LPARAM)NUMFINDS-1, 0);
				}
			}
			else {
				SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_DELETESTRING, (LPARAM)nIdx, 0);
			}
			SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_INSERTSTRING, 0, (WPARAM)szBuffer);
			SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_SETCURSEL, (LPARAM)0, 0);

			if (lpfr->lpstrReplaceWith != NULL) {
				nIdx = SendDlgItemMessage(hdlgFind, ID_DROP_REPLACE, CB_FINDSTRINGEXACT, 0, (WPARAM)lpfr->lpstrReplaceWith);
				if (nIdx == CB_ERR) {
					if (SendDlgItemMessage(hdlgFind, ID_DROP_REPLACE, CB_GETCOUNT, 0, 0) >= NUMFINDS) {
						SendDlgItemMessage(hdlgFind, ID_DROP_REPLACE, CB_DELETESTRING, (LPARAM)NUMFINDS-1, 0);
					}
				}
				else {
					SendDlgItemMessage(hdlgFind, ID_DROP_REPLACE, CB_DELETESTRING, (LPARAM)nIdx, 0);
				}
				SendDlgItemMessage(hdlgFind, ID_DROP_REPLACE, CB_INSERTSTRING, 0, (WPARAM)lpfr->lpstrReplaceWith);
				SendDlgItemMessage(hdlgFind, ID_DROP_REPLACE, CB_SETCURSEL, (LPARAM)0, 0);

				if (!bNoFindHidden) {
					ParseForEscapeSeqs(lpfr->lpstrReplaceWith);
				}
			}

			if (!bNoFindHidden) {
				ParseForEscapeSeqs(lpfr->lpstrFindWhat);
			}

			bMatchCase = (BOOL) (lpfr->Flags & FR_MATCHCASE);
			bDown = (BOOL) (lpfr->Flags & FR_DOWN);
			bWholeWord = (BOOL) (lpfr->Flags & FR_WHOLEWORD);
			if (lpfr->Flags & FR_REPLACEALL) {
				HCURSOR hcur = SetCursor(LoadCursor(NULL, IDC_WAIT));
				UINT nCnt = 0;
				TCHAR szMsg[25];
				CHARRANGE cr, store = {0,0};
				BOOL bSelection = BST_CHECKED == SendDlgItemMessage(hdlgFind, IDC_RADIO_SELECTION, BM_GETCHECK, 0, 0);

				if (bSelection) {
#ifdef USE_RICH_EDIT
					SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
#else
					SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
#endif
					store.cpMax = cr.cpMax;
					store.cpMin = cr.cpMin;

					nReplaceMax = cr.cpMax;
					cr.cpMax = cr.cpMin;
				}
				else
					cr.cpMin = cr.cpMax = 0;

#ifdef USE_RICH_EDIT
				SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
				SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
				SendMessage(client, WM_SETREDRAW, (WPARAM)FALSE, 0);
				bReplacingAll = TRUE;

#ifdef USE_RICH_EDIT // warning -- big kluge to fix problem in richedit re newlines!
				if (lpfr->lpstrFindWhat[lstrlen(lpfr->lpstrFindWhat) - 1] == '\r') {
					if (lpfr->lpstrReplaceWith[lstrlen(lpfr->lpstrReplaceWith) - 1] != '\r') {
						bFixCRProblem = TRUE;
					}
				}
#endif
				while (SearchFile(lpfr->lpstrFindWhat, bMatchCase, TRUE, TRUE, bWholeWord)) {
#ifdef USE_RICH_EDIT // warning -- big kluge!
					TCHAR ch[2] = {'\0', '\0'};

					lstrcpy(szReplaceHold, lpfr->lpstrReplaceWith);

					if (bFixCRProblem) {
						SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
						++cr.cpMax;
						SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
						SendMessage(client, EM_GETSELTEXT, 0, (LPARAM)szFindHold);
						if (lstrlen(szFindHold) == cr.cpMax - cr.cpMin) {
							ch[0] = szFindHold[lstrlen(szFindHold) - 1];
							lstrcat(szReplaceHold, ch);
						}
					}

					SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)szReplaceHold);

					if (bFixCRProblem) {
						SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
						--cr.cpMin;
						--cr.cpMax;
						SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
					}

#else
					SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)lpfr->lpstrReplaceWith);
#endif
					if (bSelection)
						nReplaceMax -= lstrlen(lpfr->lpstrFindWhat) - lstrlen(lpfr->lpstrReplaceWith);
					nCnt++;
				}
				bReplacingAll = FALSE;
				nReplaceMax = -1;

				if (bSelection) {
					cr.cpMin = store.cpMin;
					cr.cpMax = store.cpMax + nCnt * (lstrlen(lpfr->lpstrReplaceWith) - lstrlen(lpfr->lpstrFindWhat));
				}

#ifdef USE_RICH_EDIT
				SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
				SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif

				SendMessage(client, WM_SETREDRAW, (WPARAM)TRUE, 0);

				InvalidateRect(client, NULL, TRUE);
				SetCursor(hcur);

				UpdateStatus();
				wsprintf(szMsg, GetString(IDS_ITEMS_REPLACED), nCnt);
				MessageBox(hdlgFind, szMsg, STR_METAPAD, MB_OK|MB_ICONINFORMATION);
			}
			else if (lpfr->Flags & FR_FINDNEXT) {
				SearchFile(lpfr->lpstrFindWhat, bMatchCase, FALSE, bDown, bWholeWord);
				if (bFinding) {
					bCloseAfterFind = (BST_CHECKED == SendDlgItemMessage(hdlgFind, IDC_CLOSE_AFTER_FIND, BM_GETCHECK, 0, 0));
					if (bCloseAfterFind) {
						int i;
						for (i = 0; i < NUMFINDS; i++) {
							SendDlgItemMessage(hdlgFind, ID_DROP_FIND, CB_GETLBTEXT, i, (WPARAM)FindArray[i]);
						}
						DestroyWindow(hdlgFind);
						hdlgFind = NULL;
					}
				}
			}
			else if (lpfr->Flags & FR_REPLACE) {
				CHARRANGE cr;
#ifdef USE_RICH_EDIT
				SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
				cr.cpMax = cr.cpMin;
				SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
				SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
				cr.cpMax = cr.cpMin;
				SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif

#ifdef USE_RICH_EDIT // warning -- big kluge!
				if (lpfr->lpstrFindWhat[lstrlen(lpfr->lpstrFindWhat) - 1] == '\r') {
					if (lpfr->lpstrReplaceWith[lstrlen(lpfr->lpstrReplaceWith) - 1] != '\r') {
						bFixCRProblem = TRUE;
					}
				}
				lstrcpy(szReplaceHold, lpfr->lpstrReplaceWith);

#endif
				if (SearchFile(lpfr->lpstrFindWhat, bMatchCase, FALSE, bDown, bWholeWord)) {
#ifdef USE_RICH_EDIT // warning -- big kluge!
					TCHAR ch[2] = {'\0', '\0'};

					if (bFixCRProblem) {
						SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
						++cr.cpMax;
						SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
						SendMessage(client, EM_GETSELTEXT, 0, (LPARAM)szFindHold);
						if (lstrlen(szFindHold) == cr.cpMax - cr.cpMin) {
							ch[0] = szFindHold[lstrlen(szFindHold) - 1];
							lstrcat(szReplaceHold, ch);
						}
					}

					SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)szReplaceHold);

					if (bFixCRProblem) {
						SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
						--cr.cpMin;
						--cr.cpMax;
						SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
					}

					InvalidateRect(client, NULL, TRUE);
#else
					SendMessage(client, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)lpfr->lpstrReplaceWith);
#endif
					SearchFile(lpfr->lpstrFindWhat, bMatchCase, FALSE, bDown, bWholeWord);
				}
			}
			SendMessage(client, EM_SCROLLCARET, 0, 0);

			return FALSE;
		}
		return DefWindowProc(hwndMain, Msg, wParam, lParam);
	}
	return FALSE;
}

DWORD WINAPI LoadThread(LPVOID lpParameter)
{
	LoadFile(szFile, TRUE, TRUE);
	if (bLoading) {
		bLoading = FALSE;
		if (lstrlen(szFile) == 0) {
			MakeNewFile();
		}
#ifdef USE_RICH_EDIT
		else {
			if (lpParameter != NULL) {
				GotoLine(((CHARRANGE*)lpParameter)->cpMin, ((CHARRANGE*)lpParameter)->cpMax);
			}
			else {
				SendMessage(client, EM_SCROLLCARET, 0, 0);
			}
		}
#endif
		UpdateCaption();
	}
	else {
		MakeNewFile();
	}
	SendMessage(client, EM_SETREADONLY, (WPARAM)FALSE, 0);

#ifdef USE_RICH_EDIT
	if (!bWordWrap && !options.bHideScrollbars) { // Hack for initially drawing hscrollbar for Richedit
		SetWindowLong(client, GWL_STYLE, GetWindowLong(client, GWL_STYLE) | WS_HSCROLL);
		SetWindowPos(client, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
	}
#endif

	EnableWindow(hwnd, TRUE);
	SendMessage(hwnd, WM_ACTIVATE, 0, 0);
	return 0;
}

static LPTSTR SkipCommandLineToken(LPTSTR p)
{
	while (*p == _T(' ')) ++p;
	if (*p == _T('"')) {
		++p;
		while (*p && *p != _T('"')) ++p;
		if (*p == _T('"')) ++p;
	}
	else {
		while (*p && *p != _T(' ')) ++p;
	}
	while (*p == _T(' ')) ++p;
	return p;
}

static BOOL FirstTokenIsNotepad(LPCTSTR p)
{
	TCHAR token[MAXFN];
	LPCTSTR pName;
	int i = 0;

	while (*p == _T(' ')) ++p;
	if (*p == _T('"')) {
		++p;
		while (*p && *p != _T('"') && i < MAXFN - 1) token[i++] = *p++;
	}
	else {
		while (*p && *p != _T(' ') && i < MAXFN - 1) token[i++] = *p++;
	}
	token[i] = _T('\0');

	pName = _tcsrchr(token, _T('\\'));
	if (pName == NULL)
		return FALSE;

	return (lstrcmpi(pName + 1, _T("notepad.exe")) == 0);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
	WNDCLASS wc;
	MSG msg;
	HACCEL accel = NULL;
	int left, top, width, height;
	HMENU hmenu;
	MENUITEMINFO mio;
	CHARRANGE crLineCol = {-1, -1};
	LPTSTR szCmdLine;
	BOOL bSkipLanguagePlugin = FALSE;

	if (!hPrevInstance) {
		wc.hbrBackground = (HBRUSH)(COLOR_WINDOW);
		wc.style = /*CS_BYTEALIGNWINDOW CS_VREDRAW | CS_HREDRAW;*/ 0;
		wc.lpfnWndProc = MainWndProc;
		wc.cbClsExtra = 0;
		wc.cbWndExtra = 0;
		wc.hInstance = hInstance;
		wc.hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_PAD));
		wc.hCursor = LoadCursor(NULL, IDC_ARROW);
		wc.lpszMenuName = /*MAKEINTRESOURCE(IDR_MENU)*/0;
		wc.lpszClassName = STR_METAPAD;
		if (!RegisterClass(&wc)) {
			ReportLastError();
			return FALSE;
		}
	}

	hinstThis = hInstance;

#ifdef BUILD_METAPAD_UNICODE
	szCmdLine = SkipCommandLineToken(GetCommandLine());
#else
	szCmdLine = lpCmdLine;
#endif

	if (FirstTokenIsNotepad(szCmdLine))
		szCmdLine = SkipCommandLineToken(szCmdLine);

	{
		TCHAR* pch;
		GetModuleFileName(hinstThis, szMetapadIni, MAXFN);

		pch = _tcsrchr(szMetapadIni, _T('\\'));
		++pch;
		*pch = '\0';
		lstrcat(szMetapadIni, _T("metapad.ini"));
	}

	if (lstrlen(szCmdLine) > 0) {
		int nCmdLen = lstrlen(szCmdLine);
		if (nCmdLen > 1 && szCmdLine[0] == '/') {

			TCHAR chOption = (TCHAR)(ULONG_PTR)CharLower((LPTSTR)(ULONG_PTR)(unsigned char)szCmdLine[1]);
			if (chOption == 's') {
				bSkipLanguagePlugin = TRUE;
				szCmdLine += 2;
				if (szCmdLine[0] == ' ') ++szCmdLine;
			}
			else if (chOption == 'v') {
				g_bDisablePluginVersionChecking = TRUE;
				szCmdLine += 2;
				if (szCmdLine[0] == ' ') ++szCmdLine;
			}
			else if (chOption == 'i') {
				g_bIniMode = TRUE;
				szCmdLine += 2;
				if (szCmdLine[0] == ' ') ++szCmdLine;
			}
			else if (chOption == 'm') {
				LoadOptions();
				g_bIniMode = TRUE;
				SaveOptions();
				MSGOUT(_T("Migration to INI completed."));
				return FALSE;
			}
		}
	}

	if (!g_bIniMode) {
		WIN32_FIND_DATA FindFileData;
		HANDLE handle;

		if ((handle = FindFirstFile(szMetapadIni, &FindFileData)) != INVALID_HANDLE_VALUE) {
			FindClose(handle);
			g_bIniMode = TRUE;
		}
	}
	GetCurrentDirectory(MAXFN, szDir);
	LoadOptions();

	options.nStatusFontWidth = LOWORD(GetDialogBaseUnits());

	bWordWrap = FALSE;
	bPrimaryFont = TRUE;
	bSmartSelect = TRUE;
#ifdef USE_RICH_EDIT
	bHyperlinks = TRUE;
#endif
	bShowStatus = TRUE;
	bShowToolbar = TRUE;
	bAlwaysOnTop = FALSE;
	bCloseAfterFind = FALSE;
	bNoFindHidden = TRUE;
	bTransparent = FALSE;

	lstrcpy(szCustomFilter, GetString(IDS_DEFAULT_FILTER));
	LoadMenusAndData();

	FixFilterString(szCustomFilter);

	if (options.bSaveWindowPlacement || options.bStickyWindow)
		LoadWindowPlacement(&left, &top, &width, &height, &nCmdShow);
	else {
		left = top = width = height = CW_USEDEFAULT;
		nCmdShow = SW_SHOWNORMAL;
	}

	/*
	{
		OSVERSIONINFO vi;

		vi.dwOSVersionInfoSize = sizeof(vi);
		GetVersionEx(&vi);
		if (vi.dwPlatformId == VER_PLATFORM_WIN32_NT && vi.dwMajorVersion >= 5) {
			bWin2k = TRUE;
		}
	}
	*/

	{
		TCHAR szBuffer[100];
		wsprintf(szBuffer, STR_CAPTION_FILE, GetString(IDS_NEW_FILE));

		hwnd = CreateWindowEx(
			WS_EX_ACCEPTFILES,
			STR_METAPAD,
			szBuffer,
			WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
			left, top, width, height,
			NULL,
			NULL,
			hInstance,
			NULL);
	}

	if (!hwnd) {
		ReportLastError();
		return FALSE;
	}

	if (!bSkipLanguagePlugin) {
		FindAndLoadLanguagePlugin();
	}

	{
		HMENU hm = LoadMenu(hinstLang, MAKEINTRESOURCE(IDR_MENU));

		if (hm == NULL) {
			ReportLastError();
			return FALSE;
		}

#ifndef USE_RICH_EDIT
		{
			HMENU hsub = GetSubMenu(hm, 0);

			DeleteMenu(hsub, 10, MF_BYPOSITION);
			hsub = GetSubMenu(hm, 3);
			DeleteMenu(hsub, 8, MF_BYPOSITION);
		}
#endif

		SetMenu(hwnd, hm);

		if (hinstLang != hinstThis) {
			HMENU hsub = GetSubMenu(hm, 4);
			MENUITEMINFO mio;

			mio.cbSize = sizeof(MENUITEMINFO);
			mio.fMask = MIIM_TYPE | MIIM_ID;
			mio.fType = MFT_STRING;
			mio.wID = ID_ABOUT_PLUGIN;
			mio.dwTypeData = GetString(IDS_MENU_LANGUAGE_PLUGIN);
			InsertMenuItem(hsub, 1, TRUE, &mio);
		}
	}


/*
	if (bWin2k) {
		HMODULE mh;

		mh = GetModuleHandle(_T("user32.dll"));
		SetLWA = (SLWA)(GetProcAddress(mh, "SetLayeredWindowAttributes"));
		if (SetLWA) {
			SetLWA(hwnd, 0, 255, LWA_ALPHA);
		}
		else {
			ERROROUT(_T("Cannot find SetLayeredWindowAttributes in USER32.DLL"));
		}
	}
	else {
		HMENU hsub = GetSubMenu(GetMenu(hwnd), 3);
		DeleteMenu(hsub, 4, MF_BYPOSITION);
	}
*/
	{
		HMODULE hm;

		hm = GetModuleHandle(_T("user32.dll"));
		SetLWA = (SLWA)(GetProcAddress(hm, "SetLayeredWindowAttributes"));

		if (SetLWA) {
			SetLWA(hwnd, 0, 255, LWA_ALPHA);
		}
		else {
			HMENU hsub = GetSubMenu(GetMenu(hwnd), 3);
			DeleteMenu(hsub, 4, MF_BYPOSITION);
		}
	}

	accel = LoadAccelerators(hinstLang, MAKEINTRESOURCE(IDR_ACCELERATOR));
	if (!accel) {
		ReportLastError();
		return FALSE;
	}

#ifdef USE_RICH_EDIT
	if (LoadLibrary(STR_RICHDLL) == NULL) {
		ReportLastError();
		ERROROUT(GetString(IDS_RICHED_MISSING_ERROR));
		return FALSE;
	}
#endif

	CreateClient(hwnd, NULL, bWordWrap);
	if (!client) {
		ReportLastError();
		return FALSE;
	}
	SetClientFont(bPrimaryFont);

	{
		INITCOMMONCONTROLSEX icc;
		icc.dwSize = sizeof(icc);
		icc.dwICC = ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
		InitCommonControlsEx(&icc);
	}

	uFindReplaceMsg = RegisterWindowMessage(FINDMSGSTRING);

	hmenu = GetMenu(hwnd);
	mio.cbSize = sizeof(MENUITEMINFO);
	mio.fMask = MIIM_STATE;
	if (bWordWrap) {
		mio.fState = MFS_CHECKED;
		SetMenuItemInfo(hmenu, ID_EDIT_WORDWRAP, 0, &mio);
	}
	if (!bSmartSelect) {
		mio.fState = MFS_UNCHECKED;
		SetMenuItemInfo(hmenu, ID_SMARTSELECT, 0, &mio);
	}
#ifdef USE_RICH_EDIT
	if (!bHyperlinks) {
		mio.fState = MFS_UNCHECKED;
		SetMenuItemInfo(hmenu, ID_SHOWHYPERLINKS, 0, &mio);
	}
#endif
	if (bTransparent && SetLWA) {
		mio.fState = MFS_CHECKED;
		SetMenuItemInfo(hmenu, ID_TRANSPARENT, 0, &mio);
		SetWindowLong(hwnd, GWL_EXSTYLE, GetWindowLong(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED);
		SetLWA(hwnd, 0, (BYTE)((255 * (100 - options.nTransparentPct)) / 100), LWA_ALPHA);
	}
	if (bShowStatus) {
		mio.fState = MFS_CHECKED;
		SetMenuItemInfo(hmenu, ID_SHOWSTATUS, 0, &mio);
		CreateStatusbar();
	}
	if (bShowToolbar) {
		mio.fState = MFS_CHECKED;
		SetMenuItemInfo(hmenu, ID_SHOWTOOLBAR, 0, &mio);
		CreateToolbar();
	}
	if (!bPrimaryFont) {
		mio.fState = MFS_UNCHECKED;
		SetMenuItemInfo(hmenu, ID_FONT_PRIMARY, 0, &mio);
	}
	if (bAlwaysOnTop) {
		mio.fState = MFS_CHECKED;
		SetMenuItemInfo(hmenu, ID_ALWAYSONTOP, 0, &mio);
		SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
	}

	bDirtyFile = FALSE;
	bDown = TRUE;
	bWholeWord = FALSE;
	bReplacingAll = FALSE;
	nReplaceMax = -1;
	bInsertMode = TRUE;

	if (options.bRecentOnOwn)
		FixMRUMenus();

	if (!options.bReadOnlyMenu)
		FixReadOnlyMenu();

	PopulateMRUList();

	if (options.bNoFaves) {
		DeleteMenu(hmenu, FAVEPOS, MF_BYPOSITION);
		SetWindowPos(hwnd, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
	}
	else {
		WIN32_FIND_DATA FindFileData;
		HANDLE handle;

		if (options.szFavDir[0] == '\0' || (handle = FindFirstFile(options.szFavDir, &FindFileData)) == INVALID_HANDLE_VALUE) {
			TCHAR* pch;
			GetModuleFileName(hInstance, szFav, MAXFN);

			pch = _tcsrchr(szFav, _T('\\'));
			++pch;
			*pch = '\0';
		}
		else {
			FindClose(handle);
			lstrcpy(szFav, options.szFavDir);
			lstrcat(szFav, _T("\\"));
		}

		lstrcat(szFav, STR_FAV_FILE);

		PopulateFavourites();
	}

	MakeNewFile();

	if (lstrlen(szCmdLine) > 0) {
		int nCmdLen;

		nCmdLen = lstrlen(szCmdLine);

		if (nCmdLen > 1 && szCmdLine[0] == '/') {
			TCHAR chOption = (TCHAR)(ULONG_PTR)CharLower((LPTSTR)(ULONG_PTR)(unsigned char)szCmdLine[1]);

			if (chOption == 'p') {
				if (szCmdLine[3] == _T('\"') && szCmdLine[nCmdLen - 1] == _T('\"'))
					lstrcpyn(szFile, szCmdLine + 4, nCmdLen - 1);
				else
					lstrcpyn(szFile, szCmdLine + 3, nCmdLen + 1);

				LoadFile(szFile, FALSE, FALSE);
				lstrcpy(szCaptionFile, szFile);
				PrintContents();
				CleanUp();
				return TRUE;
			}
			else if (chOption == 'g') {
				TCHAR szNum[6];
				int nRlen, nClen;

				ZeroMemory(szNum, sizeof(szNum));
				for (nRlen = 0; _istdigit(szCmdLine[nRlen + 3]); nRlen++)
					szNum[nRlen] = szCmdLine[nRlen + 3];
				crLineCol.cpMin = _ttol(szNum);

				ZeroMemory(szNum, sizeof(szNum));
				for (nClen = 0; _istdigit(szCmdLine[nClen + nRlen + 4]); nClen++)
					szNum[nClen] = szCmdLine[nRlen + nClen + 4];
				crLineCol.cpMax = _ttol(szNum);

				if (szCmdLine[5 + nClen + nRlen] == '\"' && szCmdLine[nCmdLen - 1] == '\"')
					lstrcpyn(szFile, szCmdLine + nClen + nRlen + 6, nCmdLen - 1);
				else
					lstrcpyn(szFile, szCmdLine + nClen + nRlen + 5, nCmdLen + 1);
			}
			else if (chOption == 'e') {
				if (szCmdLine[3] == _T('\"') && szCmdLine[nCmdLen - 1] == _T('\"'))
					lstrcpyn(szFile, szCmdLine + 4, nCmdLen - 1);
				else
					lstrcpyn(szFile, szCmdLine + 3, nCmdLen + 1);

				crLineCol.cpMax = crLineCol.cpMin = 0x7fffffff;
			}
			else {
				ERROROUT(GetString(IDS_COMMAND_LINE_OPTIONS));
				CleanUp();
				return TRUE;
			}
		}
		else {
			//ERROROUT(szCmdLine);
			if (szCmdLine[0] == '\"') {
				lstrcpyn(szFile, szCmdLine + 1, _tcschr(szCmdLine+1, _T('\"')) - szCmdLine);
			}
			else {
				lstrcpyn(szFile, szCmdLine, nCmdLen + 1);
			}
		}
		bLoading = TRUE;

		GetFullPathName(szFile, MAXFN, szFile, NULL);

		ExpandFilename(szFile);
#ifdef USE_RICH_EDIT
		{
			DWORD dwID;
			TCHAR szBuffer[MAXFN];

			wsprintf(szBuffer, STR_CAPTION_FILE, szCaptionFile);
			SetWindowText(hwnd, szBuffer);
			SendMessage(client, EM_SETREADONLY, (WPARAM)TRUE, 0);
			ShowWindow(hwnd, nCmdShow);

			EnableWindow(hwnd, FALSE);
			hthread = CreateThread(NULL, 0, LoadThread, (LPVOID)&(crLineCol), 0, &dwID);
		}
#else
		LoadThread(NULL);
		if (bQuitApp)
			PostQuitMessage(0);
		else
			ShowWindow(hwnd, nCmdShow);

		SendMessage(client, EM_SCROLLCARET, 0, 0);
		GotoLine(crLineCol.cpMin, crLineCol.cpMax);
#endif
	}
	else {
		ShowWindow(hwnd, nCmdShow);
	}

#ifdef USE_RICH_EDIT
	if (!bWordWrap && !options.bHideScrollbars) { // Hack for initially drawing hscrollbar for Richedit
		SetWindowLong(client, GWL_STYLE, GetWindowLong(client, GWL_STYLE) | WS_HSCROLL);
		SetWindowPos(client, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
	}
#endif

	UpdateStatus();

	SendMessage(client, EM_SETMARGINS, (WPARAM)EC_LEFTMARGIN, MAKELPARAM(options.nSelectionMarginWidth, 0));
	SetFocus(client);

	while (GetMessage(&msg, NULL, 0,0)) {
		if (!(hdlgFind && IsDialogMessage(hdlgFind, &msg)) && !TranslateAccelerator(hwnd, accel, &msg)) {
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
	}
	return msg.wParam;
}
