#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define DIRECTINPUT_VERSION 0x0800

#include <windows.h>
#include <dinput.h>

namespace th075
{
    // Read AllowWindowsKey from the INI beside the loaded proxy DLL.
    bool AllowWindowsKeySetting() noexcept;

    // Stable identity for the process-local DualSense HID-backed DirectInput device.
    const GUID& DualSenseInstanceGuid() noexcept;
    const GUID& DualSenseProductGuid() noexcept;

    // Scans present HID interfaces for Sony VID 054C / PID 0CE6 and a gamepad collection.
    bool IsDualSenseConnected() noexcept;

    // Creates a DirectInput 8 ANSI joystick object backed by the connected DualSense.
    HRESULT CreateDualSenseDevice(LPDIRECTINPUTDEVICE8A* output) noexcept;

    // Fills the descriptor used when the synthetic device is enumerated.
    void FillDualSenseInstance(DIDEVICEINSTANCEA* instance) noexcept;
}
