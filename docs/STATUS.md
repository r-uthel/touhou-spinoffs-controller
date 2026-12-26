# Project status

## Current phase

**Phase 2: in-process DualSense HID-backed DirectInput implementation — x86 CI build verified; runtime testing pending.**

The proxy now exposes a process-local synthetic DirectInput gamepad for the Sony DualSense. TH075 can reach it through its existing DirectInput 8 enumeration and device-creation calls; actual selection and live input remain to be verified in the user's installation.

## Verified baseline

- [x] Main target is English-patched TH075 requiring base v1.11.
- [x] Main `th075.exe` SHA-256 matches the pinned Japanese TH075 v1.11 target hash.
- [x] User's DualSense USB HID identity is VID 054C / PID 0CE6.
- [x] The installed game-folder `DINPUT8.dll` proxy is loaded inside the actual game process.
- [x] System DirectInput 8 DLL is also loaded.
- [x] Reconstructed TH075 source shows DirectInput 8 joystick enumeration, acquisition, polling, and `DIJOYSTATE` reads.
- [x] New HID-backed source compiles as a Windows x86 DLL in GitHub Actions.
- [x] PE verification passes: PE32/x86, export `DirectInput8Create` ordinal 1.
- [x] Static import inspection: `HID.DLL`, `SETUPAPI.dll`, `KERNEL32.dll`, `USER32.dll`.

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

- [ ] TH075 selects the synthetic GUID through its configuration/device selector.
- [ ] The HID interface can be opened while TH075 is running.
- [ ] The target game receives live axes, buttons and all eight D-pad directions.
- [ ] Keyboard, rescaler, window behavior and `AllowWindowsKey` remain unchanged with this build.
- [ ] Unplug/reconnect, focus loss/regain, and USB/Bluetooth transitions recover safely.
- No force-feedback output or buffered `GetDeviceData` queue is implemented.
- This is a clean-room behavioral implementation, not a byte-identical rebuild of the original proxy.

## CI build artifact

- Workflow run: https://github.com/r-uthel/touhou-spinoffs-controller/actions/runs/51935161445
- Artifact name: `th075-dualsense-hid-x86-preview`
- Build SHA-256: `732F219FDF2FDC2309C3398D2F28927932637498FAC9B58218D56315A99CF826`

The v0.1.0 preview remains available at https://github.com/r-uthel/touhou-spinoffs-controller/releases/tag/v0.1.0-preview. It is only a DirectInput forwarding baseline and does not contain the DualSense implementation.

## Test procedure

1. Use a copied game directory. Replace only that copy's `dinput8.dll`; keep the original DLL backed up and leave `d3d8.dll` unchanged.
2. Connect the DualSense over USB before launching the game.
3. Confirm the synthetic device appears in the game configuration and select it if the UI offers a controller list.
4. Test left/right stick movement, D-pad diagonals, face buttons, shoulders and triggers.
5. Check keyboard input, rescaler/window behavior, focus loss and regain.
6. If input is still absent, launch with `TH075_DINPUT8_TRACE=1` and capture OutputDebugString messages using DebugView or a debugger.

Do not install this over the only copy of the original DLL. Runtime success has not yet been established.
