#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define DIRECTINPUT_VERSION 0x0800

#include "dualsense_device.h"
#include "../diagnostics/logging.h"

#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <hidusage.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <utility>
#include <vector>

#pragma comment(lib, "hid.lib")
#pragma comment(lib, "setupapi.lib")

namespace
{
    constexpr USHORT kSonyVendorId = 0x054C;
    constexpr USHORT kDualSenseProductId = 0x0CE6;
    constexpr USAGE kUsagePageGenericDesktop = 0x01;
    constexpr USAGE kUsagePageButton = 0x09;
    constexpr USAGE kUsageGamePad = 0x05;
    constexpr USAGE kUsageJoystick = 0x04;

    const GUID kDualSenseInstance =
        {0x7B0FCA10, 0x6A58, 0x4D3C, {0x91, 0x28, 0x3E, 0x75, 0xA2, 0x0F, 0x10, 0x01}};
    const GUID kDualSenseProduct =
        {0x7B0FCA11, 0x6A58, 0x4D3C, {0x91, 0x28, 0x3E, 0x75, 0xA2, 0x0F, 0x10, 0x02}};

    void Trace(const char* message) noexcept
    {
        th075::diag::Write(message);
    }

    bool IsGamepadCollection(HANDLE handle, PHIDP_PREPARSED_DATA* preparsedOut,
                             HIDP_CAPS* capsOut) noexcept
    {
        if (!handle || handle == INVALID_HANDLE_VALUE || !preparsedOut || !capsOut)
            return false;

        *preparsedOut = nullptr;
        *capsOut = {};

        PHIDP_PREPARSED_DATA preparsed = nullptr;
        if (!HidD_GetPreparsedData(handle, &preparsed))
        {
            th075::diag::Writef("HidD_GetPreparsedData failed; error=%lu",
                                static_cast<unsigned long>(GetLastError()));
            return false;
        }

        HIDP_CAPS caps{};
        const NTSTATUS status = HidP_GetCaps(preparsed, &caps);
        const bool valid = status == HIDP_STATUS_SUCCESS &&
            caps.UsagePage == kUsagePageGenericDesktop &&
            (caps.Usage == kUsageGamePad || caps.Usage == kUsageJoystick) &&
            caps.InputReportByteLength >= 2 &&
            caps.InputReportByteLength <= 1024;

        if (!valid)
        {
            th075::diag::Writef(
                "HID collection rejected; HidP_GetCaps status=0x%08lX usagePage=0x%04X usage=0x%04X reportBytes=%u",
                static_cast<unsigned long>(status),
                static_cast<unsigned>(caps.UsagePage),
                static_cast<unsigned>(caps.Usage),
                static_cast<unsigned>(caps.InputReportByteLength));
            HidD_FreePreparsedData(preparsed);
            return false;
        }

        *preparsedOut = preparsed;
        *capsOut = caps;
        return true;
    }

    bool FindDualSensePath(std::wstring& pathOut) noexcept
    {
        HDEVINFO devices = INVALID_HANDLE_VALUE;
        try
        {
            pathOut.clear();

            GUID hidGuid{};
            HidD_GetHidGuid(&hidGuid);

            devices = SetupDiGetClassDevsW(
                &hidGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
            if (devices == INVALID_HANDLE_VALUE)
            {
                th075::diag::Writef("SetupDiGetClassDevsW failed; error=%lu",
                                    static_cast<unsigned long>(GetLastError()));
                return false;
            }

            bool found = false;
            for (DWORD index = 0; !found; ++index)
            {
                SP_DEVICE_INTERFACE_DATA interfaceData{};
                interfaceData.cbSize = sizeof(interfaceData);

                if (!SetupDiEnumDeviceInterfaces(
                        devices, nullptr, &hidGuid, index, &interfaceData))
                {
                    const DWORD error = GetLastError();
                    if (error == ERROR_NO_MORE_ITEMS)
                        break;
                    th075::diag::Writef("SetupDiEnumDeviceInterfaces index=%lu failed; error=%lu",
                                        static_cast<unsigned long>(index),
                                        static_cast<unsigned long>(error));
                    continue;
                }

                DWORD required = 0;
                SetupDiGetDeviceInterfaceDetailW(
                    devices, &interfaceData, nullptr, 0, &required, nullptr);
                if (required < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W))
                    continue;

                std::vector<BYTE> storage(required);
                auto* detail =
                    reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(storage.data());
                detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);

                if (!SetupDiGetDeviceInterfaceDetailW(
                        devices, &interfaceData, detail, required, nullptr, nullptr))
                {
                    th075::diag::Writef("SetupDiGetDeviceInterfaceDetailW failed; error=%lu",
                                        static_cast<unsigned long>(GetLastError()));
                    continue;
                }

                HANDLE probe = CreateFileW(
                    detail->DevicePath, GENERIC_READ,
                    FILE_SHARE_READ | FILE_SHARE_WRITE,
                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (probe == INVALID_HANDLE_VALUE)
                    continue;

                HIDD_ATTRIBUTES attributes{};
                attributes.Size = sizeof(attributes);

                bool matches = HidD_GetAttributes(probe, &attributes) &&
                    attributes.VendorID == kSonyVendorId &&
                    attributes.ProductID == kDualSenseProductId;

                if (matches)
                {
                    PHIDP_PREPARSED_DATA preparsed = nullptr;
                    HIDP_CAPS caps{};
                    matches = IsGamepadCollection(probe, &preparsed, &caps);
                    if (preparsed)
                        HidD_FreePreparsedData(preparsed);
                }

                CloseHandle(probe);

                if (matches)
                {
                    pathOut = detail->DevicePath;
                    found = true;
                }
            }

            SetupDiDestroyDeviceInfoList(devices);
            devices = INVALID_HANDLE_VALUE;

            Trace(found
                ? "DualSense HID gamepad collection detected (VID 054C / PID 0CE6)"
                : "No matching DualSense HID gamepad collection was found");
            return found;
        }
        catch (...)
        {
            if (devices != INVALID_HANDLE_VALUE)
                SetupDiDestroyDeviceInfoList(devices);
            Trace("HID device enumeration caught an allocation or C++ exception");
            return false;
        }
    }

    LONG ClampLong(LONG value, LONG low, LONG high) noexcept
    {
        return (std::max)(low, (std::min)(value, high));
    }

    LONG ScaleHidAxis(ULONG raw, LONG logicalMin, LONG logicalMax,
                      LONG outputMin, LONG outputMax) noexcept
    {
        if (logicalMax <= logicalMin)
            return outputMin;

        LONG value = logicalMin < 0
            ? static_cast<LONG>(static_cast<SHORT>(raw))
            : static_cast<LONG>(raw);
        value = ClampLong(value, logicalMin, logicalMax);

        const double fraction = static_cast<double>(value - logicalMin) /
            static_cast<double>(logicalMax - logicalMin);
        const double mapped = static_cast<double>(outputMin) +
            fraction * static_cast<double>(outputMax - outputMin);

        return ClampLong(static_cast<LONG>(std::lround(mapped)), outputMin, outputMax);
    }

    DWORD HatToPov(ULONG value, LONG logicalMin, LONG logicalMax) noexcept
    {
        if (logicalMax <= logicalMin)
            return 0xFFFFFFFFu;

        if (value < static_cast<ULONG>((std::max)(0L, logicalMin)) ||
            value > static_cast<ULONG>(logicalMax))
        {
            return 0xFFFFFFFFu;
        }

        const ULONG direction = value - static_cast<ULONG>((std::max)(0L, logicalMin));
        if (direction > 7)
            return 0xFFFFFFFFu;

        static constexpr DWORD angles[8] =
            {0, 4500, 9000, 13500, 18000, 22500, 27000, 31500};
        return angles[direction];
    }

    struct HidState
    {
        DIJOYSTATE joystick{};

        HidState() noexcept
        {
            joystick.lX = 0;
            joystick.lY = 0;
            joystick.lZ = 0;
            joystick.lRx = 0;
            joystick.lRy = 0;
            joystick.lRz = 0;
            joystick.rgdwPOV[0] = 0xFFFFFFFFu;
            joystick.rgdwPOV[1] = 0xFFFFFFFFu;
            joystick.rgdwPOV[2] = 0xFFFFFFFFu;
            joystick.rgdwPOV[3] = 0xFFFFFFFFu;
        }
    };

    class DualSenseHidSource final
    {
    public:
        DualSenseHidSource() noexcept
        {
            InitializeCriticalSection(&stateLock_);
        }

        ~DualSenseHidSource()
        {
            Close();
            DeleteCriticalSection(&stateLock_);
        }

        DualSenseHidSource(const DualSenseHidSource&) = delete;
        DualSenseHidSource& operator=(const DualSenseHidSource&) = delete;

        bool Open() noexcept
        {
            try
            {
                return OpenInternal();
            }
            catch (const std::bad_alloc&)
            {
                Trace("HID Open caught std::bad_alloc; synthetic device disabled");
                Close();
                return false;
            }
            catch (...)
            {
                Trace("HID Open caught an unexpected C++ exception; synthetic device disabled");
                Close();
                return false;
            }
        }

        bool OpenInternal()
        {
            if (device_ != INVALID_HANDLE_VALUE)
                return true;

            Trace("opening the selected Sony DualSense HID collection");
            std::wstring path;
            if (!FindDualSensePath(path))
            {
                Trace("Sony DualSense 054C:0CE6 HID gamepad collection was not found");
                return false;
            }

            device_ = CreateFileW(
                path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED,
                nullptr);
            if (device_ == INVALID_HANDLE_VALUE)
            {
                th075::diag::Writef("CreateFileW(DualSense HID input) failed; error=%lu",
                                    static_cast<unsigned long>(GetLastError()));
                return false;
            }

            HIDD_ATTRIBUTES attributes{};
            attributes.Size = sizeof(attributes);
            if (!HidD_GetAttributes(device_, &attributes) ||
                attributes.VendorID != kSonyVendorId ||
                attributes.ProductID != kDualSenseProductId ||
                !IsGamepadCollection(device_, &preparsed_, &caps_))
            {
                Trace("the opened HID collection did not match the expected DualSense gamepad");
                Close();
                return false;
            }

            stopEvent_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            readEvent_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            if (!stopEvent_ || !readEvent_)
            {
                th075::diag::Writef("CreateEventW for HID reader failed; error=%lu",
                                    static_cast<unsigned long>(GetLastError()));
                Close();
                return false;
            }

            InterlockedExchange(&connected_, 1);
            readerThread_ = CreateThread(nullptr, 0, ReaderThread, this, 0, nullptr);
            if (!readerThread_)
            {
                th075::diag::Writef("CreateThread for HID reader failed; error=%lu",
                                    static_cast<unsigned long>(GetLastError()));
                Close();
                return false;
            }

            char message[128]{};
            wsprintfA(message, "HID input reader started; report length=%u bytes",
                      static_cast<unsigned>(caps_.InputReportByteLength));
            Trace(message);
            return true;
        }

        void Close() noexcept
        {
            if (stopEvent_)
                SetEvent(stopEvent_);
            if (device_ != INVALID_HANDLE_VALUE)
                CancelIoEx(device_, nullptr);

            if (readerThread_)
            {
                WaitForSingleObject(readerThread_, INFINITE);
                CloseHandle(readerThread_);
                readerThread_ = nullptr;
            }

            if (readEvent_)
            {
                CloseHandle(readEvent_);
                readEvent_ = nullptr;
            }
            if (stopEvent_)
            {
                CloseHandle(stopEvent_);
                stopEvent_ = nullptr;
            }

            if (preparsed_)
            {
                HidD_FreePreparsedData(preparsed_);
                preparsed_ = nullptr;
            }
            if (device_ != INVALID_HANDLE_VALUE)
            {
                CloseHandle(device_);
                device_ = INVALID_HANDLE_VALUE;
            }
            InterlockedExchange(&connected_, 0);
        }

        bool IsConnected() const noexcept
        {
            return InterlockedCompareExchange(
                const_cast<volatile LONG*>(&connected_), 0, 0) != 0;
        }

        void CopyState(DIJOYSTATE* destination) noexcept
        {
            if (!destination)
                return;

            EnterCriticalSection(&stateLock_);
            *destination = state_.joystick;
            LeaveCriticalSection(&stateLock_);
        }

    private:
        static DWORD WINAPI ReaderThread(void* context) noexcept
        {
            auto* self = static_cast<DualSenseHidSource*>(context);
            try
            {
                self->ReadLoop();
            }
            catch (...)
            {
                Trace("HID reader thread caught an allocation or C++ exception");
                InterlockedExchange(&self->connected_, 0);
            }
            return 0;
        }

        bool ReadUsage(const BYTE* report, ULONG reportLength, USAGE usagePage,
                       USAGE usage, USHORT linkCollection, ULONG* value) noexcept
        {
            if (!report || !value || !preparsed_)
                return false;

            const NTSTATUS status = HidP_GetUsageValue(
                HidP_Input, usagePage, linkCollection, usage, value,
                preparsed_, reinterpret_cast<PCHAR>(const_cast<BYTE*>(report)),
                reportLength);
            return status == HIDP_STATUS_SUCCESS;
        }

        void SetAxisValue(USHORT usage, LONG value, DIJOYSTATE* state) noexcept
        {
            // Generic Desktop HID usages: X/Y are the left stick, Rx/Ry
            // are the right stick, and Z/Rz are the analog triggers.
            switch (usage)
            {
            case HID_USAGE_GENERIC_X:  state->lX = value; break;
            case HID_USAGE_GENERIC_Y:  state->lY = value; break;
            case HID_USAGE_GENERIC_Z:  state->lZ = value; break;
            case HID_USAGE_GENERIC_RX: state->lRx = value; break;
            case HID_USAGE_GENERIC_RY: state->lRy = value; break;
            case HID_USAGE_GENERIC_RZ: state->lRz = value; break;
            default: break;
            }
        }

        void DecodeReport(const BYTE* report, ULONG reportLength)
        {
            if (!report || reportLength < 2 || !preparsed_)
                return;

            HidState next;

            USHORT valueCount = caps_.NumberInputValueCaps;
            if (valueCount != 0)
            {
                std::vector<HIDP_VALUE_CAPS> valueCaps(valueCount);
                if (HidP_GetValueCaps(HidP_Input, valueCaps.data(), &valueCount,
                                      preparsed_) == HIDP_STATUS_SUCCESS)
                {
                    for (USHORT i = 0; i < valueCount; ++i)
                    {
                        const HIDP_VALUE_CAPS& cap = valueCaps[i];
                        if (cap.UsagePage != kUsagePageGenericDesktop ||
                            (cap.ReportID != 0 && cap.ReportID != report[0]))
                        {
                            continue;
                        }

                        const USHORT usageMin = cap.IsRange
                            ? cap.Range.UsageMin : cap.NotRange.Usage;
                        const USHORT usageMax = cap.IsRange
                            ? cap.Range.UsageMax : cap.NotRange.Usage;

                        for (USHORT usage = usageMin; usage <= usageMax; ++usage)
                        {
                            if (usage != HID_USAGE_GENERIC_X &&
                                usage != HID_USAGE_GENERIC_Y &&
                                usage != HID_USAGE_GENERIC_Z &&
                                usage != HID_USAGE_GENERIC_RX &&
                                usage != HID_USAGE_GENERIC_RY &&
                                usage != HID_USAGE_GENERIC_RZ &&
                                usage != HID_USAGE_GENERIC_HATSWITCH)
                            {
                                if (usage == 0xFFFF)
                                    break;
                                continue;
                            }

                            ULONG raw = 0;
                            if (ReadUsage(report, reportLength, cap.UsagePage,
                                          usage, cap.LinkCollection, &raw))
                            {
                                if (usage == HID_USAGE_GENERIC_HATSWITCH)
                                {
                                    next.joystick.rgdwPOV[0] =
                                        HatToPov(raw, cap.LogicalMin, cap.LogicalMax);
                                }
                                else
                                {
                                    const LONG scaled = ScaleHidAxis(
                                        raw, cap.LogicalMin, cap.LogicalMax, -1000, 1000);
                                    SetAxisValue(usage, scaled, &next.joystick);
                                }
                            }

                            if (usage == 0xFFFF)
                                break;
                        }
                    }
                }
            }

            // Query the descriptor's button collections rather than assuming
            // a fixed byte offset in the USB or Bluetooth report.
            USHORT buttonCapCount = caps_.NumberInputButtonCaps;
            if (buttonCapCount != 0)
            {
                std::vector<HIDP_BUTTON_CAPS> buttonCaps(buttonCapCount);
                if (HidP_GetButtonCaps(HidP_Input, buttonCaps.data(),
                                       &buttonCapCount, preparsed_) == HIDP_STATUS_SUCCESS)
                {
                    for (USHORT i = 0; i < buttonCapCount; ++i)
                    {
                        const HIDP_BUTTON_CAPS& cap = buttonCaps[i];
                        if (cap.UsagePage != kUsagePageButton ||
                            (cap.ReportID != 0 && cap.ReportID != report[0]))
                        {
                            continue;
                        }

                        USAGE usages[128]{};
                        ULONG usageCount = static_cast<ULONG>(_countof(usages));
                        const NTSTATUS status = HidP_GetUsages(
                            HidP_Input, kUsagePageButton, cap.LinkCollection,
                            usages, &usageCount, preparsed_,
                            reinterpret_cast<PCHAR>(const_cast<BYTE*>(report)),
                            reportLength);
                        if (status != HIDP_STATUS_SUCCESS)
                            continue;

                        for (ULONG b = 0; b < usageCount; ++b)
                        {
                            const USAGE usage = usages[b];
                            if (usage < 1 || usage > 15)
                                continue;

                            // DirectInput-friendly order: Cross, Circle, Square,
                            // Triangle, shoulders/triggers, Create/Options,
                            // stick clicks, PS, touchpad, and mute.
                            static constexpr BYTE map[16] =
                                {0, 2, 0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
                            next.joystick.rgbButtons[map[usage]] = 0x80;
                        }
                    }
                }
            }

            EnterCriticalSection(&stateLock_);
            state_.joystick = next.joystick;
            LeaveCriticalSection(&stateLock_);

            LONG buttonMask = 0;
            for (LONG button = 0; button < 15; ++button)
            {
                if (next.joystick.rgbButtons[button] & 0x80)
                    buttonMask |= (1L << button);
            }
            const LONG previousButtonMask =
                InterlockedExchange(&lastLoggedButtonMask_, buttonMask);
            if (previousButtonMask != buttonMask)
            {
                th075::diag::Writef(
                    "HID decoded button state changed: mask=0x%04lX",
                    static_cast<unsigned long>(buttonMask));
            }

            if (InterlockedCompareExchange(&firstReportLogged_, 1, 0) == 0)
                Trace("first DualSense HID input report decoded successfully");
        }

        void ReadLoop()
        {
            std::vector<BYTE> report(caps_.InputReportByteLength);
            OVERLAPPED overlapped{};
            overlapped.hEvent = readEvent_;

            while (WaitForSingleObject(stopEvent_, 0) != WAIT_OBJECT_0)
            {
                ResetEvent(readEvent_);
                DWORD bytesRead = 0;
                BOOL readStarted = ReadFile(
                    device_, report.data(), static_cast<DWORD>(report.size()),
                    &bytesRead, &overlapped);

                if (!readStarted)
                {
                    const DWORD error = GetLastError();
                    if (error != ERROR_IO_PENDING)
                    {
                        th075::diag::Writef("DualSense HID ReadFile failed; error=%lu",
                                            static_cast<unsigned long>(error));
                        InterlockedExchange(&connected_, 0);
                        break;
                    }

                    HANDLE waits[2] = {stopEvent_, readEvent_};
                    const DWORD waitResult =
                        WaitForMultipleObjects(2, waits, FALSE, INFINITE);

                    if (waitResult == WAIT_OBJECT_0)
                    {
                        CancelIoEx(device_, &overlapped);
                        GetOverlappedResult(device_, &overlapped, &bytesRead, TRUE);
                        break;
                    }

                    if (waitResult != WAIT_OBJECT_0 + 1 ||
                        !GetOverlappedResult(device_, &overlapped, &bytesRead, FALSE))
                    {
                        th075::diag::Writef(
                            "DualSense HID overlapped read failed; waitResult=0x%08lX error=%lu",
                            static_cast<unsigned long>(waitResult),
                            static_cast<unsigned long>(GetLastError()));
                        InterlockedExchange(&connected_, 0);
                        break;
                    }
                }

                if (bytesRead >= 2 && bytesRead <= report.size())
                    DecodeReport(report.data(), bytesRead);
            }

            InterlockedExchange(&connected_, 0);
        }

        HANDLE device_ = INVALID_HANDLE_VALUE;
        HANDLE stopEvent_ = nullptr;
        HANDLE readEvent_ = nullptr;
        HANDLE readerThread_ = nullptr;
        PHIDP_PREPARSED_DATA preparsed_ = nullptr;
        HIDP_CAPS caps_{};
        CRITICAL_SECTION stateLock_{};
        HidState state_{};
        volatile LONG connected_ = 0;
        volatile LONG firstReportLogged_ = 0;
        volatile LONG lastLoggedButtonMask_ = -1;
    };

    class DualSenseDirectInputDevice final : public IDirectInputDevice8A
    {
    public:
        DualSenseDirectInputDevice() noexcept
        {
            for (auto& range : axisRanges_)
            {
                range.first = -1000;
                range.second = 1000;
            }
        }

        HRESULT Initialize() noexcept
        {
            Trace("initializing synthetic DirectInput device");
            const HRESULT result = hid_.Open() ? DI_OK : DIERR_NOTFOUND;
            th075::diag::Writef("synthetic device initialization result=0x%08lX",
                                static_cast<unsigned long>(result));
            return result;
        }

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override
        {
            if (!object)
                return E_POINTER;
            *object = nullptr;

            static const IID iidUnknown =
                {0x00000000, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
            static const IID iidDevice8A =
                {0x54D41080, 0xDC15, 0x4833, {0xA4, 0x1B, 0x74, 0x8F, 0x73, 0xA3, 0x81, 0x79}};

            if (IsEqualIID(iid, iidUnknown) || IsEqualIID(iid, iidDevice8A))
            {
                *object = static_cast<IDirectInputDevice8A*>(this);
                AddRef();
                return S_OK;
            }
            return E_NOINTERFACE;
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
                delete this;
                return 0;
            }
            return static_cast<ULONG>(remaining);
        }

        HRESULT STDMETHODCALLTYPE GetCapabilities(LPDIDEVCAPS caps) override
        {
            if (!caps || caps->dwSize < sizeof(DIDEVCAPS))
            {
                Trace("GetCapabilities rejected a null or undersized DIDEVCAPS");
                return DIERR_INVALIDPARAM;
            }

            const DWORD size = caps->dwSize;
            ZeroMemory(caps, sizeof(*caps));
            caps->dwSize = size;
            caps->dwFlags = DIDC_ATTACHED;
            caps->dwDevType = DI8DEVTYPE_GAMEPAD |
                (DI8DEVTYPEGAMEPAD_STANDARD << 8);
            caps->dwAxes = 6;
            caps->dwButtons = 15;
            caps->dwPOVs = 1;
            caps->dwFirmwareRevision = 1;
            caps->dwHardwareRevision = 1;
            th075::diag::Writef(
                "Synthetic GetCapabilities: size=%lu type=0x%08lX axes=%lu buttons=%lu POVs=%lu",
                static_cast<unsigned long>(size),
                static_cast<unsigned long>(caps->dwDevType),
                static_cast<unsigned long>(caps->dwAxes),
                static_cast<unsigned long>(caps->dwButtons),
                static_cast<unsigned long>(caps->dwPOVs));
            return DI_OK;
        }

        HRESULT STDMETHODCALLTYPE EnumObjects(
            LPDIENUMDEVICEOBJECTSCALLBACKA callback, LPVOID context,
            DWORD flags) override
        {
            if (!callback)
                return DIERR_INVALIDPARAM;

            const DWORD requestedType = DIDFT_GETTYPE(flags);
            DWORD emittedCount = 0;
            const auto emit = [&](DWORD type, DWORD offset, DWORD objectFlags,
                                  USHORT usagePage, USHORT usage,
                                  const char* name) -> BOOL
            {
                if (requestedType != 0 &&
                    (requestedType & DIDFT_GETTYPE(type)) == 0)
                {
                    return DIENUM_CONTINUE;
                }

                DIDEVICEOBJECTINSTANCEA object{};
                object.dwSize = sizeof(object);
                object.dwOfs = offset;
                object.dwType = type;
                object.dwFlags = objectFlags;
                object.guidType = {};
                object.wUsagePage = usagePage;
                object.wUsage = usage;
                lstrcpynA(object.tszName, name, MAX_PATH);
                ++emittedCount;
                return callback(&object, context);
            };

            static const DWORD axisOffsets[6] =
            {
                FIELD_OFFSET(DIJOYSTATE, lX), FIELD_OFFSET(DIJOYSTATE, lY),
                FIELD_OFFSET(DIJOYSTATE, lZ), FIELD_OFFSET(DIJOYSTATE, lRx),
                FIELD_OFFSET(DIJOYSTATE, lRy), FIELD_OFFSET(DIJOYSTATE, lRz)
            };
            // Usage metadata follows the actual DIJOYSTATE offsets:
            // X, Y, Z, Rx, Ry, Rz.
            static constexpr USHORT axisUsages[6] = {0x30, 0x31, 0x32, 0x33, 0x34, 0x35};
            static constexpr char* axisNames[6] =
            {
                const_cast<char*>("X Axis"), const_cast<char*>("Y Axis"),
                const_cast<char*>("L2 Trigger"), const_cast<char*>("Right Stick X"),
                const_cast<char*>("Right Stick Y"), const_cast<char*>("R2 Trigger")
            };

            for (DWORD i = 0; i < 6; ++i)
            {
                const BOOL result = emit(
                    DIDFT_ABSAXIS | DIDFT_MAKEINSTANCE(i), axisOffsets[i],
                    DIDOI_ASPECTPOSITION, 0x01, axisUsages[i], axisNames[i]);
                if (result == DIENUM_STOP)
                    return DI_OK;
            }

            if (emit(DIDFT_POV | DIDFT_MAKEINSTANCE(0),
                     FIELD_OFFSET(DIJOYSTATE, rgdwPOV), DIDOI_ASPECTPOSITION,
                     0x01, 0x39, "D-Pad") == DIENUM_STOP)
            {
                return DI_OK;
            }

            static constexpr char* buttonNames[15] =
            {
                const_cast<char*>("Cross"), const_cast<char*>("Circle"),
                const_cast<char*>("Square"), const_cast<char*>("Triangle"),
                const_cast<char*>("L1"), const_cast<char*>("R1"),
                const_cast<char*>("L2"), const_cast<char*>("R2"),
                const_cast<char*>("Create"), const_cast<char*>("Options"),
                const_cast<char*>("L3"), const_cast<char*>("R3"),
                const_cast<char*>("PS"), const_cast<char*>("Touchpad"),
                const_cast<char*>("Mute")
            };
            static constexpr USHORT buttonUsages[15] =
                {2, 3, 1, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};

            for (DWORD i = 0; i < 15; ++i)
            {
                const BOOL result = emit(
                    DIDFT_PSHBUTTON | DIDFT_MAKEINSTANCE(i),
                    FIELD_OFFSET(DIJOYSTATE, rgbButtons) + i,
                    0, 0x09, buttonUsages[i], buttonNames[i]);
                if (result == DIENUM_STOP)
                    return DI_OK;
            }

            th075::diag::Writef(
                "Synthetic EnumObjects: flags=0x%08lX requestedType=0x%08lX emitted=%lu",
                static_cast<unsigned long>(flags),
                static_cast<unsigned long>(requestedType),
                static_cast<unsigned long>(emittedCount));
            return DI_OK;
        }

        HRESULT STDMETHODCALLTYPE GetProperty(REFGUID, LPDIPROPHEADER) override
        {
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE SetProperty(
            REFGUID property, LPCDIPROPHEADER header) override
        {
            if (!header)
                return DIERR_INVALIDPARAM;

            // DIPROP_* identifiers are encoded pseudo-GUID pointer values
            // (for example DIPROP_RANGE is address 4), not ordinary GUIDs.
            // Comparing them with IsEqualGUID dereferences that address and
            // crashes. Compare the reference addresses without dereferencing.
            if (&property == &DIPROP_RANGE &&
                header->dwSize >= sizeof(DIPROPRANGE))
            {
                const auto* range = reinterpret_cast<const DIPROPRANGE*>(header);
                if (range->lMin >= range->lMax)
                    return DIERR_INVALIDPARAM;

                int axis = -1;
                if (header->dwHow == DIPH_BYOFFSET)
                    axis = AxisIndexFromOffset(header->dwObj);
                else if (header->dwHow == DIPH_BYID)
                    axis = static_cast<int>(DIDFT_GETINSTANCE(header->dwObj));

                if (axis < 0 || axis >= static_cast<int>(axisRanges_.size()))
                    return DIERR_OBJECTNOTFOUND;

                axisRanges_[axis] = {range->lMin, range->lMax};
                th075::diag::Writef(
                    "Synthetic SetProperty: DIPROP_RANGE how=%lu object=0x%08lX axis=%d range=[%ld,%ld] result=S_OK",
                    static_cast<unsigned long>(header->dwHow),
                    static_cast<unsigned long>(header->dwObj),
                    axis, static_cast<long>(range->lMin),
                    static_cast<long>(range->lMax));
                return DI_OK;
            }

            th075::diag::Writef(
                "Synthetic SetProperty: unsupported property how=%lu object=0x%08lX headerSize=%lu",
                static_cast<unsigned long>(header->dwHow),
                static_cast<unsigned long>(header->dwObj),
                static_cast<unsigned long>(header->dwSize));
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE Acquire() override
        {
            if (!hid_.IsConnected())
            {
                Trace("Acquire failed: HID device is disconnected");
                return DIERR_INPUTLOST;
            }
            acquired_ = true;
            Trace("synthetic DirectInput device acquired");
            return DI_OK;
        }

        HRESULT STDMETHODCALLTYPE Unacquire() override
        {
            acquired_ = false;
            return DI_OK;
        }

        HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD bytes, LPVOID output) override
        {
            if (!output || bytes != sizeof(DIJOYSTATE))
                return DIERR_INVALIDPARAM;
            if (!dataFormatSet_)
            {
                Trace("GetDeviceState failed: SetDataFormat has not succeeded");
                return DIERR_NOTINITIALIZED;
            }
            if (!acquired_)
                return DIERR_NOTACQUIRED;
            if (!hid_.IsConnected())
                return DIERR_INPUTLOST;

            DIJOYSTATE state{};
            hid_.CopyState(&state);
            ApplyAxisRanges(&state);
            CopyMemory(output, &state, sizeof(state));

            LONG buttonMask = 0;
            for (LONG button = 0; button < 15; ++button)
            {
                if (state.rgbButtons[button] & 0x80)
                    buttonMask |= (1L << button);
            }
            const LONG previousButtonMask =
                InterlockedExchange(&lastReturnedButtonMask_, buttonMask);
            if (previousButtonMask != buttonMask)
            {
                th075::diag::Writef(
                    "Synthetic GetDeviceState returned button mask=0x%04lX",
                    static_cast<unsigned long>(buttonMask));
            }

            if (InterlockedCompareExchange(&firstStateLogged_, 1, 0) == 0)
                Trace("first DIJOYSTATE read completed successfully");
            return DI_OK;
        }

        HRESULT STDMETHODCALLTYPE GetDeviceData(
            DWORD, LPDIDEVICEOBJECTDATA, LPDWORD count, DWORD) override
        {
            if (count)
                *count = 0;
            return DIERR_NOTBUFFERED;
        }

        HRESULT STDMETHODCALLTYPE SetDataFormat(LPCDIDATAFORMAT format) override
        {
            if (!format)
            {
                Trace("Synthetic SetDataFormat: null format");
                return DIERR_INVALIDPARAM;
            }

            th075::diag::Writef(
                "Synthetic SetDataFormat: formatSize=%lu objectSize=%lu flags=0x%08lX dataSize=%lu objectCount=%lu expectedStateSize=%lu",
                static_cast<unsigned long>(format->dwSize),
                static_cast<unsigned long>(format->dwObjSize),
                static_cast<unsigned long>(format->dwFlags),
                static_cast<unsigned long>(format->dwDataSize),
                static_cast<unsigned long>(format->dwNumObjs),
                static_cast<unsigned long>(sizeof(DIJOYSTATE)));

            if (format->dwSize < sizeof(DIDATAFORMAT) ||
                format->dwDataSize != sizeof(DIJOYSTATE))
            {
                Trace("Synthetic SetDataFormat rejected the format dimensions");
                return DIERR_INVALIDPARAM;
            }

            dataFormatSet_ = true;
            Trace("Synthetic SetDataFormat succeeded");
            return DI_OK;
        }

        HRESULT STDMETHODCALLTYPE SetEventNotification(HANDLE) override
        {
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND window, DWORD flags) override
        {
            const DWORD requestedFlags = flags;
            if (th075::AllowWindowsKeySetting())
                flags &= ~DISCL_NOWINKEY;

            th075::diag::Writef(
                "Synthetic SetCooperativeLevel: hwnd=%p requested=0x%08lX effective=0x%08lX",
                window, static_cast<unsigned long>(requestedFlags),
                static_cast<unsigned long>(flags));
            return DI_OK;
        }

        HRESULT STDMETHODCALLTYPE GetObjectInfo(
            LPDIDEVICEOBJECTINSTANCEA, DWORD, DWORD) override
        {
            return DIERR_OBJECTNOTFOUND;
        }

        HRESULT STDMETHODCALLTYPE GetDeviceInfo(LPDIDEVICEINSTANCEA info) override
        {
            if (!info || info->dwSize < sizeof(DIDEVICEINSTANCEA))
                return DIERR_INVALIDPARAM;
            th075::FillDualSenseInstance(info);
            return DI_OK;
        }

        HRESULT STDMETHODCALLTYPE RunControlPanel(HWND, DWORD) override
        {
            return DI_OK;
        }

        HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE, DWORD, REFGUID) override
        {
            return DI_OK;
        }

        HRESULT STDMETHODCALLTYPE CreateEffect(
            REFGUID, LPCDIEFFECT, LPDIRECTINPUTEFFECT* output, LPUNKNOWN) override
        {
            if (output)
                *output = nullptr;
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE EnumEffects(
            LPDIENUMEFFECTSCALLBACKA, LPVOID, DWORD) override
        {
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE GetEffectInfo(LPDIEFFECTINFOA, REFGUID) override
        {
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE GetForceFeedbackState(LPDWORD state) override
        {
            if (state)
                *state = 0;
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE SendForceFeedbackCommand(DWORD) override
        {
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE EnumCreatedEffectObjects(
            LPDIENUMCREATEDEFFECTOBJECTSCALLBACK, LPVOID, DWORD) override
        {
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE Escape(LPDIEFFESCAPE) override
        {
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE Poll() override
        {
            if (!acquired_)
                return DIERR_NOTACQUIRED;
            return hid_.IsConnected() ? DI_OK : DIERR_INPUTLOST;
        }

        HRESULT STDMETHODCALLTYPE SendDeviceData(
            DWORD, LPCDIDEVICEOBJECTDATA, LPDWORD, DWORD) override
        {
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE EnumEffectsInFile(
            LPCSTR, LPDIENUMEFFECTSINFILECALLBACK, LPVOID, DWORD) override
        {
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE WriteEffectToFile(
            LPCSTR, DWORD, LPDIFILEEFFECT, DWORD) override
        {
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE BuildActionMap(
            LPDIACTIONFORMATA, LPCSTR, DWORD) override
        {
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE SetActionMap(
            LPDIACTIONFORMATA, LPCSTR, DWORD) override
        {
            return DIERR_UNSUPPORTED;
        }

        HRESULT STDMETHODCALLTYPE GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA) override
        {
            return DIERR_UNSUPPORTED;
        }

    private:
        ~DualSenseDirectInputDevice() = default;

        static int AxisIndexFromOffset(DWORD offset) noexcept
        {
            switch (offset)
            {
            case FIELD_OFFSET(DIJOYSTATE, lX):  return 0;
            case FIELD_OFFSET(DIJOYSTATE, lY):  return 1;
            case FIELD_OFFSET(DIJOYSTATE, lZ):  return 2;
            case FIELD_OFFSET(DIJOYSTATE, lRx): return 3;
            case FIELD_OFFSET(DIJOYSTATE, lRy): return 4;
            case FIELD_OFFSET(DIJOYSTATE, lRz): return 5;
            default: return -1;
            }
        }

        void ApplyAxisRanges(DIJOYSTATE* state) noexcept
        {
            if (!state)
                return;
            LONG* axes[6] =
                {&state->lX, &state->lY, &state->lZ,
                 &state->lRx, &state->lRy, &state->lRz};

            for (size_t i = 0; i < axisRanges_.size(); ++i)
            {
                const LONG value = ClampLong(*axes[i], -1000, 1000);
                const double fraction = static_cast<double>(value + 1000) / 2000.0;
                const auto range = axisRanges_[i];
                *axes[i] = static_cast<LONG>(std::lround(
                    range.first + fraction * (range.second - range.first)));
            }
        }

        volatile LONG references_ = 1;
        volatile LONG firstStateLogged_ = 0;
        volatile LONG lastReturnedButtonMask_ = -1;
        DualSenseHidSource hid_;
        bool acquired_ = false;
        bool dataFormatSet_ = false;
        std::array<std::pair<LONG, LONG>, 6> axisRanges_{};
    };
}

namespace th075
{
    const GUID& DualSenseInstanceGuid() noexcept
    {
        return kDualSenseInstance;
    }

    const GUID& DualSenseProductGuid() noexcept
    {
        return kDualSenseProduct;
    }

    bool IsDualSenseConnected() noexcept
    {
        std::wstring path;
        return FindDualSensePath(path);
    }

    void FillDualSenseInstance(DIDEVICEINSTANCEA* instance) noexcept
    {
        if (!instance)
            return;

        ZeroMemory(instance, sizeof(*instance));
        instance->dwSize = sizeof(*instance);
        instance->guidInstance = kDualSenseInstance;
        instance->guidProduct = kDualSenseProduct;
        instance->dwDevType = DI8DEVTYPE_GAMEPAD |
            (DI8DEVTYPEGAMEPAD_STANDARD << 8);
        instance->guidFFDriver = {};
        lstrcpynA(instance->tszInstanceName, "Sony DualSense (HID)", MAX_PATH);
        lstrcpynA(instance->tszProductName, "Sony DualSense", MAX_PATH);
        instance->wUsagePage = kUsagePageGenericDesktop;
        instance->wUsage = kUsageGamePad;
    }

    HRESULT CreateDualSenseDevice(LPDIRECTINPUTDEVICE8A* output) noexcept
    {
        if (!output)
            return E_POINTER;
        *output = nullptr;

        Trace("CreateDualSenseDevice requested");
        auto* device = new (std::nothrow) DualSenseDirectInputDevice();
        if (!device)
        {
            Trace("CreateDualSenseDevice failed: out of memory");
            return E_OUTOFMEMORY;
        }

        const HRESULT result = device->Initialize();
        if (FAILED(result))
        {
            th075::diag::Writef("CreateDualSenseDevice initialization failed; hr=0x%08lX",
                                static_cast<unsigned long>(result));
            device->Release();
            return result;
        }

        *output = device;
        void* vtable = *reinterpret_cast<void**>(device);
        th075::diag::Writef(
            "CreateDualSenseDevice succeeded: object=%p vtable=%p outputSlot=%p",
            device, vtable, output);
        return DI_OK;
    }
}
