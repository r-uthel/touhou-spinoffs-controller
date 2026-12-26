# Project status

## Current phase

**Phase 2: in-process DualSense HID-backed DirectInput implementation — source committed; CI and game validation pending.**

The proxy now has a synthetic joystick path instead of only forwarding native DirectInput objects. It is intended to let TH075 open the Sony DualSense directly through the game's existing DirectInput 8 calls.

## Verified baseline

- [x] Main target is English-patched TH075 requiring base v1.11.
- [x] Main `th075.exe` SHA-256 matches the pinned Japanese TH075 v1.11 target hash.
- [x] User's DualSense USB HID identity is VID 054C / PID 0CE6.
- [x] The installed game-folder `DINPUT8.dll` proxy is loaded inside the actual game process.
- [x] System DirectInput 8 DLL is also loaded.
- [x] Reconstructed TH075 source shows DirectInput 8 joystick enumeration, acquisition, polling, and `DIJOYSTATE` reads.

## Implemented in source — not yet runtime-verified

- [x] Dynamic forwarding to the system `dinput8.dll`.
- [x] Existing ANSI DirectInput 8 interface wrappers.
- [x] Conditional `DISCL_NOWINKEY` removal based on `[Input] AllowWindowsKey`.
- [x] HID discovery for Sony VID 054C / PID 0CE6 and Generic Desktop Game Pad / Joystick collections.
- [x] Synthetic DirectInput game-controller enumeration with a stable instance GUID.
- [x] Synthetic `IDirectInputDevice8A` creation, acquisition, polling and `DIJOYSTATE` reads.
- [x] Descriptor-driven HID value/button parsing instead of fixed USB report byte offsets.
- [x] Left/right stick axes, L2/R2 axes, hat-switch D-pad, and 15 button usages mapped into the legacy joystick state.
- [x] Axis range handling for the six `DIJOYSTATE` axes.

## Not yet verified / known limitations

- [ ] Windows x86 CI build of the new HID-backed code.
- [ ] The HID interface can be opened while TH075 is running.
- [ ] TH075's device selector chooses the synthetic GUID rather than the existing unassigned `device == -1` record.
- [ ] The target game receives live axes, buttons and all eight D-pad directions.
- [ ] Keyboard, rescaler, window behavior and `AllowWindowsKey` remain unchanged with this new build.
- [ ] Unplug/reconnect, focus loss/regain, and USB/Bluetooth transitions recover safely.
- No force-feedback output or buffered `GetDeviceData` queue is implemented.
- This is a clean-room behavioral implementation, not a byte-identical rebuild of the original proxy.

## Previous baseline

- Release: https://github.com/r-uthel/touhou-spinoffs-controller/releases/tag/v0.1.0-preview
- DLL SHA-256: `923C8B654B4BB8F8B09DA1484EE5F542C0A5B913BA3A5B0A6754AF9636EE5B8D`

The v0.1.0 preview is only a DirectInput forwarding baseline and does not contain the DualSense implementation.

## Test procedure for the next preview

1. Build the x86 DLL and verify its exports and imports.
2. In a copied game directory, replace only the copied `dinput8.dll`; keep the original and the existing `d3d8.dll` rescaler untouched.
3. Set `TH075_DINPUT8_TRACE=1` before launching the game and capture DebugView / debugger output.
4. Confirm the synthetic device appears in controller enumeration and can be selected in the game configuration.
5. Test left stick, D-pad diagonals, face buttons, shoulders, triggers, focus loss and reconnect.
6. Compare keyboard, rescaler/window behavior and `AllowWindowsKey` against the original installation.
