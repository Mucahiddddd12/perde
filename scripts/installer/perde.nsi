; Perde Windows installer (NSIS 3). Built by scripts/package_windows.ps1 (CI, native MSVC build)
; or scripts/package.sh (Linux cross-build). Read as UTF-8: makensis -INPUTCHARSET UTF8.
; Installs only what FL Studio needs: the VST3 into the folder FL Studio scans
; (C:\Program Files\Common Files\VST3), plus the Turkish guide and an uninstaller.
; The standalone app is not installed: in 1.0.0 it was mistaken for the plugin.
; Output name: Perde-<version>-Kurulum.exe ("kurulum" = setup), so it cannot be mistaken for the plugin.
; Defines: VERSION, SRC (staging folder with Perde.vst3, KURULUM.txt, NOTICE.txt), OUTFILE.
Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!include "LogicLib.nsh"

!ifndef VERSION
  !error "VERSION is not defined"
!endif
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Perde"
!define VST3_DIR "$COMMONFILES64\VST3"
!define VST3_DLL "${VST3_DIR}\Perde.vst3\Contents\x86_64-win\Perde.vst3"

Name "Perde ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES64\Perde"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
BrandingText "Perde Audio"
ShowInstDetails show
VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=1055 "ProductName" "Perde"
VIAddVersionKey /LANG=1055 "CompanyName" "Perde Audio"
VIAddVersionKey /LANG=1055 "FileDescription" "Perde VST3 kurulumu"
VIAddVersionKey /LANG=1055 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=1055 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=1055 "LegalCopyright" "Perde Audio"

!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "Perde ${VERSION} kurulumu"
!define MUI_WELCOMEPAGE_TEXT "Bu sihirbaz Perde vokal perde düzeltme eklentisini (VST3) FL Studio'nun taradığı klasöre kurar:$\r$\n$\r$\nC:\Program Files\Common Files\VST3\Perde.vst3$\r$\n$\r$\nDevam etmeden önce FL Studio'yu kapat."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "Perde kuruldu"
!define MUI_FINISHPAGE_TEXT "Eklenti şuraya kuruldu:$\r$\nC:\Program Files\Common Files\VST3\Perde.vst3$\r$\n$\r$\nFL Studio'da:$\r$\n1. Options > Manage plugins > Find installed plugins$\r$\n2. Listede Perde'nin yanındaki yıldıza bas (favorilere ekle). FL Studio, Mixer menüsünde yalnızca favori eklentileri gösterir.$\r$\n3. Vokal kanalının Mixer insert'ine Perde'yi ekle."
!define MUI_FINISHPAGE_TEXT_LARGE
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

Section "Perde VST3" SecVST3
  SectionIn RO
  ; 1.0.0 leftovers: the standalone app was mistaken for the plugin, so remove it.
  Delete "$INSTDIR\Perde.exe"
  Delete "$SMPROGRAMS\Perde\Perde.lnk"

  ; Replace any previous copy of the plugin completely.
  RMDir /r "${VST3_DIR}\Perde.vst3"
  SetOutPath "${VST3_DIR}"
  File /r "${SRC}\Perde.vst3"
  ${IfNot} ${FileExists} "${VST3_DLL}"
    MessageBox MB_ICONSTOP "Perde.vst3 şu klasöre yazılamadı:$\r$\n${VST3_DIR}$\r$\n$\r$\nKurulumu sağ tıklayıp 'Yönetici olarak çalıştır' ile tekrar dene. Windows Güvenliği'nde Denetimli klasör erişimi açıksa, kurulum için geçici olarak kapat." /SD IDOK
    Abort
  ${EndIf}
  DetailPrint "VST3 kuruldu: ${VST3_DIR}\Perde.vst3"

  SetOutPath "$INSTDIR"
  File "${SRC}\KURULUM.txt"
  File "${SRC}\NOTICE.txt"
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

Section "Uninstall"
  RMDir /r "${VST3_DIR}\Perde.vst3"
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
