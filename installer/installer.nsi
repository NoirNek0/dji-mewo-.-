; DJI Osmo Action Player — NSIS Installer Script
; Build: cd installer && makensis installer.nsi
; Requires: build/deploy/ populated by windeployqt (cmake --build build --config Release)

!define APP_NAME     "DJI Osmo Action Player"
!define APP_EXE      "DjiOsmoPlayer.exe"
!define APP_VERSION  "1.0.0"
!define PUBLISHER    "DJI Tools"
!define INSTALL_DIR  "$PROGRAMFILES64\DJI Osmo Player"
!define DEPLOY_DIR   "..\build\deploy"
!define REG_KEY      "Software\Microsoft\Windows\CurrentVersion\Uninstall\DJIOsmoPlayer"

Name "${APP_NAME}"
OutFile "..\build\DJI_Osmo_Action_Player_${APP_VERSION}_Setup.exe"
InstallDir "${INSTALL_DIR}"
InstallDirRegKey HKLM "${REG_KEY}" "InstallLocation"
RequestExecutionLevel admin
SetCompressor /SOLID lzma

; Modern UI
!include "MUI2.nsh"

!define MUI_ICON   "..\resources\app.ico"
!define MUI_UNICON "..\resources\app.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP_NOSTRETCH
!define MUI_ABORTWARNING

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "SimpChinese"
!insertmacro MUI_LANGUAGE "English"

; ── Install Section ───────────────────────────────────────────────────────────
Section "MainSection" SEC_MAIN
    SetOutPath "$INSTDIR"
    File /r "${DEPLOY_DIR}\*.*"

    ; Desktop shortcut
    CreateShortcut \
        "$DESKTOP\${APP_NAME}.lnk" \
        "$INSTDIR\${APP_EXE}" \
        "" \
        "$INSTDIR\${APP_EXE}" 0

    ; Start Menu shortcuts
    CreateDirectory "$SMPROGRAMS\DJI Osmo Player"
    CreateShortcut \
        "$SMPROGRAMS\DJI Osmo Player\${APP_NAME}.lnk" \
        "$INSTDIR\${APP_EXE}" \
        "" \
        "$INSTDIR\${APP_EXE}" 0
    CreateShortcut \
        "$SMPROGRAMS\DJI Osmo Player\Uninstall.lnk" \
        "$INSTDIR\Uninstall.exe"

    ; Write uninstaller
    WriteUninstaller "$INSTDIR\Uninstall.exe"

    ; Add/Remove Programs registry entry
    WriteRegStr   HKLM "${REG_KEY}" "DisplayName"      "${APP_NAME}"
    WriteRegStr   HKLM "${REG_KEY}" "DisplayVersion"   "${APP_VERSION}"
    WriteRegStr   HKLM "${REG_KEY}" "Publisher"        "${PUBLISHER}"
    WriteRegStr   HKLM "${REG_KEY}" "InstallLocation"  "$INSTDIR"
    WriteRegStr   HKLM "${REG_KEY}" "UninstallString"  '"$INSTDIR\Uninstall.exe"'
    WriteRegStr   HKLM "${REG_KEY}" "DisplayIcon"      "$INSTDIR\${APP_EXE}"
    WriteRegDWORD HKLM "${REG_KEY}" "NoModify"         1
    WriteRegDWORD HKLM "${REG_KEY}" "NoRepair"         1
SectionEnd

; ── Uninstall Section ─────────────────────────────────────────────────────────
Section "Uninstall"
    ; Remove installed files
    RMDir /r "$INSTDIR"

    ; Remove shortcuts
    Delete "$DESKTOP\${APP_NAME}.lnk"
    Delete "$SMPROGRAMS\DJI Osmo Player\${APP_NAME}.lnk"
    Delete "$SMPROGRAMS\DJI Osmo Player\Uninstall.lnk"
    RMDir  "$SMPROGRAMS\DJI Osmo Player"

    ; Remove registry entry
    DeleteRegKey HKLM "${REG_KEY}"
SectionEnd
