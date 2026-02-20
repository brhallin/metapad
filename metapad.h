/****************************************************************************/
/*                                                                          */
/*   metapad 3.6 - shared header                                            */
/*                                                                          */
/*   Copyright (C) 1999-2011 Alexander Davidson                             */
/*                                                                          */
/*   This program is free software: you can redistribute it and/or modify   */
/*   it under the terms of the GNU General Public License as published by   */
/*   the Free Software Foundation, either version 3 of the License, or      */
/*   (at your option) any later version.                                    */
/*                                                                          */
/****************************************************************************/

#ifndef METAPAD_H
#define METAPAD_H

#ifdef BUILD_METAPAD_UNICODE
#define UNICODE
#define _UNICODE
#include <wchar.h>
#else
#undef _UNICODE
#undef UNICODE
#endif

/* Experimental/not working yet */
//#define STREAMING
//#define USE_BOOKMARKS
//#define BUILD_METAPAD_UNICODE

#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0400
#endif

#include <windows.h>
#include <shellapi.h>
#include <commdlg.h>
#include <commctrl.h>
#include <winuser.h>
#include <tchar.h>

#ifndef TBSTYLE_FLAT
#define TBSTYLE_FLAT 0x0800
#endif

#ifdef USE_RICH_EDIT
#include <richedit.h>
#endif

#include "resource.h"

#if defined(__MINGW32__)
 #ifndef PROPSHEETHEADER_V1_SIZE
  #define PROPSHEETHEADER_V1_SIZE 40
 #endif
#else
 #include "w32crt.h"
#endif

#include "cencode.h"
#include "cdecode.h"

extern long atol(const char*);
extern int atoi(const char*);

#pragma intrinsic(memset)

///// Consts /////

#define MAXFN 300
#define MAXFONT 100
#define MAXARGS 100
#define MAXQUOTE 100
#define MAXFIND 100
#define NUMPANES 5
#define MAXFAVESIZE 2000
#define MAXSTRING 500
//#define MAXFAVES 16
#define MAXMACRO 1001

#define NUMCUSTOMBITMAPS 6
#ifdef USE_RICH_EDIT
#define NUMBUTTONS 26
#else
#define NUMBUTTONS 25
#endif

#define CUSTOMBMPBASE 15
#define NUMFINDS 10
#define EGGNUM 15
#define SBPANE_TYPE 0
#define SBPANE_INS 1
#define SBPANE_LINE 2
#define SBPANE_COL 3
#define SBPANE_MESSAGE 4
#define STATUS_FONT_CONST 1.4

#ifdef USE_RICH_EDIT
#define RECENTPOS (options.bReadOnlyMenu ? 15 : 14)
#define CONVERTPOS 8
#else
#define RECENTPOS (options.bReadOnlyMenu ? 14 : 13)
#define CONVERTPOS 7
#endif

#define FILEFORMATPOS (options.bReadOnlyMenu ? 8 : 7)
#define EDITPOS (options.bRecentOnOwn ? 2 : 1)
#define READONLYPOS 4
#define FAVEPOS (options.bRecentOnOwn ? 3 : 2)

#define ID_CLIENT 100
#define ID_STATUSBAR 101
#define ID_TOOLBAR 102

#define FILE_FORMAT_DOS 0
#define FILE_FORMAT_UNIX 1
#define FILE_FORMAT_UNICODE 2
#define FILE_FORMAT_UNICODE_BE 3
#define FILE_FORMAT_UTF_8 4

#define SIZEOFBOM_UTF_8 3
#define SIZEOFBOM_UTF_16 2

#define TYPE_UNKNOWN 0
#define TYPE_UTF_8 1
#define TYPE_UTF_16 2
#define TYPE_UTF_16_BE 3

#define WS_EX_LAYERED 0x00080000
#define LWA_COLORKEY 0x00000001
#define LWA_ALPHA 0x00000002

///// Strings /////

#ifdef BUILD_METAPAD_UNICODE
#ifdef USE_RICH_EDIT
#define STR_ABOUT_NORMAL _T("metapad 3.xU ALPHA 0")
#else
#define STR_ABOUT_NORMAL _T("metapad LE 3.xU ALPHA 0")
#endif
#else
#ifdef USE_RICH_EDIT
#define STR_ABOUT_NORMAL _T("metapad 3.6")
#else
#define STR_ABOUT_NORMAL _T("metapad LE 3.6")
#endif
#endif

#define STR_ABOUT_HACKER _T("m374p4d i5 d4 5hi7!")

#ifdef USE_RICH_EDIT
#define STR_RICHDLL _T("RICHED20.DLL")
#endif

#define STR_METAPAD _T("metapad")
#define STR_FAV_FILE _T("metafav.ini")
#define STR_CAPTION_FILE _T("%s - metapad")
#define STR_URL _T("http://liquidninja.com/metapad")
#define STR_REGKEY _T("SOFTWARE\\metapad")
#define STR_FAV_APPNAME _T("Favourites")
#define STR_COPYRIGHT _T("© 1999-2011 Alexander Davidson")

///// Macros /////

#define ERROROUT(_x) MessageBox(hwnd, _x, STR_METAPAD, MB_OK | MB_ICONEXCLAMATION)
#define MSGOUT(_x) MessageBox(hwnd, _x, STR_METAPAD, MB_OK | MB_ICONINFORMATION)
#define DBGOUT(_x, _y) MessageBox(hwnd, _x, _y, MB_OK | MB_ICONEXCLAMATION)

///// Typedefs /////
#include <pshpack1.h>
typedef struct DLGTEMPLATEEX
{
	WORD dlgVer;
	WORD signature;
	DWORD helpID;
	DWORD exStyle;
	DWORD style;
	WORD cDlgItems;
	short x;
	short y;
	short cx;
	short cy;
} DLGTEMPLATEEX, *LPDLGTEMPLATEEX;
#include <poppack.h>

#ifndef USE_RICH_EDIT
typedef struct _charrange
{
	LONG	cpMin;
	LONG	cpMax;
} CHARRANGE;
#endif

typedef BOOL (WINAPI *SLWA)(HWND hwnd, COLORREF crKey, BYTE bAlpha, DWORD dwFlags);

///// Options struct /////

typedef struct tag_options {
	BOOL bQuickExit;
	BOOL bSaveWindowPlacement;
	BOOL bSaveMenuSettings;
	BOOL bSaveDirectory;
	BOOL bLaunchClose;
	int nTabStops;
	int nPrimaryFont;
	int nSecondaryFont;
	int nLaunchSave;
	RECT rMargins;
	LOGFONT PrimaryFont, SecondaryFont;
	TCHAR szBrowser[MAXFN];
	TCHAR szArgs[MAXARGS];
	TCHAR szBrowser2[MAXFN];
	TCHAR szArgs2[MAXARGS];
	TCHAR szQuote[MAXQUOTE];
	BOOL bFindAutoWrap;
	BOOL bAutoIndent;
	BOOL bInsertSpaces;
	BOOL bNoCaptionDir;
	BOOL bHideGotoOffset;
	BOOL bRecentOnOwn;
	BOOL bDontInsertTime;
	BOOL bNoWarningPrompt;
	BOOL bUnFlatToolbar;
	BOOL bStickyWindow;
	BOOL bReadOnlyMenu;
	UINT nStatusFontWidth;
	UINT nSelectionMarginWidth;
	UINT nMaxMRU;
	UINT nFormatIndex;
	UINT nTransparentPct;
	BOOL bSystemColours;
	BOOL bSystemColours2;
	COLORREF BackColour, FontColour;
	COLORREF BackColour2, FontColour2;
#ifdef USE_RICH_EDIT
	COLORREF HyperlinkColour;
#endif
	BOOL bNoSmartHome;
	BOOL bNoAutoSaveExt;
	BOOL bContextCursor;
	BOOL bCurrentFindFont;
#ifndef USE_RICH_EDIT
	BOOL bDefaultPrintFont;
	BOOL bAlwaysLaunch;
#else
	BOOL bSuppressUndoBufferPrompt;
	BOOL bLinkDoubleClick;
	BOOL bHideScrollbars;
#endif
	BOOL bNoFaves;
	BOOL bPrintWithSecondaryFont;
	BOOL bNoSaveHistory;
	BOOL bNoFindAutoSelect;
	TCHAR szLangPlugin[MAXFN];
	TCHAR MacroArray[10][MAXMACRO];
	TCHAR szFavDir[MAXFN];
} option_struct;

///// Globals (extern declarations) /////

extern SLWA SetLWA;
extern HINSTANCE hinstThis;
extern HINSTANCE hinstLang;
extern HWND hwnd;
extern HWND client;
extern HWND status;
extern HWND toolbar;
extern HWND hdlgCancel;
extern HWND hdlgFind;
extern HANDLE hthread;
extern HMENU hrecentmenu;
extern HFONT hfontmain;
extern HFONT hfontfind;
extern WNDPROC wpOrigEditProc;
extern WNDPROC wpOrigFindProc;
extern TCHAR szCaptionFile[MAXFN], szFile[MAXFN];
extern TCHAR szFav[MAXFN];
extern TCHAR szMetapadIni[MAXFN];
extern TCHAR szDir[MAXFN];
extern TCHAR szFindText[MAXFIND];
extern TCHAR szReplaceText[MAXFIND];
extern TCHAR szStatusMessage[MAXSTRING];
extern TCHAR _szString[MAXSTRING];
extern LPTSTR lpszShadow;
extern BOOL bDirtyFile, bLoading, bMatchCase, bDown, bWholeWord, bUnix, bReadOnly, bBinaryFile;
extern BOOL bWordWrap, bPrimaryFont, bPrint, bSmartSelect, bShowStatus;
extern BOOL bReplacingAll, bShowToolbar, bAlwaysOnTop, bCloseAfterFind, bHasFaves, bNoFindHidden;
extern BOOL bTransparent;
extern UINT nMRUTop;
extern UINT nShadowSize;
extern UINT uFindReplaceMsg;
extern int nStatusHeight, nToolbarHeight;
extern TCHAR szCustomFilter[2*MAXSTRING];
extern BOOL bInsertMode, bHideMessage;
extern int nReplaceMax;
extern HWND hwndSheet;
extern TCHAR FindArray[NUMFINDS][MAXFIND];
extern TCHAR ReplaceArray[NUMFINDS][MAXFIND];
extern int nEncodingType;
extern BOOL g_bDisablePluginVersionChecking;
extern BOOL g_bIniMode;

#ifdef USE_RICH_EDIT
extern BOOL bUpdated, bHyperlinks;
#endif

#ifndef USE_RICH_EDIT
extern HBRUSH BackBrush;
extern BOOL bQuitApp;
#endif

extern int _fltused;

extern CHAR szBOM_UTF_8[];
extern CHAR szBOM_UTF_16[];
extern CHAR szBOM_UTF_16_BE[];

extern option_struct options;

///// Prototypes /////

LPTSTR GetString(UINT nID);
void MakeNewFile(void);
BOOL SaveIfDirty(void);
BOOL GetCheckedState(HMENU hmenu, UINT nID, BOOL bToggle);
void CreateClient(HWND hParent, LPCTSTR szText, BOOL bWrap);
LPCTSTR GetShadowBuffer(void);
BOOL CALLBACK AbortDlgProc(HDC hdc, int nCode);
LRESULT CALLBACK AbortPrintJob(HWND hwndDlg, UINT message, WPARAM wParam, LPARAM lParam);
BOOL DoSearch(LPCTSTR szText, LONG lStart, LONG lEnd, BOOL bDown, BOOL bWholeWord, BOOL bCase, BOOL bFromTop);
void ExpandFilename(LPTSTR szBuffer);
void PrintContents(void);
void ReportLastError(void);
void LaunchPrimaryExternalViewer(void);
void LaunchSecondaryExternalViewer(void);
void LoadOptionString(HKEY hKey, LPCTSTR name, BYTE* lpData, DWORD cbData);
void LoadBoundedOptionString(HKEY hKey, LPCTSTR name, BYTE* lpData, DWORD cbData);
BOOL LoadOptionNumeric(HKEY hKey, LPCTSTR name, BYTE* lpData, DWORD cbData);
void LoadOptionBinary(HKEY hKey, LPCTSTR name, BYTE* lpData, DWORD cbData);
void LoadOptions(void);
void SaveOptions(void);
void LoadWindowPlacement(int* left, int* top, int* width, int* height, int* nShow);
void SaveWindowPlacement(HWND hWndSave);
void CenterWindow(HWND hwndCenter);
void SelectWord(BOOL bFinding, BOOL bSmart, BOOL bAutoSelect);
void LoadFile(LPTSTR szFilename, BOOL bCreate, BOOL bMRU);
BOOL SaveFile(LPCTSTR szFilename);
void SetFont(HFONT* phfnt, BOOL bPrimary);
void SetTabStops(void);
void NextWord(BOOL bRight, BOOL bSelect);
void UpdateStatus(void);
BOOL SetClientFont(BOOL bPrimary);
BOOL SearchFile(LPCTSTR szText, BOOL bMatchCase, BOOL bReplaceAll, BOOL bDown, BOOL bWholeWord);
BOOL CALLBACK AboutDialogProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
BOOL CALLBACK AdvancedPageProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
BOOL CALLBACK Advanced2PageProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
BOOL CALLBACK GeneralPageProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
BOOL CALLBACK ViewPageProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
LRESULT WINAPI MainWndProc(HWND hwndMain, UINT Msg, WPARAM wParam, LPARAM lParam);
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow);
LRESULT APIENTRY EditProc(HWND hwndEdit, UINT uMsg, WPARAM wParam, LPARAM lParam);
void PopulateMRUList(void);
void SaveMRUInfo(LPCTSTR szFullPath);
void SwitchReadOnly(BOOL bNewVal);
BOOL EncodeWithEscapeSeqs(TCHAR* szText);

/* Additional prototypes for functions split into separate modules */
void UpdateCaption(void);
void UpdateWindowText(void);
void CleanUp(void);
BOOL SaveCurrentFile(void);
BOOL SaveCurrentFileAs(void);
void SetFileFormat(int nFormat);
void FixFilterString(LPTSTR szFilter);
long CalculateFileSize(void);
void GetClientRange(int min, int max, LPTSTR szDest);
int FixTextBuffer(LPTSTR szText);
void FixTextBufferLE(LPTSTR* pszBuffer);
DWORD LoadFileIntoBuffer(HANDLE hFile, PBYTE* ppBuffer, ULONG* plBufferLength, INT* pnFileEncoding);
BOOL SaveOption(HKEY hKey, LPCTSTR name, DWORD dwType, CONST BYTE* lpData, DWORD cbData);
int GetStatusHeight(void);
int GetToolbarHeight(void);
void CreateToolbar(void);
void CreateStatusbar(void);
#ifdef USE_RICH_EDIT
void ApplyHyperlinkColour(void);
#endif
void PopulateFavourites(void);
void LoadFileFromMenu(WORD wMenu, BOOL bMRU);
void FixReadOnlyMenu(void);
void FixMRUMenus(void);
void ParseForEscapeSeqs(TCHAR* szText);
void GotoLine(LONG lLine, LONG lOffset);
BOOL ExecuteProgram(LPCTSTR lpExecutable, LPCTSTR lpCommandLine);
void LaunchInViewer(BOOL bCustom, BOOL bSecondary);
HINSTANCE LoadAndVerifyLanguagePlugin(LPCTSTR szPlugin);
void FindAndLoadLanguagePlugin(void);
void LoadMenusAndData(void);
void SaveMenusAndData(void);
BOOL CALLBACK AboutPluginDialogProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
BOOL CALLBACK GotoDialogProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
BOOL CALLBACK AddFavDialogProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
int CALLBACK SheetInitProc(HWND hwndDlg, UINT uMsg, LPARAM lParam);

#endif /* METAPAD_H */
