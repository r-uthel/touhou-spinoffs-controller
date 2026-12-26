#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define DIRECTINPUT_VERSION 0x0800

#include <windows.h>
#include <dinput.h>
#include <new>
#include <cwchar>
#include <cstring>
#include <cctype>

#include "../directinput/dualsense_device.h"
#include "../diagnostics/logging.h"

namespace
{
    using DirectInput8CreateFn = HRESULT (WINAPI*)(
        HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);

    INIT_ONCE g_systemInitOnce = INIT_ONCE_STATIC_INIT;
    INIT_ONCE g_iniPathInitOnce = INIT_ONCE_STATIC_INIT;
    INIT_ONCE g_settingsLogOnce = INIT_ONCE_STATIC_INIT;
    HMODULE g_systemDInputModule = nullptr;
    HMODULE g_proxyModule = nullptr;
    wchar_t g_iniPath[MAX_PATH]{};
    DirectInput8CreateFn g_realDirectInput8Create = nullptr;

    // GUID values are declared locally so this proxy does not need dxguid.lib.
    const IID kIidIUnknown =
        {0x00000000, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
    const IID kIidDirectInput8A =
        {0xBF798030, 0x483A, 0x4DA2, {0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00}};
    const IID kIidDirectInputDeviceA =
        {0x5944E680, 0xC92E, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
    const IID kIidDirectInputDevice2A =
        {0x5944E682, 0xC92E, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
    const IID kIidDirectInputDevice7A =
        {0x57D7C6BC, 0x2356, 0x11D3, {0x8E, 0x9D, 0x00, 0xC0, 0x4F, 0x68, 0x44, 0xAE}};
    const IID kIidDirectInputDevice8A =
        {0x54D41080, 0xDC15, 0x4833, {0xA4, 0x1B, 0x74, 0x8F, 0x73, 0xA3, 0x81, 0x79}};

    BOOL CALLBACK ResolveIniPath(PINIT_ONCE, PVOID, PVOID*) noexcept
    {
        if (!g_proxyModule)
            return TRUE;

        const DWORD length = GetModuleFileNameW(
            g_proxyModule, g_iniPath, static_cast<DWORD>(_countof(g_iniPath)));
        if (length == 0 || length >= _countof(g_iniPath))
        {
            g_iniPath[0] = L'\0';
            return TRUE;
        }

        wchar_t* separator = wcsrchr(g_iniPath, L'\\');
        if (!separator)
        {
            g_iniPath[0] = L'\0';
            return TRUE;
        }

        separator[1] = L'\0';
        constexpr wchar_t iniName[] = L"th075_rescaler.ini";
        const size_t directoryLength = wcslen(g_iniPath);
        const size_t iniLength = _countof(iniName) - 1;
        if (directoryLength + iniLength >= _countof(g_iniPath))
        {
            g_iniPath[0] = L'\0';
            return TRUE;
        }

        memcpy(g_iniPath + directoryLength, iniName, sizeof(iniName));
        return TRUE;
    }

    const wchar_t* RescalerIniPath() noexcept
    {
        InitOnceExecuteOnce(&g_iniPathInitOnce, ResolveIniPath, nullptr, nullptr);
        if (g_iniPath[0] != L'\0')
            return g_iniPath;

        // Last-resort fallback, identified explicitly in the diagnostic log.
        return L"th075_rescaler.ini";
    }

    int ReadInputSetting(const wchar_t* name, int defaultValue) noexcept
    {
        return GetPrivateProfileIntW(L"Input", name, defaultValue, RescalerIniPath());
    }

    BOOL CALLBACK LogResolvedInputSettings(PINIT_ONCE, PVOID, PVOID*) noexcept
    {
        const wchar_t* path = RescalerIniPath();
        const DWORD attributes = GetFileAttributesW(path);
        const DWORD fileError = attributes == INVALID_FILE_ATTRIBUTES
            ? GetLastError() : ERROR_SUCCESS;

        wchar_t allowRaw[64]{};
        wchar_t dualSenseRaw[64]{};
        GetPrivateProfileStringW(L"Input", L"AllowWindowsKey", L"<missing>",
                                 allowRaw, _countof(allowRaw), path);
        GetPrivateProfileStringW(L"Input", L"EnableDualSenseHID", L"<missing>",
                                 dualSenseRaw, _countof(dualSenseRaw), path);

        const int allowValue = ReadInputSetting(L"AllowWindowsKey", 0);
        const int dualSenseValue = ReadInputSetting(L"EnableDualSenseHID", 0);

        th075::diag::Writef(
            "Configuration: INI path=%ls exists=%u attributes=0x%08lX pathError=%lu",
            path,
            attributes != INVALID_FILE_ATTRIBUTES ? 1u : 0u,
            static_cast<unsigned long>(attributes),
            static_cast<unsigned long>(fileError));
        th075::diag::Writef(
            "Configuration: [Input] AllowWindowsKey raw='%ls' effective=%d; EnableDualSenseHID raw='%ls' effective=%d",
            allowRaw, allowValue, dualSenseRaw, dualSenseValue);

        if (attributes == INVALID_FILE_ATTRIBUTES)
            th075::diag::Write("Configuration warning: rescaler INI was not found at the resolved path");

        if (g_iniPath[0] == L'\0')
            th075::diag::Write("Configuration warning: proxy DLL path was unavailable; configuration lookup fell back to the process working directory");

        return TRUE;
    }

    void LogResolvedInputSettings() noexcept
    {
        InitOnceExecuteOnce(&g_settingsLogOnce, LogResolvedInputSettings,
                            nullptr, nullptr);
    }

    bool IsKnownAnsiDeviceIid(REFIID iid) noexcept
    {
        return IsEqualIID(iid, kIidIUnknown) ||
               IsEqualIID(iid, kIidDirectInputDeviceA) ||
               IsEqualIID(iid, kIidDirectInputDevice2A) ||
               IsEqualIID(iid, kIidDirectInputDevice7A) ||
               IsEqualIID(iid, kIidDirectInputDevice8A);
    }

    void Trace(const char* message) noexcept
    {
        th075::diag::Write(message);
    }

    bool AllowWindowsKey() noexcept
    {
        return th075::AllowWindowsKeySetting();
    }

    bool DualSenseHidEnabled() noexcept
    {
        return ReadInputSetting(L"EnableDualSenseHID", 0) != 0;
    }

    BOOL CALLBACK LoadSystemDirectInput(PINIT_ONCE, PVOID, PVOID*) noexcept
    {
        Trace("initializing system DirectInput forwarding");
        wchar_t systemDirectory[MAX_PATH] = {};
        const UINT length = GetSystemDirectoryW(systemDirectory, MAX_PATH);
        if (length == 0 || length >= MAX_PATH)
        {
            th075::diag::Writef("GetSystemDirectoryW failed; error=%lu",
                                static_cast<unsigned long>(GetLastError()));
            return TRUE;
        }

        constexpr wchar_t suffix[] = L"\\dinput8.dll";
        if (length + (sizeof(suffix) / sizeof(suffix[0])) > MAX_PATH)
        {
            Trace("system DirectInput path is too long");
            return TRUE;
        }

        for (size_t i = 0; i < sizeof(suffix) / sizeof(suffix[0]); ++i)
        {
            systemDirectory[length + i] = suffix[i];
        }

        g_systemDInputModule = LoadLibraryW(systemDirectory);
        if (!g_systemDInputModule)
        {
            th075::diag::Writef("LoadLibraryW(system dinput8.dll) failed; error=%lu",
                                static_cast<unsigned long>(GetLastError()));
            return TRUE;
        }

        Trace("system dinput8.dll loaded successfully");

        g_realDirectInput8Create = reinterpret_cast<DirectInput8CreateFn>(
            GetProcAddress(g_systemDInputModule, "DirectInput8Create"));

        if (!g_realDirectInput8Create)
        {
            th075::diag::Writef("system dinput8.dll lacks DirectInput8Create; error=%lu",
                                static_cast<unsigned long>(GetLastError()));
            FreeLibrary(g_systemDInputModule);
            g_systemDInputModule = nullptr;
        }
        return TRUE;
    }

    HRESULT GetRealDirectInput8Create(DirectInput8CreateFn* function) noexcept
    {
        if (!function)
            return E_POINTER;

        *function = nullptr;
        if (!InitOnceExecuteOnce(&g_systemInitOnce, LoadSystemDirectInput,
                                 nullptr, nullptr))
        {
            return HRESULT_FROM_WIN32(GetLastError());
        }

        if (!g_realDirectInput8Create)
            return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);

        *function = g_realDirectInput8Create;
        return S_OK;
    }

    class DeviceProxyA final : public IDirectInputDevice8A
    {
    public:
        explicit DeviceProxyA(IDirectInputDevice8A* real) noexcept
            : real_(real), references_(1)
        {
        }

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override
        {
            if (!object)
                return E_POINTER;
            *object = nullptr;

            if (IsKnownAnsiDeviceIid(iid))
            {
                *object = static_cast<IDirectInputDevice8A*>(this);
                AddRef();
                return S_OK;
            }

            // Unknown interfaces (including wide-character interfaces and
            // force-feedback effect objects) retain the system implementation.
            return real_->QueryInterface(iid, object);
        }

        ULONG STDMETHODCALLTYPE AddRef() override
        {
            return static_cast<ULONG>(InterlockedIncrement(&references_));
        }

        ULONG STDMETHODCALLTYPE Release() override
        {
            const LONG remaining = InterlockedDecrement(&references_);
            if (remaining == 0)
            {
                IDirectInputDevice8A* real = real_;
                real_ = nullptr;
                real->Release();
                delete this;
                return 0;
            }
            return static_cast<ULONG>(remaining);
        }

        HRESULT STDMETHODCALLTYPE GetCapabilities(LPDIDEVCAPS caps) override
        {
            return real_->GetCapabilities(caps);
        }

        HRESULT STDMETHODCALLTYPE EnumObjects(
            LPDIENUMDEVICEOBJECTSCALLBACKA callback, LPVOID context, DWORD flags) override
        {
            return real_->EnumObjects(callback, context, flags);
        }

        HRESULT STDMETHODCALLTYPE GetProperty(REFGUID property, LPDIPROPHEADER header) override
        {
            return real_->GetProperty(property, header);
        }

        HRESULT STDMETHODCALLTYPE SetProperty(REFGUID property, LPCDIPROPHEADER header) override
        {
            return real_->SetProperty(property, header);
        }

        HRESULT STDMETHODCALLTYPE Acquire() override
        {
            return real_->Acquire();
        }

        HRESULT STDMETHODCALLTYPE Unacquire() override
        {
            return real_->Unacquire();
        }

        HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD bytes, LPVOID state) override
        {
            return real_->GetDeviceState(bytes, state);
        }

        HRESULT STDMETHODCALLTYPE GetDeviceData(
            DWORD objectDataBytes, LPDIDEVICEOBJECTDATA data,
            LPDWORD count, DWORD flags) override
        {
            return real_->GetDeviceData(objectDataBytes, data, count, flags);
        }

        HRESULT STDMETHODCALLTYPE SetDataFormat(LPCDIDATAFORMAT format) override
        {
            return real_->SetDataFormat(format);
        }

        HRESULT STDMETHODCALLTYPE SetEventNotification(HANDLE eventHandle) override
        {
            return real_->SetEventNotification(eventHandle);
        }

        HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND window, DWORD flags) override
        {
            const DWORD requestedFlags = flags;
            if (AllowWindowsKey())
                flags &= ~DISCL_NOWINKEY;

            if (flags != requestedFlags)
                Trace("SetCooperativeLevel: DISCL_NOWINKEY stripped by AllowWindowsKey=1");

            return real_->SetCooperativeLevel(window, flags);
        }

        HRESULT STDMETHODCALLTYPE GetObjectInfo(
            LPDIDEVICEOBJECTINSTANCEA object, DWORD objectId, DWORD how) override
        {
            return real_->GetObjectInfo(object, objectId, how);
        }

        HRESULT STDMETHODCALLTYPE GetDeviceInfo(LPDIDEVICEINSTANCEA info) override
        {
            return real_->GetDeviceInfo(info);
        }

        HRESULT STDMETHODCALLTYPE RunControlPanel(HWND owner, DWORD flags) override
        {
            return real_->RunControlPanel(owner, flags);
        }

        HRESULT STDMETHODCALLTYPE Initialize(
            HINSTANCE instance, DWORD version, REFGUID device) override
        {
            return real_->Initialize(instance, version, device);
        }

        HRESULT STDMETHODCALLTYPE CreateEffect(
            REFGUID effect, LPCDIEFFECT parameters,
            LPDIRECTINPUTEFFECT* output, LPUNKNOWN outer) override
        {
            return real_->CreateEffect(effect, parameters, output, outer);
        }

        HRESULT STDMETHODCALLTYPE EnumEffects(
            LPDIENUMEFFECTSCALLBACKA callback, LPVOID context, DWORD effectType) override
        {
            return real_->EnumEffects(callback, context, effectType);
        }

        HRESULT STDMETHODCALLTYPE GetEffectInfo(LPDIEFFECTINFOA info, REFGUID effect) override
        {
            return real_->GetEffectInfo(info, effect);
        }

        HRESULT STDMETHODCALLTYPE GetForceFeedbackState(LPDWORD state) override
        {
            return real_->GetForceFeedbackState(state);
        }

        HRESULT STDMETHODCALLTYPE SendForceFeedbackCommand(DWORD flags) override
        {
            return real_->SendForceFeedbackCommand(flags);
        }

        HRESULT STDMETHODCALLTYPE EnumCreatedEffectObjects(
            LPDIENUMCREATEDEFFECTOBJECTSCALLBACK callback,
            LPVOID context, DWORD flags) override
        {
            return real_->EnumCreatedEffectObjects(callback, context, flags);
        }

        HRESULT STDMETHODCALLTYPE Escape(LPDIEFFESCAPE escape) override
        {
            return real_->Escape(escape);
        }

        HRESULT STDMETHODCALLTYPE Poll() override
        {
            return real_->Poll();
        }

        HRESULT STDMETHODCALLTYPE SendDeviceData(
            DWORD objectDataBytes, LPCDIDEVICEOBJECTDATA data,
            LPDWORD count, DWORD flags) override
        {
            return real_->SendDeviceData(objectDataBytes, data, count, flags);
        }

        HRESULT STDMETHODCALLTYPE EnumEffectsInFile(
            LPCSTR fileName, LPDIENUMEFFECTSINFILECALLBACK callback,
            LPVOID context, DWORD flags) override
        {
            return real_->EnumEffectsInFile(fileName, callback, context, flags);
        }

        HRESULT STDMETHODCALLTYPE WriteEffectToFile(
            LPCSTR fileName, DWORD entries, LPDIFILEEFFECT effects,
            DWORD flags) override
        {
            return real_->WriteEffectToFile(fileName, entries, effects, flags);
        }

        HRESULT STDMETHODCALLTYPE BuildActionMap(
            LPDIACTIONFORMATA actionFormat, LPCSTR userName, DWORD flags) override
        {
            return real_->BuildActionMap(actionFormat, userName, flags);
        }

        HRESULT STDMETHODCALLTYPE SetActionMap(
            LPDIACTIONFORMATA actionFormat, LPCSTR userName, DWORD flags) override
        {
            return real_->SetActionMap(actionFormat, userName, flags);
        }

        HRESULT STDMETHODCALLTYPE GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA info) override
        {
            return real_->GetImageInfo(info);
        }

    private:
        ~DeviceProxyA() = default;

        IDirectInputDevice8A* real_;
        volatile LONG references_;
    };

    struct EnumDevicesBridge
    {
        LPDIENUMDEVICESCALLBACKA callback = nullptr;
        LPVOID userContext = nullptr;
        DWORD devicesSeen = 0;
        bool stopped = false;
        bool syntheticAvailable = false;
        bool syntheticSubstituted = false;
    };

    bool ContainsDualSenseName(const char* value) noexcept
    {
        if (!value)
            return false;

        constexpr char needle[] = "dualsense";
        constexpr size_t needleLength = sizeof(needle) - 1;
        for (const char* start = value; *start; ++start)
        {
            size_t offset = 0;
            while (offset < needleLength && start[offset] &&
                   std::tolower(static_cast<unsigned char>(start[offset])) ==
                       needle[offset])
            {
                ++offset;
            }
            if (offset == needleLength)
                return true;
        }
        return false;
    }

    bool IsNativeDualSense(const DIDEVICEINSTANCEA* instance) noexcept
    {
        return instance &&
            (ContainsDualSenseName(instance->tszInstanceName) ||
             ContainsDualSenseName(instance->tszProductName));
    }

    BOOL CALLBACK ForwardDeviceEnumeration(
        LPCDIDEVICEINSTANCEA instance, LPVOID context) noexcept
    {
        auto* bridge = static_cast<EnumDevicesBridge*>(context);
        if (!bridge || !bridge->callback)
            return DIENUM_STOP;

        ++bridge->devicesSeen;
        th075::diag::Writef(
            "EnumDevices native[%lu]: '%s' product='%s' type=0x%08lX guidData1=0x%08lX",
            static_cast<unsigned long>(bridge->devicesSeen),
            instance->tszInstanceName, instance->tszProductName,
            static_cast<unsigned long>(instance->dwDevType),
            static_cast<unsigned long>(instance->guidInstance.Data1));

        const DIDEVICEINSTANCEA* exposedInstance = instance;
        DIDEVICEINSTANCEA synthetic{};
        if (bridge->syntheticAvailable && !bridge->syntheticSubstituted &&
            IsNativeDualSense(instance))
        {
            th075::FillDualSenseInstance(&synthetic);
            exposedInstance = &synthetic;
            bridge->syntheticSubstituted = true;
            Trace("EnumDevices: replacing native DualSense in place; game device index is preserved");
        }

        const BOOL result = bridge->callback(exposedInstance, bridge->userContext);
        if (result == DIENUM_STOP)
            bridge->stopped = true;
        return result;
    }

    class DirectInputProxyA final : public IDirectInput8A
    {
    public:
        explicit DirectInputProxyA(IDirectInput8A* real) noexcept
            : real_(real), references_(1)
        {
        }

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override
        {
            if (!object)
                return E_POINTER;
            *object = nullptr;

            if (IsEqualIID(iid, kIidIUnknown) || IsEqualIID(iid, kIidDirectInput8A))
            {
                *object = static_cast<IDirectInput8A*>(this);
                AddRef();
                return S_OK;
            }

            // Leave unsupported/older interface identities to the original
            // DirectInput object rather than pretending their vtables match
            // IDirectInput8A.
            return real_->QueryInterface(iid, object);
        }

        ULONG STDMETHODCALLTYPE AddRef() override
        {
            return static_cast<ULONG>(InterlockedIncrement(&references_));
        }

        ULONG STDMETHODCALLTYPE Release() override
        {
            const LONG remaining = InterlockedDecrement(&references_);
            if (remaining == 0)
            {
                IDirectInput8A* real = real_;
                real_ = nullptr;
                real->Release();
                delete this;
                return 0;
            }
            return static_cast<ULONG>(remaining);
        }

        HRESULT STDMETHODCALLTYPE CreateDevice(
            REFGUID device, LPDIRECTINPUTDEVICE8A* output, LPUNKNOWN outer) override
        {
            if (!output)
                return E_POINTER;
            *output = nullptr;

            if (!outer && IsEqualGUID(device, th075::DualSenseInstanceGuid()))
            {
                if (!DualSenseHidEnabled())
                {
                    Trace("CreateDevice: synthetic DualSense is disabled by EnableDualSenseHID=0");
                    return DIERR_NOTFOUND;
                }

                Trace("CreateDevice: creating synthetic DualSense device");
                const HRESULT syntheticResult = th075::CreateDualSenseDevice(output);
                th075::diag::Writef(
                    "CreateDevice: synthetic result=0x%08lX output=%p object=%p",
                    static_cast<unsigned long>(syntheticResult),
                    output, output ? *output : nullptr);
                return syntheticResult;
            }

            IDirectInputDevice8A* realDevice = nullptr;
            const HRESULT result = real_->CreateDevice(device, &realDevice, outer);
            if (FAILED(result))
                return result;

            if (!realDevice)
                return result;

            // DirectInput does not normally aggregate device objects. If an
            // outer unknown is supplied, preserve the original result exactly.
            if (outer)
            {
                *output = realDevice;
                return result;
            }

            DeviceProxyA* proxy = new (std::nothrow) DeviceProxyA(realDevice);
            if (!proxy)
            {
                realDevice->Release();
                return E_OUTOFMEMORY;
            }

            *output = proxy;
            return result;
        }

        HRESULT STDMETHODCALLTYPE EnumDevices(
            DWORD deviceType, LPDIENUMDEVICESCALLBACKA callback,
            LPVOID context, DWORD flags) override
        {
            if (!callback)
                return real_->EnumDevices(deviceType, callback, context, flags);

            th075::diag::Writef(
                "EnumDevices: requested type=0x%08lX flags=0x%08lX",
                static_cast<unsigned long>(deviceType),
                static_cast<unsigned long>(flags));

            const bool gameControllerEnumeration =
                deviceType == DI8DEVCLASS_GAMECTRL || deviceType == DI8DEVCLASS_ALL;
            const bool syntheticAvailable = gameControllerEnumeration &&
                DualSenseHidEnabled() && th075::IsDualSenseConnected();

            EnumDevicesBridge bridge{callback, context, 0, false,
                                     syntheticAvailable, false};
            const HRESULT result = real_->EnumDevices(
                deviceType, ForwardDeviceEnumeration, &bridge, flags);

            th075::diag::Writef(
                "EnumDevices: native HRESULT=0x%08lX callbacks=%lu stopped=%u",
                static_cast<unsigned long>(result),
                static_cast<unsigned long>(bridge.devicesSeen),
                bridge.stopped ? 1u : 0u);

            if (FAILED(result) || bridge.stopped)
                return result;

            // Replace a native DualSense in its original enumeration slot when
            // possible. This preserves TH075's saved numeric device index while
            // routing that slot to our HID-backed implementation.
            if (!bridge.syntheticAvailable)
            {
                if (!gameControllerEnumeration)
                    return result;
                if (!DualSenseHidEnabled())
                    Trace("EnumDevices: synthetic DualSense is disabled by EnableDualSenseHID=0");
                else
                    Trace("EnumDevices: no supported DualSense HID collection found");
                return result;
            }

            if (bridge.syntheticSubstituted)
            {
                Trace("EnumDevices: native DualSense slot now uses synthetic HID device; no duplicate appended");
                return result;
            }

            Trace("EnumDevices: no native DualSense slot found; appending synthetic Sony DualSense device");
            DIDEVICEINSTANCEA instance{};
            th075::FillDualSenseInstance(&instance);
            const BOOL callbackResult = callback(&instance, context);
            th075::diag::Writef(
                "EnumDevices: synthetic callback returned %s",
                callbackResult == DIENUM_STOP ? "DIENUM_STOP" : "DIENUM_CONTINUE");

            return result;
        }

        HRESULT STDMETHODCALLTYPE GetDeviceStatus(REFGUID instance) override
        {
            if (IsEqualGUID(instance, th075::DualSenseInstanceGuid()))
            {
                if (!DualSenseHidEnabled())
                    return DIERR_NOTFOUND;
                const bool connected = th075::IsDualSenseConnected();
                Trace(connected ? "GetDeviceStatus: synthetic DualSense is connected"
                                : "GetDeviceStatus: synthetic DualSense is not connected");
                return connected ? DI_OK : DIERR_NOTFOUND;
            }
            return real_->GetDeviceStatus(instance);
        }

        HRESULT STDMETHODCALLTYPE RunControlPanel(HWND owner, DWORD flags) override
        {
            return real_->RunControlPanel(owner, flags);
        }

        HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE instance, DWORD version) override
        {
            return real_->Initialize(instance, version);
        }

        HRESULT STDMETHODCALLTYPE FindDevice(
            REFGUID classGuid, LPCSTR name, LPGUID instance) override
        {
            if (name && instance &&
                (lstrcmpiA(name, "Sony DualSense") == 0 ||
                 lstrcmpiA(name, "Sony DualSense (HID)") == 0))
            {
                if (!DualSenseHidEnabled() || !th075::IsDualSenseConnected())
                    return DIERR_NOTFOUND;
                *instance = th075::DualSenseInstanceGuid();
                Trace("FindDevice: resolved Sony DualSense synthetic instance");
                return DI_OK;
            }
            return real_->FindDevice(classGuid, name, instance);
        }

        HRESULT STDMETHODCALLTYPE EnumDevicesBySemantics(
            LPCSTR userName, LPDIACTIONFORMATA actionFormat,
            LPDIENUMDEVICESBYSEMANTICSCBA callback, LPVOID context, DWORD flags) override
        {
            return real_->EnumDevicesBySemantics(
                userName, actionFormat, callback, context, flags);
        }

        HRESULT STDMETHODCALLTYPE ConfigureDevices(
            LPDICONFIGUREDEVICESCALLBACK callback,
            LPDICONFIGUREDEVICESPARAMSA parameters,
            DWORD flags, LPVOID context) override
        {
            return real_->ConfigureDevices(callback, parameters, flags, context);
        }

    private:
        ~DirectInputProxyA() = default;

        IDirectInput8A* real_;
        volatile LONG references_;
    };
}

namespace th075
{
    bool AllowWindowsKeySetting() noexcept
    {
        return ReadInputSetting(L"AllowWindowsKey", 0) != 0;
    }
}

extern "C" HRESULT WINAPI DirectInput8Create(
    HINSTANCE instance,
    DWORD version,
    REFIID interfaceId,
    LPVOID* output,
    LPUNKNOWN outer)
{
    th075::diag::Initialize();
    LogResolvedInputSettings();
    th075::diag::Writef("DirectInput8Create called; version=0x%08lX output=%p outer=%p",
                        static_cast<unsigned long>(version), output, outer);

    if (!output)
    {
        Trace("DirectInput8Create rejected a null output pointer");
        return E_POINTER;
    }

    *output = nullptr;

    DirectInput8CreateFn realCreate = nullptr;
    const HRESULT loadResult = GetRealDirectInput8Create(&realCreate);
    if (FAILED(loadResult))
    {
        th075::diag::Writef("DirectInput8Create could not load system implementation; hr=0x%08lX",
                            static_cast<unsigned long>(loadResult));
        return loadResult;
    }

    LPVOID realInterface = nullptr;
    const HRESULT result = realCreate(
        instance, version, interfaceId, &realInterface, outer);

    th075::diag::Writef("system DirectInput8Create returned hr=0x%08lX interface=%p",
                        static_cast<unsigned long>(result), realInterface);

    if (FAILED(result) || !realInterface)
    {
        *output = realInterface;
        return result;
    }

    // TH075 requests IID_IDirectInput8A. Other interface requests retain the
    // original system COM object unchanged.
    if (!outer && IsEqualIID(interfaceId, kIidDirectInput8A))
    {
        auto* proxy = new (std::nothrow) DirectInputProxyA(
            static_cast<IDirectInput8A*>(realInterface));

        if (!proxy)
        {
            static_cast<IDirectInput8A*>(realInterface)->Release();
            return E_OUTOFMEMORY;
        }

        *output = static_cast<IDirectInput8A*>(proxy);
        Trace(AllowWindowsKey()
            ? "proxy ready; AllowWindowsKey=1"
            : "proxy ready; AllowWindowsKey=0");
        return result;
    }

    *output = realInterface;
    Trace("DirectInput8Create forwarded without wrapping this interface");
    return result;
}

// CI build marker: verify this source against the Windows SDK DirectInput interfaces.

extern "C" BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_proxyModule = module;
        DisableThreadLibraryCalls(module);
    }
    return TRUE;
}
