#include "metapad.h"

BOOL EncodeWithEscapeSeqs(TCHAR* szText)
{
	TCHAR szStore[MAXMACRO];
	INT i,j;
	BOOL bSlashFound = FALSE;

	for (i = 0, j = 0; szText[i] && i < MAXMACRO; ++i) {
		switch (szText[i]) {
		case '\n':
			break;
		case '\r':
			szStore[j++] = '\\';
			szStore[j++] = 'n';
			break;
		case '\t':
			szStore[j++] = '\\';
			szStore[j++] = 't';
			break;
		case '\\':
			szStore[j++] = '\\';
			szStore[j++] = '\\';
			break;
		default:
			szStore[j++] = szText[i];
		}
		if (j >= MAXMACRO - 1) { 
			return FALSE; 
		}
	}
	szStore[j] = '\0';
	lstrcpy(szText, szStore);
	return TRUE;
}

void ParseForEscapeSeqs(TCHAR* szText)
{
	TCHAR szStore[MAXMACRO];
	INT i,j;
	BOOL bSlashFound = FALSE;

	for (i = 0, j = 0; szText[i] && i < MAXMACRO; ++i) {
		if (bSlashFound) {
			switch (szText[i]) {
			case 'n':
#ifdef USE_RICH_EDIT
				szStore[j] = '\r';
#else
				szStore[j++] = '\r';
				szStore[j] = '\n';
#endif
				break;
			case 't':
				szStore[j] = '\t';
				break;
			default:
				szStore[j] = szText[i];
			}
			bSlashFound = FALSE;
		}
		else {
			if (szText[i] == '\\') {
				bSlashFound = TRUE;
				continue;
			}
			szStore[j] = szText[i];
		}
		++j;
	}
	szStore[j] = '\0';
	lstrcpy(szText, szStore);
}

void SelectWord(BOOL bFinding, BOOL bSmart, BOOL bAutoSelect)
{
	LONG lLine, lLineIndex, lLineLen;
	LPTSTR szBuffer;
	CHARRANGE cr;

#ifdef USE_RICH_EDIT
	SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
	lLine = SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMin);
	if (lLine == SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMax)) {
#else
	SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
	lLine = SendMessage(client, EM_LINEFROMCHAR, (WPARAM)cr.cpMin, 0);
	if (lLine == SendMessage(client, EM_LINEFROMCHAR, (WPARAM)cr.cpMax, 0)) {
#endif
		lLineLen = SendMessage(client, EM_LINELENGTH, (WPARAM)cr.cpMin, 0);
		szBuffer = (LPTSTR) GlobalAlloc(GPTR, (lLineLen+2) * sizeof(TCHAR));
		*((LPWORD)szBuffer) = (USHORT)(lLineLen + 1);
		SendMessage(client, EM_GETLINE, (WPARAM)lLine, (LPARAM) (LPCTSTR)szBuffer);
		szBuffer[lLineLen] = '\0';
		lLineIndex = SendMessage(client, EM_LINEINDEX, (WPARAM)lLine, 0);
		cr.cpMin -= lLineIndex;
		cr.cpMax -= lLineIndex;
		if (cr.cpMin == cr.cpMax && bAutoSelect) {
			if (bSmart) {
				if (_istprint(szBuffer[cr.cpMax]) && !_istspace(szBuffer[cr.cpMax])) {
					cr.cpMax++;
				}
				else {
					while (cr.cpMin && (_istalnum(szBuffer[cr.cpMin-1]) || szBuffer[cr.cpMin-1] == '_'))
						cr.cpMin--;
				}
				if (_istalnum(szBuffer[cr.cpMin]) || szBuffer[cr.cpMin] == '_') {
					while (cr.cpMin && (_istalnum(szBuffer[cr.cpMin-1]) || szBuffer[cr.cpMin-1] == '_'))
						cr.cpMin--;
					while (cr.cpMax < lLineLen && (_istalnum(szBuffer[cr.cpMax]) || szBuffer[cr.cpMax] == '_'))
						cr.cpMax++;
				}
			}
			else {
				if (_istprint(szBuffer[cr.cpMax])) {
					while (cr.cpMin && (!_istspace(szBuffer[cr.cpMin-1])))
						cr.cpMin--;
					while (cr.cpMax < lLineLen && (!_istspace(szBuffer[cr.cpMax])))
						cr.cpMax++;
				}
				else {
					while (cr.cpMin && (_istspace(szBuffer[cr.cpMin-1])))
						cr.cpMin--;
					while (cr.cpMin && (!_istspace(szBuffer[cr.cpMin-1])))
						cr.cpMin--;
				}
				while (cr.cpMax < lLineLen && _istspace(szBuffer[cr.cpMax]) && szBuffer[cr.cpMax])
					cr.cpMax++;
			}
		}
		if (bAutoSelect || cr.cpMin != cr.cpMax) {
			if (bFinding) {
				if (cr.cpMax - cr.cpMin > MAXFIND) {
					lstrcpyn(szFindText, szBuffer + cr.cpMin, MAXFIND);
					szFindText[MAXFIND - 1] = '\0';
				}
				else {
					lstrcpyn(szFindText, szBuffer + cr.cpMin, cr.cpMax - cr.cpMin + 1);
					szFindText[cr.cpMax - cr.cpMin] = '\0';
				}
			}
			cr.cpMin += lLineIndex;
			cr.cpMax += lLineIndex;
#ifdef USE_RICH_EDIT
			SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
			SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
		}
		GlobalFree((HGLOBAL)szBuffer);
		UpdateStatus();
	}
}

LPCTSTR GetShadowBuffer(void)
{
	if (lpszShadow == NULL || SendMessage(client, EM_GETMODIFY, 0, 0)) {
		UINT nSize = GetWindowTextLength(client)+1;
		if (nSize > nShadowSize) {
			if (lpszShadow != NULL)
				GlobalFree((HGLOBAL) lpszShadow);
			lpszShadow = (LPTSTR) GlobalAlloc(GPTR, nSize * sizeof(TCHAR));
			nShadowSize = nSize;
		}
		
#ifdef USE_RICH_EDIT
		{
			TEXTRANGE tr;
			tr.chrg.cpMin = 0;
			tr.chrg.cpMax = -1;
			tr.lpstrText = lpszShadow;

			SendMessage(client, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
		}
#else
		GetWindowText(client, lpszShadow, nSize);
#endif
		SendMessage(client, EM_SETMODIFY, (WPARAM) FALSE, 0);
	}
	
	return lpszShadow;
}

#ifdef USE_RICH_EDIT
BOOL DoSearch(LPCTSTR szText, LONG lStart, LONG lEnd, BOOL bDown, BOOL bWholeWord, BOOL bCase, BOOL bFromTop)
{
	LONG lPrevStart = 0;
	UINT nFlags = FR_DOWN;
	FINDTEXT ft;
	CHARRANGE cr;

	if (bWholeWord)
		nFlags |= FR_WHOLEWORD;

	if (bCase)
		nFlags |= FR_MATCHCASE;

	ft.lpstrText = (LPTSTR)szText;
	
	if (bDown) {
		if (bFromTop)
			ft.chrg.cpMin = 0;
		else
			ft.chrg.cpMin = lStart + (lStart == lEnd ? 0 : 1);
		ft.chrg.cpMax = nReplaceMax;

		cr.cpMin = SendMessage(client, EM_FINDTEXT, (WPARAM)nFlags, (LPARAM)&ft);

#ifdef USE_RICH_EDIT
		if (_tcschr(szText, _T('\r'))) {
			LONG lLine, lLines;

			lLine = SendMessage(client, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMin);
			lLines = SendMessage(client, EM_GETLINECOUNT, 0, 0);
			
			if (lLine == lLines - 1) {
				return FALSE;
			}
		}
#endif

		if (cr.cpMin == -1)
			return FALSE;
		cr.cpMax = cr.cpMin + lstrlen(szText);

		SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
	}
	else {
		BOOL bFlag = 0;

		ft.chrg.cpMin = 0;
		if (bFromTop)
			ft.chrg.cpMax = -1;
		else
			ft.chrg.cpMax = (lStart == lEnd ? lEnd : lEnd - 1);
		lStart = SendMessage(client, EM_FINDTEXT, (WPARAM)nFlags, (LPARAM)&ft);
		if (lStart == -1)
			return FALSE;
		else {
			while (lStart != -1) {
				lPrevStart = lStart;
				lStart = SendMessage(client, EM_FINDTEXT, (WPARAM)nFlags, (LPARAM)&ft);
				ft.chrg.cpMin = lStart + 1;
				bFlag = 1;
			}
		}
		cr.cpMin = lPrevStart;
		cr.cpMax = lPrevStart + lstrlen(szText);
		SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
	}
	if (!bReplacingAll)	UpdateStatus();
	return TRUE;
}
#else
typedef int (WINAPI* CMPFUNC)(LPCTSTR str1, LPCTSTR str2);

BOOL DoSearch(LPCTSTR szText, LONG lStart, LONG lEnd, BOOL bDown, BOOL bWholeWord, BOOL bCase, BOOL bFromTop)
{
	LONG lSize;
	int nFindLen = lstrlen(szText);
	LPCTSTR szBuffer = GetShadowBuffer();
	LPCTSTR lpszStop, lpsz, lpszFound = NULL;
	CMPFUNC pfnCompare = bCase ? lstrcmp : lstrcmpi;

	lSize = GetWindowTextLength(client);
	
	if (!szBuffer) {
		ReportLastError();
		return FALSE;
	}

	if (bDown) {
		if (nReplaceMax > -1) {
			lpszStop = szBuffer + nReplaceMax - 1;
		}
		else {
			lpszStop = szBuffer + lSize - 1;
		}
		lpsz = szBuffer + (bFromTop ? 0 : lStart + (lStart == lEnd ? 0 : 1));
	}
	else {
		lpszStop = szBuffer + (bFromTop ? lSize : lStart + (nFindLen == 1 && lStart > 0 ? -1 : 0));
		lpsz = szBuffer;
	}

	while (lpszStop != szBuffer && lpsz <= lpszStop - (bDown ? 0 : nFindLen-1) && (!bDown || (bDown && lpszFound == NULL))) {
		if ((bCase && *lpsz == *szText) || (TCHAR)(DWORD)CharLower((LPTSTR)(DWORD)(BYTE)*lpsz) == (TCHAR)(DWORD)CharLower((LPTSTR)(DWORD)(BYTE)*szText)) {
			LPTSTR lpch = (LPTSTR)(lpsz + nFindLen);
			TCHAR chSave = *lpch;
			int nResult;

			*lpch = '\0';
			nResult = (*pfnCompare)(lpsz, szText);
			*lpch = chSave;


			if (bWholeWord && lpsz > szBuffer && (_istalnum(*(lpsz-1)) || *(lpsz-1) == '_' || _istalnum(*(lpsz + nFindLen)) || *(lpsz + nFindLen) == '_'))
			;
			else if (nResult == 0) {
				lpszFound = lpsz;
			}
		}
		lpsz++;
	}

	if (lpszFound != NULL) {
		LONG lEnd;

		lStart = lpszFound - szBuffer;
		lEnd = lStart + nFindLen;
		SendMessage(client, EM_SETSEL, (WPARAM)lStart, (LPARAM)lEnd);
		if (!bReplacingAll)	UpdateStatus();
		return TRUE;
	}
	return FALSE;
}
#endif

BOOL SearchFile(LPCTSTR szText, BOOL bCase, BOOL bReplaceAll, BOOL bDown, BOOL bWholeWord)
{
	BOOL bRes;
	HCURSOR hcur = SetCursor(LoadCursor(NULL, IDC_WAIT));
	CHARRANGE cr;

#ifdef USE_RICH_EDIT
	SendMessage(client, EM_EXGETSEL, 0, (LPARAM)&cr);
#else
	SendMessage(client, EM_GETSEL, (WPARAM)&cr.cpMin, (LPARAM)&cr.cpMax);
#endif
	bRes = DoSearch(szText, cr.cpMin, cr.cpMax, bDown, bWholeWord, bCase, FALSE);

	if (bRes || bReplaceAll) {
		SetCursor(hcur);
		return bRes;
	}

	if (!options.bFindAutoWrap && MessageBox(hdlgFind ? hdlgFind : client, bDown ? GetString(IDS_QUERY_SEARCH_TOP) : GetString(IDS_QUERY_SEARCH_BOTTOM), STR_METAPAD, MB_OKCANCEL|MB_ICONQUESTION) == IDCANCEL) {
		SetCursor(hcur);
		return FALSE;
	}
	else if (options.bFindAutoWrap) MessageBeep(MB_OK);

	bRes = DoSearch(szText, cr.cpMin, cr.cpMax, bDown, bWholeWord, bCase, TRUE);

	SetCursor(hcur);
	if (!bRes)
		MessageBox(hdlgFind ? hdlgFind : client, GetString(IDS_ERROR_SEARCH), STR_METAPAD, MB_OK|MB_ICONINFORMATION);

	return bRes;
}

void GotoLine(LONG lLine, LONG lOffset)
{
	LONG lTmp, lLineLen;
	CHARRANGE cr;

	if (lLine == -1 || lOffset == -1) return;

	lTmp = SendMessage(client, EM_GETLINECOUNT, 0, 0);
	if (lLine > lTmp)
		lLine = lTmp;
	else if (lLine < 1)
		lLine = 1;
	lTmp = SendMessage(client, EM_LINEINDEX, (WPARAM)lLine-1, 0);
	lLineLen = SendMessage(client, EM_LINELENGTH, (WPARAM)lTmp, 0);

	if (!options.bHideGotoOffset) {

		if (lOffset > lLineLen)
			lOffset = lLineLen + 1;
		else if (lOffset < 1)
			lOffset = 1;
		lTmp += lOffset - 1;

		cr.cpMin = cr.cpMax = lTmp;
#ifdef USE_RICH_EDIT
		SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
		SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
	}
	else {
		cr.cpMin = lTmp;
		cr.cpMax = lTmp + lLineLen;
#ifdef USE_RICH_EDIT
		SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
		SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
	}
	SendMessage(client, EM_SCROLLCARET, 0, 0);
	UpdateStatus();
}
