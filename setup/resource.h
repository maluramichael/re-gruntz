// Ressourcen-IDs von re-gruntz-setup.exe, gemeinsam für setup.rc und setup.cpp
#define IDD_SETUP 100
#define IDC_GAME 1001
#define IDC_BROWSE 1002
#define IDC_STATUS 1003
#define IDC_TARGET 1004
#define IDC_DESKTOP 1005
#define IDC_UNINSTALL 1006
// gruntz.exe als Payload (payload-<config>.rc, von setup/CMakeLists.txt erzeugt), installiert als re-gruntz.exe
#define IDR_PAYLOAD 2000
// re-gruntz-launcher.exe (launcher/, docs/launcher.md)
#define IDR_LAUNCHER 2001
// LICENSE, NOTICE, THIRD_PARTY.md und die Lizenz der Schrift, installiert als .txt
#define IDR_LICENSE 2002
#define IDR_NOTICE 2003
#define IDR_THIRD_PARTY 2004
// 2005: SIL Open Font License of Archivo, the font inside the launcher (kFontLicense in setup.cpp)
