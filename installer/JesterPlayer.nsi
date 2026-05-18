Unicode True
RequestExecutionLevel user

!include "MUI2.nsh"

!define APP_NAME "JesterPlayer"
!define APP_EXE "JesterPlayer.exe"
!define APP_VERSION "0.3.0"
!define APP_PUBLISHER "Jesterace"

Name "${APP_NAME}"
OutFile "..\dist\JesterPlayer-Setup.exe"
InstallDir "$LOCALAPPDATA\JesterPlayer"
InstallDirRegKey HKCU "Software\JesterPlayer" "InstallDir"

!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Launch JesterPlayer"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Section "JesterPlayer" SEC_MAIN
    SectionIn RO

    SetOutPath "$INSTDIR"

    ; Copy the whole deployed Qt app folder.
    File /r "..\dist\JesterPlayer\*.*"

    WriteRegStr HKCU "Software\JesterPlayer" "InstallDir" "$INSTDIR"

    WriteUninstaller "$INSTDIR\Uninstall.exe"

    CreateDirectory "$SMPROGRAMS\JesterPlayer"
    CreateShortcut "$SMPROGRAMS\JesterPlayer\JesterPlayer.lnk" "$INSTDIR\${APP_EXE}"
    CreateShortcut "$SMPROGRAMS\JesterPlayer\Uninstall JesterPlayer.lnk" "$INSTDIR\Uninstall.exe"

    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\JesterPlayer" "DisplayName" "${APP_NAME}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\JesterPlayer" "DisplayVersion" "${APP_VERSION}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\JesterPlayer" "Publisher" "${APP_PUBLISHER}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\JesterPlayer" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\JesterPlayer" "DisplayIcon" "$INSTDIR\${APP_EXE}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\JesterPlayer" "UninstallString" "$\"$INSTDIR\Uninstall.exe$\""
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\JesterPlayer" "QuietUninstallString" "$\"$INSTDIR\Uninstall.exe$\" /S"
    WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\JesterPlayer" "NoModify" 1
    WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\JesterPlayer" "NoRepair" 1
SectionEnd

Section "Desktop shortcut" SEC_DESKTOP
    CreateShortcut "$DESKTOP\JesterPlayer.lnk" "$INSTDIR\${APP_EXE}"
SectionEnd

Section "Uninstall"
    Delete "$SMPROGRAMS\JesterPlayer\JesterPlayer.lnk"
    Delete "$SMPROGRAMS\JesterPlayer\Uninstall JesterPlayer.lnk"
    RMDir "$SMPROGRAMS\JesterPlayer"

    Delete "$DESKTOP\JesterPlayer.lnk"

    DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\JesterPlayer"
    DeleteRegKey /ifempty HKCU "Software\JesterPlayer"

    ; Remove installed app files only.
    RMDir /r "$INSTDIR"
SectionEnd