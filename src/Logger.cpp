#include "Logger.h"

#include "plugin.h"

#include <Windows.h>
#include <cstdio>
#include <mutex>
#include <string>

namespace {

std::mutex gMutex;
FILE* gFile = nullptr;
bool gInited = false;

// Used only from SehFilter (filter expression) — no C++ unwind objects there.
void* gSehFaultAddress = nullptr;

std::string LogPath() {
    return PLUGIN_PATH("CoDAimSA.log");
}

void EnsureOpen() {
    if (gFile) {
        return;
    }
    gFile = std::fopen(LogPath().c_str(), "a");
}

void WriteLine(const char* level, const char* fmt, va_list args) {
    SYSTEMTIME st{};
    GetLocalTime(&st);

    char msg[1024];
    vsnprintf(msg, sizeof(msg), fmt, args);

    char line[1280];
    snprintf(
        line,
        sizeof(line),
        "[%04d-%02d-%02d %02d:%02d:%02d.%03d] [%s] %s\n",
        st.wYear, st.wMonth, st.wDay,
        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
        level,
        msg
    );

    std::lock_guard<std::mutex> lock(gMutex);
    EnsureOpen();
    if (gFile) {
        fputs(line, gFile);
        fflush(gFile);
    }
    OutputDebugStringA(line);
}

DWORD SehFilter(EXCEPTION_POINTERS* ep) {
    gSehFaultAddress = nullptr;
    if (ep && ep->ExceptionRecord) {
        gSehFaultAddress = ep->ExceptionRecord->ExceptionAddress;
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

} // namespace

namespace Log {

void Init() {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gInited) {
        return;
    }
    gInited = true;

    gFile = std::fopen(LogPath().c_str(), "w");
    if (gFile) {
        fputs("=== CoDAimSA session start ===\n", gFile);
        fflush(gFile);
    }
}

void Info(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteLine("INFO", fmt, args);
    va_end(args);
}

void Warn(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteLine("WARN", fmt, args);
    va_end(args);
}

void Error(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteLine("ERROR", fmt, args);
    va_end(args);
}

void Seh(const char* where, unsigned long code, void* address) {
    Error(
        "SEH fault in %s: code=0x%08lX address=%p",
        where ? where : "?",
        code,
        address
    );
}

bool RunSeh(const char* where, void (*fn)(void*), void* ctx) {
    if (!fn) {
        return false;
    }

    // This function intentionally uses only POD locals so MSVC allows __try.
    __try {
        fn(ctx);
        return true;
    } __except (SehFilter(GetExceptionInformation())) {
        Seh(where, GetExceptionCode(), gSehFaultAddress);
        return false;
    }
}

} // namespace Log
