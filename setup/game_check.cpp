#include "game_check.h"

#ifdef _WIN32
#include <windows.h>
#include <wincrypt.h>
#else
#include <CommonCrypto/CommonDigest.h>
#include <sys/stat.h>

#include <cstdio>

#include "re/launcher/canvas.h"  // append_utf8
#endif

// SDK 7.1A blendet CALG_SHA_256 bei _WIN32_WINNT=0x0501 aus (gilt dort erst ab XP SP3). Der Anbieter PROV_RSA_AES
// kann SHA256 ab XP SP3, der Mindestversion des Projekts. ALG_SID_SHA_256 = 12 laut wincrypt.h.
#if defined(_WIN32) && !defined(CALG_SHA_256)
#define CALG_SHA_256 (ALG_CLASS_HASH | ALG_TYPE_ANY | 12)
#endif

namespace gruntz::setup {
namespace {

// Bekannte Fassungen, Hashes gemessen am 05.12.2026 mit sha256sum:
// - 1.00: CD (Gruntz.iso, GAME/GRUNTZ.EXE und DATA/GRUNTZ.REZ, mit 7z gelesen).
// - 1.01: Patch 1_Gruntz101-eng (Gruntz.exe, dazu GRUNTZ.ZZZ), REZ unverändert von der CD.
// Weitere Fassungen (z. B. andere Sprachen) kommen hinzu, sobald jemand seine Hashes aus dem Setup-Fenster schickt.
struct KnownVersion {
    const wchar_t* name;
    const char* exe_sha256;
    const char* rez_sha256;
};
const KnownVersion kKnown[] = {
    {L"1.00", "6e319f07e683008e797e247d2178a306067e8a021b6f130bd517839115868bb7",
     "f5ec3c77c94c7af08cfa4ef0fffc7c42ae7578c707d25af1daa40731d2d76d92"},
    {L"1.01", "ef636e84cd547efe3e835811aefa6cd20964dadb9c2b427aa13860e52b2228d4",
     "f5ec3c77c94c7af08cfa4ef0fffc7c42ae7578c707d25af1daa40731d2d76d92"},
};

// Was die Engine braucht (GameData: REZ Pflicht, VRZ für die Stimmen). Gruntz.exe nur für den Hash.
const wchar_t* const kRequired[] = {L"GRUNTZ.REZ", L"GRUNTZ.VRZ"};

#ifndef _WIN32
// The names in here are Windows paths.
std::string native(const std::wstring& path) {
    std::string out;
    for (const wchar_t c : path) re::launcher::ui::append_utf8(&out, static_cast<uint32_t>(c == L'\\' ? L'/' : c));
    return out;
}
#endif

bool is_file(const std::wstring& path) {
#ifdef _WIN32
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st = {};
    return stat(native(path).c_str(), &st) == 0 && S_ISREG(st.st_mode);
#endif
}

std::wstring join(std::wstring dir, const wchar_t* rel) {
    if (!dir.empty() && dir.back() != L'\\' && dir.back() != L'/') dir += L'\\';
    return dir + rel;
}

}  // namespace

#ifdef _WIN32
std::string sha256_file(const std::wstring& path) {
    std::string hex;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return hex;
    HCRYPTPROV prov = 0;
    HCRYPTHASH hash = 0;
    bool ok = CryptAcquireContextW(&prov, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT) &&
              CryptCreateHash(prov, CALG_SHA_256, 0, 0, &hash);
    static BYTE buf[1 << 16];
    DWORD got = 0;
    while (ok && ReadFile(f, buf, sizeof(buf), &got, nullptr) && got > 0) ok = CryptHashData(hash, buf, got, 0) != 0;
    BYTE digest[32];
    DWORD len = sizeof(digest);
    if (ok && CryptGetHashParam(hash, HP_HASHVAL, digest, &len, 0) && len == sizeof(digest)) {
        static const char kHex[] = "0123456789abcdef";
        for (BYTE b : digest) hex += kHex[b >> 4], hex += kHex[b & 15];
    }
    if (hash) CryptDestroyHash(hash);
    if (prov) CryptReleaseContext(prov, 0);
    CloseHandle(f);
    return hex;
}
#else
std::string sha256_file(const std::wstring& path) {
    FILE* f = std::fopen(native(path).c_str(), "rb");
    if (!f) return std::string();
    CC_SHA256_CTX hash;
    CC_SHA256_Init(&hash);
    static unsigned char buf[1 << 16];
    size_t got = 0;
    do {
        got = std::fread(buf, 1, sizeof(buf), f);
        CC_SHA256_Update(&hash, buf, static_cast<CC_LONG>(got));
    } while (got == sizeof(buf));
    std::fclose(f);
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256_Final(digest, &hash);
    std::string hex;
    for (const unsigned char b : digest) hex += "0123456789abcdef"[b >> 4], hex += "0123456789abcdef"[b & 15];
    return hex;
}
#endif

FolderCheck check_game_dir(const std::wstring& dir) {
    FolderCheck c;
    if (dir.empty()) return c;
    for (const wchar_t* rel : kRequired) {
        if (!is_file(join(dir, rel))) {
            c.missing = rel;
            return c;
        }
    }
    c.exe_sha256 = sha256_file(join(dir, L"Gruntz.exe"));
    c.rez_sha256 = sha256_file(join(dir, kRequired[0]));
    c.state = FolderState::Unknown;
    for (const KnownVersion& k : kKnown) {
        if (c.exe_sha256 == k.exe_sha256 && c.rez_sha256 == k.rez_sha256) {
            c.state = FolderState::Known;
            c.version = k.name;
        }
    }
    return c;
}

#ifdef _WIN32
std::wstring find_movie_source(const std::vector<std::wstring>& roots, bool search_cd_drives) {
    std::vector<std::wstring> places = roots;
    if (search_cd_drives) {
        const DWORD drives = GetLogicalDrives();
        for (int i = 0; i < 26; ++i) {
            if (!(drives & (1u << i))) continue;
            const std::wstring root = std::wstring(1, wchar_t(L'A' + i)) + L":\\";
            if (GetDriveTypeW(root.c_str()) == DRIVE_CDROM) places.push_back(root.substr(0, 2));
        }
    }
    for (const wchar_t* name : {L"GRUNTZ.FEC", L"GRUNTZLO.FEC"})
        for (const std::wstring& p : places) {
            const std::wstring f = p + L"\\MOVIEZ\\" + name;
            const DWORD a = GetFileAttributesW(f.c_str());
            if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) return f;
        }
    return L"";
}
#endif

}  // namespace gruntz::setup
