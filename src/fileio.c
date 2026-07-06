#include "metapad.h"

BOOL IsBOM(PBYTE pb, int bomType)
{
	if (bomType == TYPE_UTF_8) {
		if ((*pb == 0xEF) && (*(pb+1) == 0xBB) && (*(pb+2) == 0xBF))
			return TRUE;
		else
			return FALSE;
	}
	else if (bomType == TYPE_UTF_16) {
		if ((*pb == 0xFF) && (*(pb+1) == 0xFE))
			return TRUE;
		else
			return FALSE;
	}
	else if (bomType == TYPE_UTF_16_BE) {
		if ((*pb == 0xFE) && (*(pb+1) == 0xFF))
			return TRUE;
		else
			return FALSE;
	}
	return FALSE;
}

void ReverseBytes(PBYTE buffer, LONG size)
{
	BYTE temp;
	long i, end;

	end = size - 2;
	for (i = 0; i <= end; i+=2) {
		temp = buffer[i];
		buffer[i] = buffer[i+1];
		buffer[i+1] = temp;
	}
}

long CalculateFileSize(void)
{
	long nBytes;
	if (nEncodingType == TYPE_UTF_16 || nEncodingType == TYPE_UTF_16_BE) {
		nBytes = GetWindowTextLength(client) * 2 + SIZEOFBOM_UTF_16;
	}
	else if (nEncodingType == TYPE_UTF_8) {
		nBytes = GetWindowTextLength(client) + SIZEOFBOM_UTF_8;
	}
	else {
		nBytes = GetWindowTextLength(client) - (bUnix ? (SendMessage(client, EM_GETLINECOUNT, 0, 0)) - 1 : 0);
	}
	return nBytes;
}

#ifndef USE_RICH_EDIT
void GetClientRange(int min, int max, LPTSTR szDest)
{
	long lFileSize;
	LPTSTR szBuffer;
	TCHAR ch;

	lFileSize = GetWindowTextLength(client);
	szBuffer = (LPTSTR)GetShadowBuffer();
	ch = szBuffer[max];
	szBuffer[max] = '\0';
	lstrcpy(szDest, szBuffer + min);
	szBuffer[max] = ch;
}
#endif

void UpdateCaption(void)
{
	TCHAR szBuffer[MAXFN];

	ExpandFilename(szFile);

	if (bDirtyFile) {
		szBuffer[0] = _T(' ');
		szBuffer[1] = _T('*');
		szBuffer[2] = _T(' ');
		wsprintf(szBuffer+3, STR_CAPTION_FILE, szCaptionFile);
	}
	else
		wsprintf(szBuffer, STR_CAPTION_FILE, szCaptionFile);

	if (bReadOnly) {
		lstrcat(szBuffer, _T(" "));
		lstrcat(szBuffer, GetString(IDS_READONLY_INDICATOR));
	}

	SetWindowText(hwnd, szBuffer);
}

void CleanUp(void)
{
	if (hrecentmenu)
		DestroyMenu(hrecentmenu);
	if (lpszShadow)
		GlobalFree((HGLOBAL) lpszShadow);
	if (hfontmain)
		DeleteObject(hfontmain);
	if (hfontfind)
		DeleteObject(hfontfind);
	if (hthread)
		CloseHandle(hthread);

	if (hinstLang != hinstThis)
		FreeLibrary(hinstLang);

#ifdef USE_RICH_EDIT
	DestroyWindow(client);
	FreeLibrary(GetModuleHandle(STR_RICHDLL));
#else
	if (BackBrush)
		DeleteObject(BackBrush);
#endif
}

void UpdateWindowText(void)
{
	LPCTSTR szBuffer = GetShadowBuffer();
	bLoading = TRUE;
	SetWindowText(client, szBuffer);
	bLoading = FALSE;
	SetTabStops();
	SendMessage(client, EM_EMPTYUNDOBUFFER, 0, 0);
	UpdateStatus();
	InvalidateRect(client, NULL, TRUE);
}

void SetFileFormat(int nFormat)
{
	switch (nFormat) {
	case FILE_FORMAT_DOS:
		SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(ID_DOS_FILE, 0), 0);
		break;
	case FILE_FORMAT_UNIX:
		SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(ID_UNIX_FILE, 0), 0);
		break;
	case FILE_FORMAT_UTF_8:
		SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(ID_UTF_8_FILE, 0), 0);
		break;
	case FILE_FORMAT_UNICODE:
		SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(ID_UNICODE_FILE, 0), 0);
		break;
	case FILE_FORMAT_UNICODE_BE:
		SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(ID_UNICODE_BE_FILE, 0), 0);
		break;
	}
}

void MakeNewFile(void)
{
	bLoading = TRUE;
	SetFileFormat(options.nFormatIndex);
	SetWindowText(client, _T(""));
	bDirtyFile = FALSE;
	bBinaryFile = FALSE;
	bLoading = FALSE;

	{
		TCHAR szBuffer[100];
		wsprintf(szBuffer, STR_CAPTION_FILE, GetString(IDS_NEW_FILE));
		SetWindowText(hwnd, szBuffer);
	}

	SwitchReadOnly(FALSE);
	szFile[0] = '\0';
	lstrcpy(szCaptionFile, GetString(IDS_NEW_FILE));
	UpdateStatus();
	if (lpszShadow)
		lpszShadow[0] = '\0';
	bLoading = FALSE;
}

void SwitchReadOnly(BOOL bNewVal)
{
	bReadOnly = bNewVal;
	if (GetCheckedState(GetMenu(hwnd), ID_READONLY, FALSE) != bNewVal) {
		GetCheckedState(GetMenu(hwnd), ID_READONLY, TRUE);
	}
}

void FixFilterString(LPTSTR szIn)
{
	int i;

	for (i = 0; szIn[i]; ++i) {
		if (szIn[i] == '|') {
			szIn[i] = '\0';
		}
	}
	szIn[i+1] = '\0';
}

BOOL SaveCurrentFileAs(void)
{
	OPENFILENAME ofn;
	TCHAR szTmp[MAXFN];
	TCHAR* pch;

	ofn.lStructSize = sizeof(OPENFILENAME);
	ofn.hwndOwner = client;

	if (options.bNoAutoSaveExt) {
		ofn.lpstrFilter = GetString(IDS_DEFAULT_FILTER_TEXT);
		FixFilterString((LPTSTR)ofn.lpstrFilter);
		ofn.lpstrDefExt = NULL;
	}
	else {
		ofn.lpstrFilter = szCustomFilter;
		ofn.lpstrDefExt = _T("txt");
	}

	ofn.lpstrCustomFilter = (LPTSTR)NULL;
	ofn.nMaxCustFilter = 0L;
	ofn.nFilterIndex = 1L;

	pch = _tcsrchr(szFile, _T('\\'));
	if (pch == NULL)
		lstrcpy(szTmp, szFile);
	else
		lstrcpy(szTmp, pch+1);

	ofn.lpstrFile = szTmp;
	ofn.nMaxFile = sizeof(szTmp);

	ofn.lpstrFileTitle = (LPTSTR)NULL;
	ofn.nMaxFileTitle = 0L;
	ofn.lpstrInitialDir = szDir;
	ofn.lpstrTitle = (LPTSTR)NULL;
	ofn.Flags = OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
	ofn.nFileOffset = 0;
	ofn.nFileExtension = 0;

	if (GetSaveFileName(&ofn)) {
		lstrcpy(szFile, szTmp);
		if (!SaveFile(szFile))
			return FALSE;
		SaveMRUInfo(szFile);

		SwitchReadOnly(FALSE);
		bLoading = FALSE;
		bDirtyFile = FALSE;
		UpdateStatus();
		UpdateCaption();
		return TRUE;
	}
	else
		return FALSE;
}

BOOL SaveCurrentFile(void)
{
	SetCurrentDirectory(szDir);

	if (lstrlen(szFile) > 0) {
		TCHAR szTmp[MAXFN];
		DWORD dwResult = GetFileAttributes(szFile);

		if (dwResult != 0xffffffff && bReadOnly != (BOOL)(dwResult & FILE_ATTRIBUTE_READONLY)) {
			bReadOnly = dwResult & FILE_ATTRIBUTE_READONLY;
			UpdateCaption();
		}
		if (bReadOnly) {
			if (MessageBox(hwnd, GetString(IDS_READONLY_WARNING), STR_METAPAD, MB_ICONEXCLAMATION | MB_OKCANCEL) == IDOK) {
				return SaveCurrentFileAs();
			}
			return FALSE;
		}

		if (!SaveFile(szFile))
			return FALSE;
		ExpandFilename(szFile);
		wsprintf(szTmp, STR_CAPTION_FILE, szCaptionFile);
		SetWindowText(hwnd, szTmp);
		bDirtyFile = FALSE;
		return TRUE;
	}
	else
		return SaveCurrentFileAs();
}

BOOL SaveIfDirty(void)
{
	if (bDirtyFile) {
		TCHAR szBuffer[MAXFN];
		if (lstrlen(szFile) == 0) {
			if (GetWindowTextLength(client) == 0) {
				return TRUE;
			}
		}
		wsprintf(szBuffer, GetString(IDS_DIRTYFILE), szCaptionFile);
		switch (MessageBox(hwnd, szBuffer, STR_METAPAD, MB_ICONEXCLAMATION | MB_YESNOCANCEL)) {
			case IDYES:
				if (!SaveCurrentFile())
					return FALSE;
			case IDNO:
				return TRUE;
			case IDCANCEL:
				return FALSE;
		}
	}
	return TRUE;
}

int FixShortFilename(TCHAR *szSrc, TCHAR *szDest)
{
	WIN32_FIND_DATA FindFileData;
	HANDLE hHandle;
	TCHAR sDir[MAXFN], sName[MAXFN];
	int nDestPos=0, nSrcPos=0, i;
	BOOL bOK = TRUE;

	// Copy drive letter over
	if (szSrc[1] == ':') {
		szDest[nDestPos++] = szSrc[nSrcPos++];
		szDest[nDestPos++] = szSrc[nSrcPos++];
	}

	while (szSrc[nSrcPos]) {
		// If the next TCHAR is '\' we are starting from the root and want to add '\*' to sDir.
		// Otherwise we are doing relative search, so we just append '*' to sDir
		if (szSrc[nSrcPos]=='\\') {
			szDest[nDestPos++] = szSrc[nSrcPos++];

			if (szSrc[nSrcPos] == '\\') { // get UNC server name
				szDest[nDestPos++] = szSrc[nSrcPos++];

				while (szSrc[nSrcPos] && szSrc[nSrcPos - 1]!='\\') {
					szDest[nDestPos++] = szSrc[nSrcPos++];
				}
			}
		}

		_tcsncpy(sDir, szDest, nDestPos);
		sDir[nDestPos] = '*';
		sDir[nDestPos + 1] = '\0';

		for (i=0; szSrc[nSrcPos] && szSrc[nSrcPos]!='\\'; i++)
			sName[i] = szSrc[nSrcPos++];
		sName[i] = '\0';

		hHandle = FindFirstFile(sDir, &FindFileData);
		bOK = (hHandle != INVALID_HANDLE_VALUE);
		while (bOK && lstrcmpi(FindFileData.cFileName, sName) != 0 && lstrcmpi(FindFileData.cAlternateFileName, sName) != 0)
			bOK = FindNextFile(hHandle, &FindFileData);

    	if (bOK)
    		_tcscpy(&szDest[nDestPos], FindFileData.cFileName);
    	else
    		_tcscpy(&szDest[nDestPos], sName);

		// Fix the length of szDest
		nDestPos = _tcslen(szDest);
		if (hHandle)
			FindClose(hHandle);
	}
	return !bOK;
}

void ExpandFilename(LPTSTR szBuffer)
{
	WIN32_FIND_DATA FileData;
	HANDLE hSearch;
	TCHAR szTmp[MAXFN];

	lstrcpy(szTmp, szBuffer);
	FixShortFilename(szTmp, szBuffer);

	if (szDir[0] != _T('\0'))
		SetCurrentDirectory(szDir);

	hSearch = FindFirstFile(szBuffer, &FileData);
	szCaptionFile[0] = _T('\0');
	if (hSearch != INVALID_HANDLE_VALUE) {
		int result;
		LPCTSTR pdest;
		pdest = _tcsrchr(szBuffer, _T('\\'));
		if (pdest) {
			result = pdest - szBuffer + 1;
			lstrcpyn(szDir, szBuffer, result);
		}
		if (szDir[lstrlen(szDir) - 1] != _T('\\'))
			lstrcat(szDir, _T("\\"));

		if (!options.bNoCaptionDir) {
			lstrcat(szCaptionFile, szDir);
		}
		lstrcat(szCaptionFile, FileData.cFileName);
		FindClose(hSearch);
	}
	else {
		if (!options.bNoCaptionDir) {
			lstrcat(szCaptionFile, szDir);
		}
		lstrcat(szCaptionFile, szFile);
	}
}

#ifdef STREAMING
DWORD CALLBACK EditStreamIn(DWORD dwCookie, LPBYTE pbBuff, LONG cb, LONG *pcb)
{
	LPTSTR szBuffer = (LPTSTR)dwCookie;
	LONG lBufferLength = lstrlen(szBuffer);
	static LONG nBytesDone = 0;

	wsprintf(szStatusMessage, _T("Loading file... %d"), nBytesDone);
	UpdateStatus();

	if (*pcb == 1) nBytesDone = 0;

	if (nBytesDone == lBufferLength) {
		*pcb = 0;
		return 0;
	}

	if (cb > lBufferLength - nBytesDone) {
		cb = lBufferLength - nBytesDone;
	}

	memcpy(pbBuff, szBuffer + nBytesDone, cb * sizeof(TCHAR));
	nBytesDone += cb;
	*pcb = cb;
	return 0;
}
#endif

#ifdef USE_RICH_EDIT
int FixTextBuffer(LPTSTR szText)
{
	int cnt = 0;
	int i = 0, j = 0;
	LPTSTR szNew = (LPTSTR)GlobalAlloc(GPTR, (lstrlen(szText) + 1) * sizeof(TCHAR));

	if (lstrlen(szText) < 3) {
		if (szText[i]) szNew[j++] = szText[i++];
		if (szText[i]) szNew[j++] = szText[i++];
	}

	while (szText[i] && szText[i+1] && szText[i+2]) {
		if (szText[i] == '\r' && szText[i+1] == '\r' && szText[i+2] == '\n') {
			++cnt;
		}
		else {
			szNew[j++] = szText[i];
		}
		++i;
	}

	if (szText[i]) szNew[j++] = szText[i++];
	if (szText[i]) szNew[j++] = szText[i++];

	if (cnt) lstrcpy(szText, szNew);

	GlobalFree((HGLOBAL)szNew);

	if (cnt) {
		if (!options.bNoWarningPrompt) {
			ERROROUT(GetString(IDS_CARRIAGE_RETURN_WARNING));
		}
		SetFocus(client);
	}

	return cnt;
}
#else
void FixTextBufferLE(LPTSTR* pszBuffer)
{
	UINT i = 0, cnt = 0, j;
	LPTSTR szNewBuffer = NULL;

	if ((*pszBuffer)[0] == '\n') {
		++cnt;
	}
	while ((*pszBuffer)[i] && (*pszBuffer)[i+1]) {
		if ((*pszBuffer)[i] != '\r' && (*pszBuffer)[i+1] == '\n')
			++cnt;
		else if ((*pszBuffer)[i] == '\r' && (*pszBuffer)[i+1] != '\n')
			++cnt;
		++i;
	}

	szNewBuffer = (LPTSTR)GlobalAlloc(GPTR, (lstrlen(*pszBuffer)+cnt+2) * sizeof(TCHAR));
	ZeroMemory(szNewBuffer, (lstrlen(*pszBuffer)+cnt+2) * sizeof(TCHAR));
	i = j = 0;
	if ((*pszBuffer)[0] == '\n') {
		szNewBuffer[0] = '\r';
		++j;
	}
	while ((*pszBuffer)[i] != '\0') {
		if ((*pszBuffer)[i] != '\r' && (*pszBuffer)[i+1] == '\n') {
			szNewBuffer[j++] = (*pszBuffer)[i];
			szNewBuffer[j] = '\r';
		}
		else if ((*pszBuffer)[i] == '\r' && (*pszBuffer)[i+1] != '\n') {
			szNewBuffer[j++] = (*pszBuffer)[i];
			szNewBuffer[j] = '\n';
		}
		else {
			szNewBuffer[j] = (*pszBuffer)[i];
		}
		j++; i++;
	}
	szNewBuffer[j] = '\0';
	GlobalFree((HGLOBAL) *pszBuffer);
	*pszBuffer = szNewBuffer;
}
#endif

int ConvertAndSetWindowText(LPTSTR szText)
{
	UINT i = 0, cnt = 0, mcnt = 0, j;
	LPTSTR szBuffer = NULL;

	if (szText[0] == '\n') {
		++cnt;
	}
	while (szText[i] && szText[i+1]) {
		if (szText[i] != '\r' && szText[i+1] == '\n')
			++cnt;
		else if (szText[i] == '\r' && szText[i+1] != '\n')
			++mcnt;
		++i;
	}

	/*
	if (mcnt && cnt) {
		ERROROUT("Malformed text file detected!");
	}
	*/

	if (mcnt) {
		if (!options.bNoWarningPrompt)
			ERROROUT(GetString(IDS_MAC_FILE_WARNING));

		if (szText[i] == '\r') ++mcnt;

		for (i = 0; szText[i] && szText[i+1]; ++i) {
			if (szText[i] == '\r' && szText[i+1] != '\n')
				szText[i] = '\n';
		}

		if (szText[i] == '\r') szText[i] = '\n';

		cnt += mcnt;
	}

	bUnix = FALSE;
	if (cnt) {
		if (nEncodingType == TYPE_UTF_8) {
			bUnix = FALSE;
		}
		else {
			bUnix = TRUE;
		}
		szBuffer = (LPTSTR)GlobalAlloc(GPTR, (lstrlen(szText)+cnt+2) * sizeof(TCHAR));
		ZeroMemory(szBuffer, (lstrlen(szText)+cnt+2) * sizeof(TCHAR));
		i = j = 0;
		if (szText[0] == '\n') {
			szBuffer[0] = '\r';
			++j;
		}
		while (szText[i] != '\0') {
			if (szText[i] != '\r' && szText[i+1] == '\n') {
				szBuffer[j++] = szText[i];
				szBuffer[j] = '\r';
			}
			else {
				szBuffer[j] = szText[i];
			}
			j++; i++;
		}
		szBuffer[j] = '\0';
#ifdef STREAMING
		{
		EDITSTREAM es;
		es.dwCookie = (DWORD)szBuffer;
		es.dwError = 0;
		es.pfnCallback = EditStreamIn;
		SendMessage(client, EM_STREAMIN, (WPARAM)SF_TEXT, (LPARAM)&es);
		}
#else
		SetWindowText(client, szBuffer);
#endif
		GlobalFree((HGLOBAL) szBuffer);
	}
#ifdef STREAMING
	else {
		EDITSTREAM es;
		es.dwCookie = (DWORD)szText;
		es.dwError = 0;
		es.pfnCallback = EditStreamIn;
		SendMessage(client, EM_STREAMIN, (WPARAM)SF_TEXT, (LPARAM)&es);
	}
#else
	else {
		SetWindowText(client, szText);
/*
typedef struct _settextex {
	DWORD flags;
	UINT codepage;
} SETTEXTEX;

SETTEXTEX ste;
CHARSETINFO csi;
ste.flags = ST_SELECTION;
TranslateCharsetInfo((DWORD FAR*) GREEK_CHARSET,&csi,TCI_SRCCHARSET );
ste.codepage = csi.ciACP;
SendMessage(client, WM_USER+97, (WPARAM) &ste, (LPARAM)szText);
*/
	}
#endif

	return cnt;
}

DWORD LoadFileIntoBuffer(HANDLE hFile, PBYTE* ppBuffer, ULONG* plBufferLength, INT* pnFileEncoding)
{
	DWORD dwBytesRead = 0;
	BOOL bResult;

	*plBufferLength = GetFileSize(hFile, NULL);
	if (*plBufferLength == INVALID_FILE_SIZE && GetLastError() != NO_ERROR) {
		ReportLastError();
		*plBufferLength = 0;
		*ppBuffer = (PBYTE) GlobalAlloc(GPTR, 2 * sizeof(TCHAR));
		*pnFileEncoding = TYPE_UNKNOWN;
		return 0;
	}

	*ppBuffer = (PBYTE) GlobalAlloc(GPTR, (*plBufferLength+2) * sizeof(TCHAR));
	if (*ppBuffer == NULL) {
		ReportLastError();
		*plBufferLength = 0;
		*ppBuffer = (PBYTE) GlobalAlloc(GPTR, 2 * sizeof(TCHAR));
		*pnFileEncoding = TYPE_UNKNOWN;
		return 0;
	}

	ZeroMemory(*ppBuffer, (*plBufferLength+2) * sizeof(TCHAR));

	*pnFileEncoding = TYPE_UNKNOWN;

	// check for bom
	if (*plBufferLength >= SIZEOFBOM_UTF_8) {

		bResult = ReadFile(hFile, *ppBuffer, SIZEOFBOM_UTF_8, &dwBytesRead, NULL);
		if (!bResult || dwBytesRead != (DWORD)SIZEOFBOM_UTF_8)
			ReportLastError();

		if (IsBOM(*ppBuffer, TYPE_UTF_8)) {
			*pnFileEncoding = TYPE_UTF_8;
			*plBufferLength -= SIZEOFBOM_UTF_8;
		}
		else {
			SetFilePointer(hFile, -SIZEOFBOM_UTF_8, NULL, FILE_CURRENT);
		}
	}
	if (*pnFileEncoding == TYPE_UNKNOWN && *plBufferLength >= SIZEOFBOM_UTF_16) {

		bResult = ReadFile(hFile, *ppBuffer, SIZEOFBOM_UTF_16, &dwBytesRead, NULL);
		if (!bResult || dwBytesRead != (DWORD)SIZEOFBOM_UTF_16)
			ReportLastError();

		if (IsBOM(*ppBuffer, TYPE_UTF_16)) {
			*pnFileEncoding = TYPE_UTF_16;
			*plBufferLength -= SIZEOFBOM_UTF_16;
		}
		else if (IsBOM(*ppBuffer, TYPE_UTF_16_BE)) {
			*pnFileEncoding = TYPE_UTF_16_BE;
			*plBufferLength -= SIZEOFBOM_UTF_16;
		}
		else {
			SetFilePointer(hFile, -SIZEOFBOM_UTF_16, NULL, FILE_CURRENT);
		}
	}

	bResult = ReadFile(hFile, *ppBuffer, *plBufferLength, &dwBytesRead, NULL);
	if (!bResult || dwBytesRead != (DWORD)*plBufferLength)
		ReportLastError();

	// check if unicode even if no bom
	if (*pnFileEncoding == TYPE_UNKNOWN) {
		if (dwBytesRead > 2 && IsTextUnicode(*ppBuffer, *plBufferLength, NULL)) {
			*pnFileEncoding = TYPE_UTF_16;

			// add unicode null - already zeroed
			/*
			(*ppBuffer)[*plBufferLength] = 0;
			(*ppBuffer)[*plBufferLength+1] = 0;
			*/
		}
	}

	if (*pnFileEncoding == TYPE_UTF_16 || *pnFileEncoding == TYPE_UTF_16_BE && *plBufferLength) {
#ifndef BUILD_METAPAD_UNICODE
		long nBytesNeeded;
		BOOL bUsedDefault;
		PBYTE pNewBuffer = NULL;
#endif
		if (*pnFileEncoding == TYPE_UTF_16_BE) {
			ReverseBytes(*ppBuffer, *plBufferLength);
		}
		*plBufferLength = *plBufferLength / 2;

#ifndef BUILD_METAPAD_UNICODE
		nBytesNeeded = WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)*ppBuffer,
			*plBufferLength, NULL, 0, NULL, NULL);

		pNewBuffer = (PBYTE) GlobalAlloc(GPTR, nBytesNeeded+1);
		if (pNewBuffer == NULL)
			ReportLastError();

		if (!WideCharToMultiByte(CP_ACP, 0,	(LPCWSTR)*ppBuffer, *plBufferLength,
			(LPSTR)pNewBuffer, nBytesNeeded, NULL, &bUsedDefault)) {
			ReportLastError();
			ERROROUT(GetString(IDS_UNICODE_CONVERT_ERROR));
			dwBytesRead = 0;
		}

		if (bUsedDefault) {
			ERROROUT(GetString(IDS_UNICODE_CHARS_WARNING));
		}

		GlobalFree((HGLOBAL)*ppBuffer);
		*ppBuffer = pNewBuffer;
#endif
	}

	return dwBytesRead;
}

void LoadFile(LPTSTR szFilename, BOOL bCreate, BOOL bMRU)
{
	HANDLE hFile = NULL;
	ULONG lBufferLength;
	PBYTE pBuffer = NULL;
	DWORD dwActualBytesRead;
	HCURSOR hcur;
	int i;

	bHideMessage = FALSE;
	lstrcpy(szStatusMessage, GetString(IDS_FILE_LOADING));
	UpdateStatus();

	hcur = SetCursor(LoadCursor(NULL, IDC_WAIT));

	for (i = 0; i < 2; ++i) {
		hFile = (HANDLE)CreateFile(szFilename, GENERIC_READ, FILE_SHARE_WRITE | FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
		if (hFile == INVALID_HANDLE_VALUE) {
			DWORD dwError = GetLastError();
			if (dwError == ERROR_FILE_NOT_FOUND && bCreate) {
				TCHAR buffer[MAXFN + 40];

				if (i == 0) {
					if (_tcschr(szFilename, _T('.')) == NULL) {
						lstrcat(szFilename, _T(".txt"));
						continue;
					}
				}

				wsprintf(buffer, GetString(IDS_CREATE_FILE_MESSAGE), szFilename);
				switch (MessageBox(hwnd, buffer, STR_METAPAD, MB_YESNOCANCEL | MB_ICONEXCLAMATION)) {
				case IDYES:
					{
						hFile = (HANDLE)CreateFile(szFilename, GENERIC_READ, FILE_SHARE_WRITE | FILE_SHARE_READ, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
						if (hFile == INVALID_HANDLE_VALUE) {
							ERROROUT(GetString(IDS_FILE_CREATE_ERROR));
							bHideMessage = TRUE;
							UpdateStatus();
							bLoading = FALSE;
							SetCursor(hcur);
							return;
						}
						break;
					}
				case IDNO:
					{
						bHideMessage = TRUE;
						MakeNewFile();
						SetCursor(hcur);
						return;
					}
				case IDCANCEL:
					{
						if (bLoading)
							PostQuitMessage(0);
						bHideMessage = TRUE;
						SetCursor(hcur);
						return;
					}
				}
				break;
			}
			else {
				if (dwError == ERROR_FILE_NOT_FOUND) {
					ERROROUT(GetString(IDS_FILE_NOT_FOUND));
				}
				else if (dwError == ERROR_SHARING_VIOLATION) {
					ERROROUT(GetString(IDS_FILE_LOCKED_ERROR));
				}
				else {
					SetLastError(dwError);
					ReportLastError();
				}
				bHideMessage = TRUE;
				UpdateStatus();
				bLoading = FALSE;
				SetCursor(hcur);
				return;
			}
		}
		else {
			SwitchReadOnly(GetFileAttributes(szFilename) & FILE_ATTRIBUTE_READONLY);
			break;
		}
	}

	if (bMRU)
		SaveMRUInfo(szFilename);


	dwActualBytesRead = LoadFileIntoBuffer(hFile, &pBuffer, &lBufferLength, &nEncodingType);

//	if (dwActualBytesRead < 0) goto fini;

	if (nEncodingType == TYPE_UTF_16 || nEncodingType == TYPE_UTF_16_BE) {
		if (lBufferLength) {
			SendMessage(client, WM_SETREDRAW, (WPARAM)FALSE, 0);
			SetWindowText(client, (LPCTSTR)pBuffer);
			SendMessage(client, WM_SETREDRAW, (WPARAM)TRUE, 0);
		}
		else {
			SetWindowText(client, _T(""));
		}

		bDirtyFile = FALSE;
		bUnix = FALSE;

		switch (nEncodingType) {
		case TYPE_UTF_16:
			SetFileFormat(FILE_FORMAT_UNICODE);
			break;
		case TYPE_UTF_16_BE:
			SetFileFormat(FILE_FORMAT_UNICODE_BE);
			break;
		}
	}
	else if (nEncodingType != TYPE_UTF_16 && nEncodingType != TYPE_UTF_16_BE) {

#ifdef USE_RICH_EDIT
		dwActualBytesRead -= FixTextBuffer((LPTSTR)pBuffer);
#endif

		SendMessage(client, WM_SETREDRAW, (WPARAM)FALSE, 0);
		dwActualBytesRead += ConvertAndSetWindowText((LPTSTR)pBuffer);
		SendMessage(client, WM_SETREDRAW, (WPARAM)TRUE, 0);

		if (lBufferLength == 0) {
			SetFileFormat(options.nFormatIndex);
		}
		else {
			if (nEncodingType == TYPE_UTF_8)
				SetFileFormat(FILE_FORMAT_UTF_8);
			else
				SetFileFormat(bUnix ? FILE_FORMAT_UNIX : FILE_FORMAT_DOS);
		}

		bDirtyFile = FALSE;
		bBinaryFile = FALSE;

		if (dwActualBytesRead != (DWORD)GetWindowTextLength(client) && bLoading) {
			if (options.bNoWarningPrompt || MessageBox(hwnd, GetString(IDS_BINARY_FILE_WARNING), STR_METAPAD, MB_ICONQUESTION|MB_YESNO) == IDYES) {
				UINT i;
				for (i = 0; i < lBufferLength; i++) {
					if (pBuffer[i] == '\0')
						pBuffer[i] = ' ';
				}
				SendMessage(client, WM_SETREDRAW, (WPARAM)FALSE, 0);
#ifdef STREAMING
				{
					EDITSTREAM es;
					es.dwCookie = (DWORD)pBuffer;
					es.dwError = 0;
					es.pfnCallback = EditStreamIn;
					SendMessage(client, EM_STREAMIN, (WPARAM)SF_TEXT, (LPARAM)&es);
				}
#else
				SetWindowText(client, (LPTSTR)pBuffer);
#endif
				SendMessage(client, WM_SETREDRAW, (WPARAM)TRUE, 0);
				bBinaryFile = TRUE;
			}
			else {
				MakeNewFile();
			}
		}
	}

	SendMessage(client, EM_SETMODIFY, (WPARAM)TRUE, 0);

	SetTabStops();
	SendMessage(client, EM_EMPTYUNDOBUFFER, 0, 0);

	if (pBuffer[0] == '.' &&
		pBuffer[1] == 'L' &&
		pBuffer[2] == 'O' &&
		pBuffer[3] == 'G') {
		CHARRANGE cr;
		cr.cpMin = cr.cpMax = lBufferLength;

#ifdef USE_RICH_EDIT
		SendMessage(client, EM_EXSETSEL, 0, (LPARAM)&cr);
#else
		SendMessage(client, EM_SETSEL, (WPARAM)cr.cpMin, (LPARAM)cr.cpMax);
#endif
		SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(ID_DATE_TIME, 0), 0);
		SendMessage(client, EM_SCROLLCARET, 0, 0);
	}

//#ifndef BUILD_METAPAD_UNICODE
//fini:
//#endif
	bHideMessage = TRUE;
	UpdateStatus();
	CloseHandle(hFile);
	GlobalFree((HGLOBAL) pBuffer);
	InvalidateRect(client, NULL, TRUE);
	SetCursor(hcur);
}

#ifndef USE_RICH_EDIT
void ConvertToUnix(LPTSTR szBuffer)
{
	UINT i = 0, j = 0;
	LPTSTR szTemp = (LPTSTR) GlobalAlloc(GPTR, (lstrlen(szBuffer)+1) * sizeof(TCHAR));

	lstrcpy(szTemp, szBuffer);

	while (szTemp[i] != '\0') {
		if (szTemp[i] != '\r') {
			szBuffer[j] = szTemp[i];
			j++;
		}
		i++;
	}
	szBuffer[j] = '\0';
	GlobalFree((HGLOBAL)szTemp);
}
#else
void RichModeToDos(LPTSTR *szBuffer)
{
	int cnt = 0;
	int i = 0, j;

	while ((*szBuffer)[i] != '\0') {
		if ((*szBuffer)[i] == '\r')
			cnt++;
		i++;
	}

	if (cnt) {
		LPTSTR szNewBuffer = (LPTSTR)GlobalAlloc(GPTR, (lstrlen(*szBuffer)+cnt+2) * sizeof(TCHAR));
		ZeroMemory(szNewBuffer, (lstrlen(*szBuffer)+cnt+2) * sizeof(TCHAR));
		i = j = 0;
		while ((*szBuffer)[i] != '\0') {
			if ((*szBuffer)[i] == '\r') {
				szNewBuffer[j++] = (*szBuffer)[i];
				szNewBuffer[j] = '\n';
			}
			else {
				szNewBuffer[j] = (*szBuffer)[i];
			}
			j++; i++;
		}
		szNewBuffer[j] = '\0';

		GlobalFree((HGLOBAL) *szBuffer);
		*szBuffer = szNewBuffer;
	}
}
#endif

BOOL SaveFile(LPCTSTR szFilename)
{
	HANDLE hFile;
	LONG lFileSize;
	DWORD dwActualBytesWritten = 0;
	LPTSTR szBuffer;
	HCURSOR hcur = SetCursor(LoadCursor(NULL, IDC_WAIT));
	LPTSTR pNewBuffer = NULL;

	lFileSize = GetWindowTextLength(client) * sizeof(TCHAR);

	hFile = (HANDLE)CreateFile(szFilename, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile == INVALID_HANDLE_VALUE) {
		ReportLastError();
		return FALSE;
	}

	szBuffer = (LPTSTR) GlobalAlloc(GPTR, lFileSize + (1 * sizeof(TCHAR)));

#ifdef USE_RICH_EDIT
		{
			TEXTRANGE tr;

			tr.chrg.cpMin = 0;
			tr.chrg.cpMax = -1;
			tr.lpstrText = szBuffer;

			SendMessage(client, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
		}
#else
		GetWindowText(client, szBuffer, lFileSize+1);
#endif

	if (nEncodingType == TYPE_UTF_16 || nEncodingType == TYPE_UTF_16_BE) {

		long nBytesNeeded = 0;

		if (lFileSize) {

#ifdef USE_RICH_EDIT
			RichModeToDos(&szBuffer);
#endif

#ifdef BUILD_METAPAD_UNICODE
			pNewBuffer = szBuffer;
#else
			nBytesNeeded = 2 * (1+MultiByteToWideChar(CP_ACP, 0, (LPCSTR)szBuffer,
				lFileSize, NULL, 0));

			pNewBuffer = (LPTSTR) GlobalAlloc(GPTR, nBytesNeeded+1);
			if (pNewBuffer == NULL)
				ReportLastError();

			if (!MultiByteToWideChar(CP_ACP, 0,	(LPCSTR)szBuffer, lFileSize,
				(LPWSTR)pNewBuffer, nBytesNeeded)) {
				ReportLastError();
				ERROROUT(GetString(IDS_UNICODE_STRING_ERROR));
			}
#endif
		}

		if (nEncodingType == TYPE_UTF_16_BE) {
			ReverseBytes((PBYTE)pNewBuffer, nBytesNeeded);
			WriteFile(hFile, szBOM_UTF_16_BE, SIZEOFBOM_UTF_16, &dwActualBytesWritten, NULL);
		}
		else if (nEncodingType == TYPE_UTF_16) {
			WriteFile(hFile, szBOM_UTF_16, SIZEOFBOM_UTF_16, &dwActualBytesWritten, NULL);
		}

		if (dwActualBytesWritten != SIZEOFBOM_UTF_16) {
			ERROROUT(GetString(IDS_UNICODE_BOM_ERROR));
		}

		if (lFileSize) {
			if (!WriteFile(hFile, pNewBuffer, nBytesNeeded-2, &dwActualBytesWritten, NULL)) {
				ReportLastError();
			}
			lFileSize = nBytesNeeded-2;
#ifndef BUILD_METAPAD_UNICODE
			GlobalFree((HGLOBAL)pNewBuffer);
#endif
		}
		else {
			dwActualBytesWritten = 0;
		}
	}
	else {

#ifdef USE_RICH_EDIT
		if (bUnix) {
			int i = 0;
			while (szBuffer[i] != '\0') {
				if (szBuffer[i] == '\r')
					szBuffer[i] = '\n';
				i++;
			}
			lFileSize = lstrlen(szBuffer);
		}
		else {
			RichModeToDos(&szBuffer);
		}
#else
		if (bUnix) {
			ConvertToUnix(szBuffer);
			lFileSize = lstrlen(szBuffer);
		}
#endif
		if (nEncodingType == TYPE_UTF_8) {
			WriteFile(hFile, szBOM_UTF_8, SIZEOFBOM_UTF_8, &dwActualBytesWritten, NULL);

			if (dwActualBytesWritten != SIZEOFBOM_UTF_8) {
				ERROROUT(GetString(IDS_UNICODE_BOM_ERROR));
			}
		}

		if (!WriteFile(hFile, szBuffer, lFileSize, &dwActualBytesWritten, NULL)) {
			ReportLastError();
		}
	}

	SetEndOfFile(hFile);
	CloseHandle(hFile);

	SetCursor(hcur);
	GlobalFree((HGLOBAL)szBuffer);
	if (dwActualBytesWritten != (DWORD)lFileSize) {
		ERROROUT(GetString(IDS_ERROR_LOCKED));
		return FALSE;
	}
	else
		return TRUE;
}
