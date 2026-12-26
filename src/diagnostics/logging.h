#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>

namespace th075::diag
{
    // Opens Downloads\TH075-DInput8.log and installs a chained unhandled-
    // exception logger. Safe to call more than once.
    void Initialize() noexcept;
    void Write(const char* message) noexcept;
    void Writef(const char* format, ...) noexcept;
    void Flush() noexcept;
}
