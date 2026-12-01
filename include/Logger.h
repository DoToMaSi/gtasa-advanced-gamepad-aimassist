#pragma once

#include <cstdarg>

namespace Log {
    void Init();
    void Info(const char* fmt, ...);
    void Warn(const char* fmt, ...);
    void Error(const char* fmt, ...);
    void Seh(const char* where, unsigned long code, void* address = nullptr);

    // Runs fn under MSVC SEH. Access violations are logged; returns false on fault.
    // fn must be a plain function pointer (no C++ objects with destructors in the SEH frame).
    bool RunSeh(const char* where, void (*fn)(void*), void* ctx);
}
