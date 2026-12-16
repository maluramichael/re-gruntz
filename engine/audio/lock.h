#pragma once
// Sperre zwischen Spielfaden und den Fäden für Ton und Musik. Bewusst CRITICAL_SECTION: SRW-Sperren gibt es
// erst ab Vista, und std::mutex der v141-Laufzeit ist auf XP nicht verlässlich. Auf macOS ist es std::mutex.
#ifdef _WIN32
#include <windows.h>
#else
#include <mutex>
#endif

namespace gruntz {

#ifdef _WIN32
class CriticalSection {
public:
    CriticalSection() { InitializeCriticalSection(&cs_); }
    ~CriticalSection() { DeleteCriticalSection(&cs_); }
    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;

    void lock() { EnterCriticalSection(&cs_); }
    void unlock() { LeaveCriticalSection(&cs_); }

private:
    CRITICAL_SECTION cs_ = {};
};
#else
class CriticalSection {
public:
    CriticalSection() = default;
    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;

    void lock() { m_.lock(); }
    void unlock() { m_.unlock(); }

private:
    std::mutex m_;
};
#endif

class ScopedLock {
public:
    explicit ScopedLock(CriticalSection& cs) : cs_(cs) { cs_.lock(); }
    ~ScopedLock() { cs_.unlock(); }
    ScopedLock(const ScopedLock&) = delete;
    ScopedLock& operator=(const ScopedLock&) = delete;

private:
    CriticalSection& cs_;
};

}  // namespace gruntz
