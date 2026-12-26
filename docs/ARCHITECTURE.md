# Architecture and implementation plan

## In-process design

The game continues to call its existing DirectInput 8 API. The game-folder `dinput8.dll` proxy forwards native DirectInput calls as before and adds one process-local synthetic joystick for the connected DualSense.

No external mapper, keyboard emulation, Steam Input, kernel driver, virtual bus driver, or separate launcher is used.

## Device discovery and identity

- Enumerate present HID interfaces using SetupAPI and the HID class GUID.
- Match Sony VID `054C` / PID `0CE6`.
- Verify that the top-level collection is Generic Desktop / Game Pad or Joystick.
- Expose one synthetic DirectInput joystick using a stable project GUID.
- Intercept `CreateDevice` only for that synthetic GUID; all other device creation remains on the system DirectInput implementation.

The synthetic device is appended after system-provided game-controller devices. If the native stack already exposes the DualSense, the list can contain both native and synthetic entries.

## HID report handling

- Open the matching gamepad collection for overlapped input.
- Read reports on a dedicated thread; the game thread only copies the most recent complete state.
- Use `HidP_GetCaps`, `HidP_GetValueCaps`, `HidP_GetButtonCaps`, `HidP_GetUsageValue`, and `HidP_GetUsages` to decode the device's own report descriptor.
- Do not depend on fixed USB report offsets. The HID parser uses the descriptor's report IDs and collection metadata.
- Map the six Generic Desktop axes into the six `DIJOYSTATE` axes, with the left stick on X/Y, the right stick on Rx/Ry, and L2/R2 on Z/Rz.
- Map the hat switch to DirectInput POV angles, including diagonal positions.
- Map the 15 button usages to a stable DirectInput button order.

The descriptor-driven path is intended to accommodate the different USB and Bluetooth report layouts exposed by Windows, but Bluetooth has not yet been tested.

## DirectInput contract

The synthetic `IDirectInputDevice8A` supports the TH075 legacy path:

1. `SetDataFormat(c_dfDIJoystick)`
2. `SetCooperativeLevel`
3. `Acquire`
4. `Poll`
5. `GetDeviceState(sizeof(DIJOYSTATE))`
6. `Unacquire`

It reports six absolute axes, 15 buttons and one POV hat. Axis ranges default to -1000..1000 and honor `DIPROP_RANGE`.

Force feedback, buffered object events and image-info APIs are not implemented. Unsupported calls return an error rather than claiming successful output.

## Preserving existing behavior

- The system `dinput8.dll` is loaded from the Windows system directory to avoid proxy recursion.
- All non-synthetic device creation and enumeration continue to the system implementation.
- Existing wrappers continue to forward the original DirectInput calls.
- `[Input] AllowWindowsKey=1` continues to remove `DISCL_NOWINKEY` on both forwarded and synthetic device cooperative-level requests.
- The original `d3d8.dll` rescaler and game files are not modified by the build.

## Current validation requirements

The CI build can verify compilation, x86 PE architecture, export ordinal and static runtime dependencies. It cannot verify real controller input.

A separate copied game folder must be used to test enumeration, device selection, live state values, keyboard, rescaler behavior, focus transitions and unplug/reconnect before calling this a working TH075 patch.
