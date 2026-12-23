; GemPlayer Windows Installer (NSIS)
; Packages the self-contained deploy folder (exe + libmpv + Qt DLLs)

!include "MUI2.nsh"

; Version (override from CI: makensis -DGEMPLAYER_VERSION=<ver>)
!ifndef GEMPLAYER_VERSION
  !define GEMPLAYER_VERSION "0.3.1"
!endif

; General
Name "GemPlayer"
OutFile "..\..\build\GemPlayer-Setup.exe"
InstallDir "$LOCALAPPDATA\GemPlayer"
InstallDirRegKey HKCU "Software\GemPlayer" "InstallDir"
RequestExecutionLevel user

; Interface
!define MUI_ABORTWARNING
!define MUI_ICON "..\..\assets\gem-player.ico"
!define MUI_UNICON "..\..\assets\gem-player.ico"

; Pages
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

; Language
!insertmacro MUI_LANGUAGE "English"

; Installation
Section "Install"
  ; Copy all files from deploy folder
  SetOutPath "$INSTDIR"
  File /r "..\..\build\deploy\*.*"

  ; Write registry key for uninstaller
  WriteRegStr HKCU "Software\GemPlayer" "InstallDir" "$INSTDIR"

  ; Create start menu shortcut
  CreateShortcut "$SMPROGRAMS\GemPlayer.lnk" "$INSTDIR\GemPlayer.exe"
  CreateShortcut "$SMPROGRAMS\Uninstall GemPlayer.lnk" "$INSTDIR\Uninstall.exe"

  ; Create desktop shortcut
  CreateShortcut "$DESKTOP\GemPlayer.lnk" "$INSTDIR\GemPlayer.exe"

  ; Write uninstaller
  WriteUninstaller "$INSTDIR\Uninstall.exe"

  ; Add to Add/Remove Programs
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GemPlayer" "DisplayName" "GemPlayer"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GemPlayer" "UninstallString" "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GemPlayer" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GemPlayer" "DisplayIcon" "$INSTDIR\GemPlayer.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GemPlayer" "Publisher" "each8250"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GemPlayer" "DisplayVersion" "${GEMPLAYER_VERSION}"
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GemPlayer" "NoModify" 1
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GemPlayer" "NoRepair" 1
SectionEnd

; Uninstallation
Section "Uninstall"
  ; Remove files
  RMDir /r "$INSTDIR"

  ; Remove shortcuts
  Delete "$SMPROGRAMS\GemPlayer.lnk"
  Delete "$SMPROGRAMS\Uninstall GemPlayer.lnk"
  Delete "$DESKTOP\GemPlayer.lnk"

  ; Remove registry keys
  DeleteRegKey HKCU "Software\GemPlayer"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GemPlayer"
SectionEnd
