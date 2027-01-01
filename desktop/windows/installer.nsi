Target amd64-unicode
RequestExecutionLevel user
ManifestSupportedOS Win10
ManifestDPIAware true
SetCompressor /SOLID lzma
SetDateSave off
Name "Panedrift"
BrandingText "Panedrift"
OutFile "..\..\build\windows\Panedrift-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\Panedrift"
VIProductVersion "0.1.0.0"
VIAddVersionKey "ProductName" "Panedrift"
VIAddVersionKey "FileDescription" "Panedrift setup"
VIAddVersionKey "FileVersion" "0.1.0"
VIAddVersionKey "LegalCopyright" "Panedrift"

!ifdef SIGN
    !define SIGNCMD 'signtool.exe sign /a /fd SHA256 /tr http://timestamp.digicert.com /td SHA256'
    !uninstfinalize '${SIGNCMD} "%1"' = 0
    !finalize '${SIGNCMD} "%1"' = 0
!endif

!include MUI2.nsh
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Panedrift"
!define MUI_ICON "..\assets\panedrift.ico"
!define MUI_UNICON "..\assets\panedrift.ico"
!define MUI_WELCOMEPAGE_TITLE "Install Panedrift"
!define MUI_WELCOMEPAGE_TEXT "Snap windows into your own layouts.$\r$\n$\r$\nSetup installs Panedrift for your Windows account only."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\Panedrift.exe"
!define MUI_FINISHPAGE_TEXT "Open Panedrift from the Start menu or the notification area to edit your layouts."
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

!macro RequireClosed
    check:
    FindWindow $0 "Panedrift.Window"
    StrCmp $0 0 closed
    MessageBox MB_RETRYCANCEL|MB_ICONINFORMATION "Right-click the Panedrift tray icon and choose Quit Panedrift, then retry." /SD IDCANCEL IDRETRY check
    SetErrorLevel 1
    Abort
    closed:
!macroend

Function .onInit
    !insertmacro RequireClosed
FunctionEnd

Function un.onInit
    !insertmacro RequireClosed
FunctionEnd

Section "Panedrift"
    SetShellVarContext current
    SetOutPath "$INSTDIR"
    File "..\..\build\windows\Panedrift.exe"
    File "..\..\site\public\fonts\geist-license.txt"
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    CreateShortcut "$SMPROGRAMS\Panedrift.lnk" "$INSTDIR\Panedrift.exe"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayName" "Panedrift"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "Publisher" "Panedrift"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayVersion" "0.1.0"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\Panedrift.exe"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "${UNINSTALL_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
    WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
    SetShellVarContext current
    Delete "$SMPROGRAMS\Panedrift.lnk"
    Delete "$INSTDIR\Panedrift.exe"
    Delete "$INSTDIR\geist-license.txt"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
    DeleteRegKey HKCU "${UNINSTALL_KEY}"
    DeleteRegKey /ifempty HKCU "Software\Panedrift"
SectionEnd
