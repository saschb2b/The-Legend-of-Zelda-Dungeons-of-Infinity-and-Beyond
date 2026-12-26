; Installs the game for the one who opens this and starts it. There is nothing to choose, and nobody has to be an administrator. Another Setup over
; an installed game replaces the program and leaves everything else as it is. platforms/build.py gives FILES, a folder with the program and its
; licences, VERSION as 3.0.0-beta.2 and NUMBERS as 3.0.0.2. With /S nobody sees anything, and the game is not started.
!include MUI2.nsh
!include LogicLib.nsh
!define TITLE "Dungeons of Infinity and Beyond"
!define PROGRAM "${TITLE}.exe"
!define LINK "${TITLE}.lnk"
!define ENTRY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${TITLE}" ; the game keeps DisplayVersion right when it brings itself up to date

Unicode true
Name "${TITLE}"
OutFile /out/result
InstallDir "$LOCALAPPDATA\Programs\${TITLE}"
InstallDirRegKey HKCU "${ENTRY}" InstallLocation ; somebody has chosen another one with /D=FOLDER before
RequestExecutionLevel user
ManifestDPIAware true
SetCompressor /SOLID lzma
SetDateSave off
AutoCloseWindow true
ShowInstDetails nevershow
ShowUninstDetails nevershow
BrandingText "${VERSION}"
VIProductVersion ${NUMBERS}
VIFileVersion ${NUMBERS}
VIAddVersionKey ProductName "${TITLE}"
VIAddVersionKey FileDescription "${TITLE}"
VIAddVersionKey ProductVersion ${VERSION}
VIAddVersionKey FileVersion ${VERSION}
VIAddVersionKey LegalCopyright "GNU General Public License, version 3. The game belongs to Justin Bohemier."

!define MUI_ICON beyond.ico
!define MUI_UNICON beyond.ico
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE English

; Nobody can replace or delete a program that runs. The game has this mutex from its start to its end, and its file is free a moment later. Whoever
; sees the window can close the game or press Cancel. With /S it is over after a minute.
!macro WAIT un
Function ${un}wait
  GetDlgItem $1 $HWNDPARENT 2
  StrCpy $2 0
  ${Do}
    System::Call 'kernel32::OpenMutexW(i 0x100000, i 0, w "DungeonsOfInfinityAndBeyond") p .r0'
    ${If} $0 P<> 0
      System::Call 'kernel32::CloseHandle(p r0)'
    ${ElseIfNot} ${FileExists} "$INSTDIR\${PROGRAM}"
      ${Break}
    ${Else}
      ClearErrors
      FileOpen $0 "$INSTDIR\${PROGRAM}" a
      ${IfNot} ${Errors}
        FileClose $0
        ${Break}
      ${EndIf}
    ${EndIf}
    ${If} $2 = 0
      DetailPrint "The game is still open. As soon as you have closed it, this goes on."
      EnableWindow $1 1
    ${ElseIf} $2 = 240
    ${AndIf} ${Silent}
      SetErrorLevel 2
      Quit
    ${EndIf}
    IntOp $2 $2 + 1
    Sleep 250
  ${Loop}
  EnableWindow $1 0
FunctionEnd
!macroend
!insertmacro WAIT ""
!insertmacro WAIT un.

Section -game game
  SetDetailsPrint textonly
  Call wait
  DetailPrint "The game starts by itself in a moment."
  SetDetailsPrint none
  SetOutPath $INSTDIR
  ${IfNot} ${FileExists} "$INSTDIR\${PROGRAM}" ; whoever has deleted this link once does not want it back
    CreateShortcut "$DESKTOP\${LINK}" "$INSTDIR\${PROGRAM}"
  ${EndIf}
  File "${FILES}/${PROGRAM}"
  File "${FILES}/LICENSE.txt"
  CreateShortcut "$SMPROGRAMS\${LINK}" "$INSTDIR\${PROGRAM}"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  SectionGetSize ${game} $0
  WriteRegStr HKCU "${ENTRY}" DisplayName "${TITLE}"
  WriteRegStr HKCU "${ENTRY}" DisplayVersion ${VERSION}
  WriteRegStr HKCU "${ENTRY}" DisplayIcon "$INSTDIR\${PROGRAM}"
  WriteRegStr HKCU "${ENTRY}" Publisher saschb2b
  WriteRegStr HKCU "${ENTRY}" URLInfoAbout "https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond"
  WriteRegStr HKCU "${ENTRY}" InstallLocation $INSTDIR
  WriteRegStr HKCU "${ENTRY}" UninstallString '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${ENTRY}" QuietUninstallString '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKCU "${ENTRY}" EstimatedSize $0
  WriteRegDWORD HKCU "${ENTRY}" NoModify 1
  WriteRegDWORD HKCU "${ENTRY}" NoRepair 1
SectionEnd

Function .onInstSuccess
  ${IfNot} ${Silent}
    Exec '"$INSTDIR\${PROGRAM}"'
  ${EndIf}
FunctionEnd

Var saves

Function un.onInit
  MessageBox MB_YESNOCANCEL|MB_ICONQUESTION|MB_DEFBUTTON2 "Do you also want to delete your saved adventures and the original game that was loaded?" /SD IDNO \
      IDYES delete IDNO keep
  Quit
  delete:
  StrCpy $saves deleted
  keep:
FunctionEnd

; What lies beside the program belongs to the game if the player has put a folder savedata there. But with /D=FOLDER it can also be a folder with other
; things: so everything goes by its whole name, and the saves only if nothing else is left.
!macro DELETE_KEPT NAME
  Delete "$INSTDIR\${NAME}"
  Delete "$INSTDIR\${NAME}.new"
!macroend
Function un.delete_kept
  !insertmacro DELETE_KEPT zeldadoi.port
  !insertmacro DELETE_KEPT data_r.cache
  !insertmacro DELETE_KEPT data_d.cache
  Delete "$INSTDIR\zeldadoi.zip"
  Delete "$INSTDIR\log.txt"
  Delete "$INSTDIR\log-before.txt"
  Delete "$INSTDIR\beyond.lock" ; after a power cut
  ${IfNot} ${FileExists} "$INSTDIR\savedata\*.*"
    Return
  ${EndIf}
  FindFirst $0 $1 "$INSTDIR\*.*"
  ${DoWhile} $1 != ""
    ${If} $1 != "."
    ${AndIf} $1 != ".."
    ${AndIf} $1 != "savedata"
      FindClose $0
      MessageBox MB_OK|MB_ICONINFORMATION "There are other things in $INSTDIR, so the folder savedata is still there. Please delete it yourself if it belongs to this game." /SD IDOK
      Return
    ${EndIf}
    FindNext $0 $1
  ${Loop}
  FindClose $0
  RMDir /r "$INSTDIR\savedata"
FunctionEnd

Section Uninstall
  SetDetailsPrint textonly
  Call un.wait
  SetDetailsPrint none
  SetOutPath $TEMP ; Windows keeps a folder as long as a program stands in it
  Delete "$INSTDIR\${PROGRAM}"
  Delete "$INSTDIR\${PROGRAM}.*" ; what the game leaves when it brings itself up to date
  Delete "$INSTDIR\LICENSE.txt"
  Delete "$INSTDIR\Uninstall.exe"
  ${If} $saves == deleted
    RMDir /r "$APPDATA\${TITLE}"
    Call un.delete_kept
  ${EndIf}
  RMDir $INSTDIR
  Delete "$SMPROGRAMS\${LINK}"
  Delete "$DESKTOP\${LINK}"
  DeleteRegKey HKCU "${ENTRY}"
SectionEnd
