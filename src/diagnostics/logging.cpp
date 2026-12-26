#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include "logging.h"

#include <shlobj.h>

#include <cstdarg>
#include <cstdio>
#include <cwchar>
#include <cstring>

namespace
{
    INIT_ONCE g_logInit = INIT_ONCE_STATIC_INIT;
    HANDLE g_logFile = INVALID_HANDLE_VALUE;
    CRITICAL_SECTION g_logLock{};
    bool g_logLockReady = false;
    wchar_t g_logLocation[24] = L"unavailable";

    volatile LONG g_filterInstalled = 0;
    volatile LONG g_exceptionLogging = 0;
    LPTOP_LEVEL_EXCEPTION_FILTER g_previousFilter = nullptr;

    bool BuildLogPath(wchar_t* output, size_t capacity,
                      const wchar_t* folder) noexcept
    {
        if (!output || !folder || capacity == 0)
            return false;

        const size_t folderLength = wcslen(folder);
        const wchar_t* fileName = L"TH075-DInput8.log";
        const bool needsSlash = folderLength != 0 &&
            folder[folderLength - 1] != L'\\' &&
            folder[folderLength - 1] != L'/';
        const size_t required = folderLength + (needsSlash ? 1 : 0) +
            wcslen(fileName) + 1;
        if (required > capacity)
            return false;

        memcpy(output, folder, folderLength * sizeof(wchar_t));
        size_t offset = folderLength;
        if (needsSlash)
            output[offset++] = L'\\';

        memcpy(output + offset, fileName,
               (wcslen(fileName) + 1) * sizeof(wchar_t));
        return true;
    }

    bool OpenInFolder(const wchar_t* folder) noexcept
    {
        wchar_t path[1024]{};
        if (!BuildLogPath(path, _countof(path), folder))
            return false;

        HANDLE file = CreateFileW(
            path, FILE_APPEND_DATA,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;

        g_logFile = file;
        return true;
    }

    BOOL CALLBACK InitializeLogFile(PINIT_ONCE, PVOID, PVOID*) noexcept
    {
        g_logLockReady = InitializeCriticalSectionEx(&g_logLock, 4000, 0) != FALSE;

        PWSTR downloads = nullptr;
        const HRESULT folderResult =
            SHGetKnownFolderPath(FOLDERID_Downloads, KF_FLAG_DONT_VERIFY,
                                 nullptr, &downloads);

        if (SUCCEEDED(folderResult) && downloads)
        {
            if (OpenInFolder(downloads))
                lstrcpynW(g_logLocation, L"Downloads", _countof(g_logLocation));
            CoTaskMemFree(downloads);
        }

        if (g_logFile == INVALID_HANDLE_VALUE)
        {
            wchar_t userProfile[768]{};
            const DWORD length = GetEnvironmentVariableW(
                L"USERPROFILE", userProfile, _countof(userProfile));

            if (length > 0 && length < _countof(userProfile))
            {
                wchar_t downloadsPath[800]{};
                if (BuildLogPath(downloadsPath, _countof(downloadsPath),
                                 userProfile))
                {
                    wchar_t* suffix = wcsrchr(downloadsPath, L'\\');
                    if (suffix)
                    {
                        *suffix = L'\0';
                        if (lstrlenW(downloadsPath) + 11 < _countof(downloadsPath))
                            lstrcatW(downloadsPath, L"\\Downloads");
                        if (OpenInFolder(downloadsPath))
                            lstrcpynW(g_logLocation, L"Downloads fallback",
                                      _countof(g_logLocation));
                    }
                }
            }
        }

        if (g_logFile == INVALID_HANDLE_VALUE)
        {
            wchar_t temporary[768]{};
            const DWORD length = GetTempPathW(
                static_cast<DWORD>(_countof(temporary)), temporary);
            if (length > 0 && length < _countof(temporary) &&
                OpenInFolder(temporary))
            {
                lstrcpynW(g_logLocation, L"TEMP fallback",
                          _countof(g_logLocation));
            }
        }

        return TRUE;
    }

    void EnsureLogReady() noexcept
    {
        if (!InitOnceExecuteOnce(&g_logInit, InitializeLogFile, nullptr, nullptr))
            OutputDebugStringA("[TH075-DInput8] Log initialization failed\r\n");
    }

    void WriteLineUnlocked(const char* message) noexcept
    {
        SYSTEMTIME now{};
        GetLocalTime(&now);

        char line[1900]{};
        const int count = _snprintf_s(
            line, _countof(line), _TRUNCATE,
            "[%04u-%02u-%02u %02u:%02u:%02u.%03u pid=%lu tid=%lu] %s\r\n",
            static_cast<unsigned>(now.wYear),
            static_cast<unsigned>(now.wMonth),
            static_cast<unsigned>(now.wDay),
            static_cast<unsigned>(now.wHour),
            static_cast<unsigned>(now.wMinute),
            static_cast<unsigned>(now.wSecond),
            static_cast<unsigned>(now.wMilliseconds),
            static_cast<unsigned long>(GetCurrentProcessId()),
            static_cast<unsigned long>(GetCurrentThreadId()),
            message ? message : "");

        if (count > 0)
        {
            const DWORD bytes = static_cast<DWORD>(count);
            if (g_logFile != INVALID_HANDLE_VALUE)
            {
                DWORD written = 0;
                WriteFile(g_logFile, line, bytes, &written, nullptr);
            }
            OutputDebugStringA(line);
        }
    }

    LONG WINAPI HandleUnhandledException(EXCEPTION_POINTERS* pointers) noexcept
    {
        if (InterlockedCompareExchange(&g_exceptionLogging, 1, 0) == 0)
        {
            const EXCEPTION_RECORD* record =
                pointers ? pointers->ExceptionRecord : nullptr;

            if (record)
            {
                th075::diag::Writef(
                    "FATAL: unhandled exception code=0x%08lX address=0x%p flags=0x%08lX",
                    static_cast<unsigned long>(record->ExceptionCode),
                    record->ExceptionAddress,
                    static_cast<unsigned long>(record->ExceptionFlags));

                HMODULE faultModule = nullptr;
                if (GetModuleHandleExW(
                        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                        reinterpret_cast<LPCWSTR>(record->ExceptionAddress),
                        &faultModule))
                {
                    wchar_t modulePath[MAX_PATH]{};
                    GetModuleFileNameW(faultModule, modulePath, _countof(modulePath));
                    const ULONG_PTR base =
                        reinterpret_cast<ULONG_PTR>(faultModule);
                    const ULONG_PTR address =
                        reinterpret_cast<ULONG_PTR>(record->ExceptionAddress);
                    th075::diag::Writef(
                        "FATAL: fault module=%ls base=0x%p RVA=0x%08lX",
                        modulePath, faultModule,
                        static_cast<unsigned long>(address - base));
                }

                if (pointers && pointers->ContextRecord)
                {
#if defined(_M_IX86)
                    const CONTEXT* context = pointers->ContextRecord;
                    th075::diag::Writef(
                        "FATAL: x86 context EIP=0x%08lX ESP=0x%08lX EBP=0x%08lX",
                        static_cast<unsigned long>(context->Eip),
                        static_cast<unsigned long>(context->Esp),
                        static_cast<unsigned long>(context->Ebp));
#endif
                }

                if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION &&
                    record->NumberParameters >= 2)
                {
                    th075::diag::Writef(
                        "FATAL: access violation operation=%llu target=0x%p",
                        static_cast<unsigned long long>(record->ExceptionInformation[0]),
                        reinterpret_cast<void*>(record->ExceptionInformation[1]));
                }
            }
            else
            {
                th075::diag::Write("FATAL: unhandled exception with no EXCEPTION_RECORD");
            }

            th075::diag::Writef("FATAL: GetLastError=0x%08lX",
                                static_cast<unsigned long>(GetLastError()));
            th075::diag::Flush();
        }

        if (g_previousFilter && g_previousFilter != HandleUnhandledException)
            return g_previousFilter(pointers);

        return EXCEPTION_CONTINUE_SEARCH;
    }
}

namespace th075::diag
{
    void Initialize() noexcept
    {
        EnsureLogReady();

        if (InterlockedCompareExchange(&g_filterInstalled, 1, 0) == 0)
            g_previousFilter = SetUnhandledExceptionFilter(HandleUnhandledException);

        Writef("=== DirectInput proxy entry; log target=%ls; version=0.2.3-device-contract-preview ===",
               g_logLocation);
    }

    void Write(const char* message) noexcept
    {
        Writef("%s", message ? message : "");
    }

    void Writef(const char* format, ...) noexcept
    {
        EnsureLogReady();

        char message[1500]{};
        va_list arguments;
        va_start(arguments, format);
        _vsnprintf_s(message, _countof(message), _TRUNCATE,
                     format ? format : "", arguments);
        va_end(arguments);

        if (g_logLockReady)
            EnterCriticalSection(&g_logLock);

        WriteLineUnlocked(message);

        if (g_logLockReady)
            LeaveCriticalSection(&g_logLock);
    }

    void Flush() noexcept
    {
        EnsureLogReady();
        if (g_logFile == INVALID_HANDLE_VALUE)
            return;

        if (g_logLockReady)
            EnterCriticalSection(&g_logLock);

        FlushFileBuffers(g_logFile);

        if (g_logLockReady)
            LeaveCriticalSection(&g_logLock);
    }
}
