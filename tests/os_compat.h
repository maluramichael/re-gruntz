#pragma once
// Die Win32-Aufrufe, die die Testfälle nebenbei brauchen (Sleep, Ordner anlegen, rohe Sockets), unter macOS mit
// denselben Namen. Unter Windows sind es die echten Aufrufe. Nur für tests/, der Spielcode kennt das nicht.
#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>

#include <direct.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <climits>
#include <cstdlib>
#include <string>
#include <thread>

using SOCKET = int;
constexpr int WSAEWOULDBLOCK = EWOULDBLOCK;
inline int WSAGetLastError() {
    return errno;
}
struct WSADATA {};
inline int WSAStartup(int, WSADATA*) {
    return 0;
}
inline int WSACleanup() {
    return 0;
}
inline int MAKEWORD(int, int) {
    return 0;
}
inline int closesocket(SOCKET s) {
    return close(s);
}
// Rohe Sockets lesen und schreiben nicht blockierend; ioctlsocket(s, FIONBIO, &on) wie unter Winsock.
constexpr int FIONBIO = 1;
inline int ioctlsocket(SOCKET s, int, unsigned long* on) {
    const int flags = fcntl(s, F_GETFL, 0);
    return fcntl(s, F_SETFL, *on ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK));
}
using u_long = unsigned long;

inline void Sleep(unsigned ms) {
    if (ms == 0)
        std::this_thread::yield();
    else
        usleep(ms * 1000);
}
inline int timeBeginPeriod(unsigned) {
    return 0;
}
inline int timeEndPeriod(unsigned) {
    return 0;
}
// NOLINTNEXTLINE(readability-identifier-naming): the name of the Windows call
inline int _putenv_s(const char* name, const char* value) {
    return setenv(name, value, 1);
}
inline int _mkdir(const char* path) {
    return mkdir(path, 0755);
}
#endif
