; metapad NSIS installer
;
; Build:   makensis metapad.nsi   (run from this folder, after building build\metapad.exe)
; Output:  MetapadSetup.exe
;
; Two ways to take over from Windows Notepad:
;   IFEO      - registry redirect; leaves notepad.exe untouched (default, recommended)
;   REPLACE   - overwrites notepad.exe in all locations, backing up the originals

Unicode true

!include "MUI2.nsh"
!include "x64.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"

Name "Metapad"
OutFile "MetapadSetup.exe"
InstallDir "$PROGRAMFILES64\Metapad"
InstallDirRegKey HKLM "Software\Metapad" "InstallDir"
RequestExecutionLevel admin
ShowInstDetails show
ShowUninstDetails show

Var Mode
Var SysReal
Var RadioIFEO
Var RadioReplace

!define IFEO_KEY   "SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\notepad.exe"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Metapad"
!define ADMINS_SID "*S-1-5-32-544"

;--------------------------------
; Pages

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\COPYING-LICENSE.txt"
!insertmacro MUI_PAGE_DIRECTORY
Page custom ModePageCreate ModePageLeave
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

;--------------------------------
; Resolve the real System32 path. A 32-bit installer sees System32 redirected
; to SysWOW64, so on 64-bit Windows the real 64-bit folder is reached through
; the virtual "Sysnative" alias.

!macro SetSysReal
  ${If} ${RunningX64}
    StrCpy $SysReal "$WINDIR\Sysnative"
  ${Else}
    StrCpy $SysReal "$SYSDIR"
  ${EndIf}
!macroend

!macro DoReplace TARGET BACKUP
  ${If} ${FileExists} "${TARGET}"
    nsExec::ExecToLog 'cmd /c copy /y "${TARGET}" "${BACKUP}"'
    Pop $0
    nsExec::ExecToLog 'takeown /f "${TARGET}"'
    Pop $0
    nsExec::ExecToLog 'icacls "${TARGET}" /grant ${ADMINS_SID}:F'
    Pop $0
    nsExec::ExecToLog 'cmd /c copy /y "$INSTDIR\metapad.exe" "${TARGET}"'
    Pop $0
  ${EndIf}
!macroend

!macro DoRestore TARGET BACKUP
  ${If} ${FileExists} "${BACKUP}"
    nsExec::ExecToLog 'takeown /f "${TARGET}"'
    Pop $0
    nsExec::ExecToLog 'icacls "${TARGET}" /grant ${ADMINS_SID}:F'
    Pop $0
    nsExec::ExecToLog 'cmd /c copy /y "${BACKUP}" "${TARGET}"'
    Pop $0
  ${EndIf}
!macroend

;--------------------------------
; Mode selection page

Function .onInit
  StrCpy $Mode "IFEO"
FunctionEnd

Function ModePageCreate
  !insertmacro MUI_HEADER_TEXT "Notepad replacement mode" "Choose how Metapad takes over from Windows Notepad."

  nsDialogs::Create 1018
  Pop $0

  ${NSD_CreateLabel} 0 0 100% 24u "Select how Metapad should replace Notepad. The redirect method is recommended: it does not modify any Windows system files and is cleanly reversible."
  Pop $0

  ${NSD_CreateRadioButton} 0 30u 100% 12u "Registry redirect (recommended) - leaves notepad.exe untouched"
  Pop $RadioIFEO

  ${NSD_CreateRadioButton} 0 44u 100% 12u "Replace notepad.exe - overwrites Windows Notepad (originals backed up)"
  Pop $RadioReplace

  ${NSD_CreateLabel} 0 64u 100% 40u "Replacing notepad.exe requires taking ownership of protected system files and may be reverted by Windows Update or System File Checker. The redirect method avoids both problems and is easy to undo."
  Pop $0

  ${If} $Mode == "REPLACE"
    ${NSD_Check} $RadioReplace
  ${Else}
    ${NSD_Check} $RadioIFEO
  ${EndIf}

  nsDialogs::Show
FunctionEnd

Function ModePageLeave
  ${NSD_GetState} $RadioReplace $0
  ${If} $0 == ${BST_CHECKED}
    StrCpy $Mode "REPLACE"
  ${Else}
    StrCpy $Mode "IFEO"
  ${EndIf}
FunctionEnd

;--------------------------------
; Install

Section "Metapad" SEC_MAIN
  SetRegView 64
  SetOutPath "$INSTDIR"

  File "..\build\metapad.exe"
  File "..\COPYING-LICENSE.txt"
  File "..\README.md"

  WriteRegStr HKLM "Software\Metapad" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "Software\Metapad" "Mode" "$Mode"

  CreateDirectory "$SMPROGRAMS\Metapad"
  CreateShortCut "$SMPROGRAMS\Metapad\Metapad.lnk" "$INSTDIR\metapad.exe"
  CreateShortCut "$SMPROGRAMS\Metapad\Uninstall Metapad.lnk" "$INSTDIR\uninstall.exe"

  ${If} $Mode == "IFEO"
    WriteRegStr HKLM "${IFEO_KEY}" "Debugger" '"$INSTDIR\metapad.exe"'
  ${Else}
    !insertmacro SetSysReal
    CreateDirectory "$INSTDIR\backup"
    !insertmacro DoReplace "$SysReal\notepad.exe" "$INSTDIR\backup\notepad_system32.exe"
    ${If} ${RunningX64}
      !insertmacro DoReplace "$WINDIR\SysWOW64\notepad.exe" "$INSTDIR\backup\notepad_syswow64.exe"
    ${EndIf}
    !insertmacro DoReplace "$WINDIR\notepad.exe" "$INSTDIR\backup\notepad_windir.exe"
  ${EndIf}

  WriteUninstaller "$INSTDIR\uninstall.exe"

  WriteRegStr   HKLM "${UNINST_KEY}" "DisplayName" "Metapad"
  WriteRegStr   HKLM "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\metapad.exe"
  WriteRegStr   HKLM "${UNINST_KEY}" "DisplayVersion" "3.6"
  WriteRegStr   HKLM "${UNINST_KEY}" "Publisher" "Alexander Davidson"
  WriteRegStr   HKLM "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr   HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1

  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  WriteRegDWORD HKLM "${UNINST_KEY}" "EstimatedSize" $0
SectionEnd

;--------------------------------
; Uninstall

Section "Uninstall"
  SetRegView 64
  ReadRegStr $Mode HKLM "Software\Metapad" "Mode"

  ${If} $Mode == "REPLACE"
    !insertmacro SetSysReal
    !insertmacro DoRestore "$SysReal\notepad.exe" "$INSTDIR\backup\notepad_system32.exe"
    ${If} ${RunningX64}
      !insertmacro DoRestore "$WINDIR\SysWOW64\notepad.exe" "$INSTDIR\backup\notepad_syswow64.exe"
    ${EndIf}
    !insertmacro DoRestore "$WINDIR\notepad.exe" "$INSTDIR\backup\notepad_windir.exe"
  ${Else}
    DeleteRegValue HKLM "${IFEO_KEY}" "Debugger"
    DeleteRegKey /ifempty HKLM "${IFEO_KEY}"
  ${EndIf}

  Delete "$SMPROGRAMS\Metapad\Metapad.lnk"
  Delete "$SMPROGRAMS\Metapad\Uninstall Metapad.lnk"
  RMDir "$SMPROGRAMS\Metapad"

  Delete "$INSTDIR\metapad.exe"
  Delete "$INSTDIR\COPYING-LICENSE.txt"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\uninstall.exe"
  RMDir /r "$INSTDIR\backup"
  RMDir "$INSTDIR"

  DeleteRegKey HKLM "${UNINST_KEY}"
  DeleteRegKey HKLM "Software\Metapad"
SectionEnd
