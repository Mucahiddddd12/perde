; Perde Windows installer (NSIS 3, built on Linux by scripts/package.sh).
; Installs the VST3 where FL Studio looks for it, the standalone app, the guide, and an uninstaller.
; Defines: VERSION, SRC (staging folder with Perde.vst3, Perde.exe, KURULUM.txt, NOTICE.txt), OUTFILE.
Unicode true
!include "MUI2.nsh"
!include "x64.nsh"

!ifndef VERSION
  !define VERSION "1.0.0"
!endif
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Perde"

Name "Perde ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES64\Perde"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
BrandingText "Perde Audio"
VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=1055 "ProductName" "Perde"
VIAddVersionKey /LANG=1055 "CompanyName" "Perde Audio"
VIAddVersionKey /LANG=1055 "FileDescription" "Perde kurulumu"
VIAddVersionKey /LANG=1055 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=1055 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=1055 "LegalCopyright" "Perde Audio"

!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "Bu sihirbaz Perde ${VERSION} vokal perde düzeltme eklentisini kuracak.$\r$\n$\r$\nVST3 eklentisi FL Studio'nun taradığı klasöre kurulur:$\r$\nC:\Program Files\Common Files\VST3\Perde.vst3$\r$\n$\r$\nKurulumdan önce FL Studio'yu kapat."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TEXT "Perde kuruldu.$\r$\n$\r$\nFL Studio'da: Options > Manage plugins > Find installed plugins. Ardından Perde'yi vokal kanalının Mixer insert'ine ekle."
!define MUI_FINISHPAGE_SHOWREADME "$INSTDIR\KURULUM.txt"
!define MUI_FINISHPAGE_SHOWREADME_TEXT "Kullanım rehberini aç"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "Turkish"

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "Perde 64 bit Windows 10/11 gerektirir." /SD IDOK
    Abort
  ${EndIf}
  SetRegView 64
  SetShellVarContext all
FunctionEnd

Function un.onInit
  SetRegView 64
  SetShellVarContext all
FunctionEnd

Section "Perde VST3 eklentisi (FL Studio)" SecVST3
  SectionIn RO
  SetOutPath "$COMMONFILES64\VST3"
  File /r "${SRC}/Perde.vst3"
  SetOutPath "$INSTDIR"
  File "${SRC}/KURULUM.txt"
  File "${SRC}/NOTICE.txt"
  WriteUninstaller "$INSTDIR\Kaldir.exe"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "Perde ${VERSION} (VST3)"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "Perde Audio"
  WriteRegStr HKLM "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Kaldir.exe"'
  WriteRegStr HKLM "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\Kaldir.exe" /S'
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
  CreateDirectory "$SMPROGRAMS\Perde"
  CreateShortcut "$SMPROGRAMS\Perde\Kullanım rehberi.lnk" "$INSTDIR\KURULUM.txt"
  CreateShortcut "$SMPROGRAMS\Perde\Perde'yi kaldır.lnk" "$INSTDIR\Kaldir.exe"
SectionEnd

Section "Bağımsız uygulama (mikrofonla deneme)" SecApp
  SetOutPath "$INSTDIR"
  File "${SRC}/Perde.exe"
  CreateShortcut "$SMPROGRAMS\Perde\Perde.lnk" "$INSTDIR\Perde.exe"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecVST3} "FL Studio'da kullanılan VST3 eklentisi (zorunlu)."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecApp} "FL Studio olmadan mikrofonla denemek için Perde.exe."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  RMDir /r "$COMMONFILES64\VST3\Perde.vst3"
  Delete "$INSTDIR\Perde.exe"
  Delete "$INSTDIR\KURULUM.txt"
  Delete "$INSTDIR\NOTICE.txt"
  Delete "$INSTDIR\Kaldir.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\Perde\Perde.lnk"
  Delete "$SMPROGRAMS\Perde\Kullanım rehberi.lnk"
  Delete "$SMPROGRAMS\Perde\Perde'yi kaldır.lnk"
  RMDir "$SMPROGRAMS\Perde"
  DeleteRegKey HKLM "${UNINST_KEY}"
SectionEnd
