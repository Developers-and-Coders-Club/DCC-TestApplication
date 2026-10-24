; DCC Exam - NSIS Installer Script
; Build: makensis installer.nsi (run on Windows or via Wine)
; Output: dcc-exam-setup.exe

!include "MUI2.nsh"
!include "LogicLib.nsh"

; ------------------------------------------------------------------------------
; Metadata
; ------------------------------------------------------------------------------
Name "DCC Exam"
OutFile "dcc-exam-setup.exe"
InstallDir "$LOCALAPPDATA\DCC Exam"
RequestExecutionLevel user
InstallDirRegKey HKCU "Software\DCC Exam" ""

; Version
!define VERSION "1.0.0"
!define PUBLISHER "DCC Team"
!define WEBSITE "https://github.com/your-repo/dcc-exam"
VIProductVersion "${VERSION}"
VIAddVersionKey "ProductName" "DCC Exam"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "LegalCopyright" "Copyright © 2024 ${PUBLISHER}"
VIAddVersionKey "FileDescription" "Offline Test-Taking Application"
VIAddVersionKey "FileVersion" "${VERSION}"

; ------------------------------------------------------------------------------
; Modern UI Pages
; ------------------------------------------------------------------------------
!define MUI_ABORTWARNING
!define MUI_ICON "${NSISDIR}\Contrib\Graphics\Icons\modern-install.ico"
!define MUI_UNICON "${NSISDIR}\Contrib\Graphics\Icons\modern-uninstall.ico"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${NSISDIR}\License.rtf"  ; Replace with your LICENSE.rtf if you have one
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\dcc-exam.exe"
!define MUI_FINISHPAGE_RUN_NOTCHECKED
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_WELCOME
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_UNPAGE_FINISH

!insertmacro MUI_LANGUAGE "English"

; ------------------------------------------------------------------------------
; Sections
; ------------------------------------------------------------------------------
Section "Main" SecMain
    SectionIn RO

    SetOutPath "$INSTDIR"

    ; Copy all files from PyInstaller output (dist/dcc-exam/)
    ; NOTE: Run pyinstaller first, then copy dist/dcc-exam/* to this script's directory
    ; or adjust File path below to point to your build output
    File /r "dist\dcc-exam\*"

    ; Start Menu shortcuts
    CreateDirectory "$SMPROGRAMS\DCC Exam"
    CreateShortcut "$SMPROGRAMS\DCC Exam\DCC Exam.lnk" "$INSTDIR\dcc-exam.exe"
    CreateShortcut "$SMPROGRAMS\DCC Exam\Uninstall.lnk" "$INSTDIR\uninstall.exe"

    ; Desktop shortcut (optional, user choice via custom page later)
    ; CreateShortcut "$DESKTOP\DCC Exam.lnk" "$INSTDIR\dcc-exam.exe"

    ; Uninstaller
    WriteUninstaller "$INSTDIR\uninstall.exe"

    ; Registry for uninstall info
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DCC Exam" \
        "DisplayName" "DCC Exam"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DCC Exam" \
        "UninstallString" "$INSTDIR\uninstall.exe"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DCC Exam" \
        "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DCC Exam" \
        "Publisher" "${PUBLISHER}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DCC Exam" \
        "URLInfoAbout" "${WEBSITE}"
    WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DCC Exam" \
        "NoModify" 1
    WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DCC Exam" \
        "NoRepair" 1
SectionEnd

; ------------------------------------------------------------------------------
; Uninstall Section
; ------------------------------------------------------------------------------
Section "Uninstall"
    ; Remove Start Menu folder
    Delete "$SMPROGRAMS\DCC Exam\*.*"
    RMDir "$SMPROGRAMS\DCC Exam"

    ; Remove Desktop shortcut (if created)
    Delete "$DESKTOP\DCC Exam.lnk"

    ; Remove installed files
    Delete "$INSTDIR\*.*"
    RMDir /r "$INSTDIR"

    ; Remove registry keys
    DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DCC Exam"
    DeleteRegKey HKCU "Software\DCC Exam"
SectionEnd

; ------------------------------------------------------------------------------
; Custom Functions (optional enhancements)
; ------------------------------------------------------------------------------
Function .onInit
    ; Check if already running
    !insertmacro LogicLib.nsh
    ${If} ${RunningX64}
        ; 64-bit OS - OK
    ${Else}
        MessageBox MB_ICONSTOP "This installer requires a 64-bit version of Windows."
        Abort
    ${EndIf}
FunctionEnd

Function un.onUninstallSuccess
    HideWindow
    MessageBox MB_OK "DCC Exam has been successfully uninstalled."
FunctionEnd