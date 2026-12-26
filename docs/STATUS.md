# Project status

## Current phase

**Phase 2: in-process DualSense HID-backed DirectInput implementation — v0.2.0-preview published; runtime testing pending.**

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

## Published v0.2.0-preview

- Release: https://github.com/r-uthel/touhou-spinoffs-controller/releases/tag/v0.2.0-preview
- Workflow run: https://github.com/r-uthel/touhou-spinoffs-controller/actions/runs/51935382033
- DLL SHA-256: `7B81B994861E3371E38B5E3F017A6070E231AD534486E6C06C671EEC86CEEC71`
- PE: 32-bit x86, `DirectInput8Create` ordinal 1.
- Imports: `HID.DLL`, `SETUPAPI.dll`, `KERNEL32.dll`, `USER32.dll`.

## Test procedure

1. Use a copied game directory. Replace only that copy's `dinput8.dll`; keep the original DLL backed up and leave `d3d8.dll` unchanged.
2. Connect the DualSense over USB before launching the game.
3. Confirm the synthetic device appears in the game configuration and select it if the UI offers a controller list.
4. Test left/right stick movement, D-pad diagonals, face buttons, shoulders and triggers.
5. Check keyboard input, rescaler/window behavior, focus loss and regain.
6. If input is still absent, launch with `TH075_DINPUT8_TRACE=1` and capture OutputDebugString messages using DebugView or a debugger.

Do not install this over the only copy of the original DLL. Runtime success has not yet been established.


## Published v0.2.1 diagnostics preview

- Release: https://github.com/r-uthel/touhou-spinoffs-controller/releases/tag/v0.2.1-diagnostics-preview
- Workflow run: https://github.com/r-uthel/touhou-spinoffs-controller/actions/runs/51937388121
- DLL SHA-256: `fd533781AE8C23CAC8AB972E328D46405381F0AFC81B4587F167404C0BD72D85`
- PE: 32-bit x86; `DirectInput8Create` exported at ordinal 1.
- CI compilation and PE verification: passed.
- Synthetic DualSense HID injection: disabled by default; opt in with `[Input] EnableDualSenseHID=1`.

The diagnostics follow-up adds:
- A log at the Windows Downloads known folder: \`TH075-DInput8.log\` (including redirected Downloads locations).
- Proxy entry, system DirectInput loading, device enumeration/creation, HID discovery/open/read, acquisition and first successful state-read markers.
- A chained unhandled-exception filter that records exception code, fault address, access-violation operation/target, and last-error value.
- \`[Input] EnableDualSenseHID=0\` in \`th075_rescaler.ini\` to bypass the synthetic HID device while preserving system DirectInput forwarding.
- C++ allocation exceptions in HID enumeration and the HID reader thread are caught and logged rather than escaping those boundaries.

This build is a diagnostic follow-up to the reported startup crash after v0.2.0-preview. Logging helps isolate the failure; it does not prove that the crash has been fixed. Test only in a separate game copy.


**Startup-safe default:** the synthetic DualSense HID device defaults to disabled in v0.2.1 diagnostics preview. Set ` [Input] EnableDualSenseHID=1 ` in `th075_rescaler.ini` to enable it. This isolates ordinary startup from HID injection while collecting baseline diagnostics.


## Published v0.2.2 configuration-path fix

- Release: https://github.com/r-uthel/touhou-spinoffs-controller/releases/tag/v0.2.2-config-path-fix
- Workflow run: https://github.com/r-uthel/touhou-spinoffs-controller/actions/runs/51938604755
- DLL SHA-256: `3E0F73EDDB690987592F9515C1D46A53E42B2D267971D5DD3335364A57AA42C7`
- PE: 32-bit x86; `DirectInput8Create` exported at ordinal 1.
- Windows x86 compilation and PE verification: passed.

- The configuration file is resolved beside the loaded `dinput8.dll`, not relative to the process working directory.
- Startup diagnostics record the exact resolved INI path, file existence, raw setting strings, and effective values for `AllowWindowsKey` and `EnableDualSenseHID`.
- DirectInput enumeration diagnostics record the requested device class and flags, native HRESULT, and number of native device callbacks.
- The synthetic HID device remains opt-in by default. Set `EnableDualSenseHID=1` under `[Input]` in the INI beside the proxy to enable it.
- The x86 build compiled and passed PE export/import verification. Runtime behavior with the user's game and controller remains to be retested.

Release publication is being prepared after the CI-verified configuration-path fix.


## v0.2.3 DirectInput contract diagnostics — in progress

The latest user log establishes:
- Configuration resolution now succeeds and both input settings are effectively `1`.
- Native DirectInput enumeration succeeds with two native game-controller callbacks.
- Sony VID 054C / PID 0CE6 HID gamepad collection is detected and opened.
- Synthetic device creation returns `DI_OK`.
- A first HID input report is decoded.
- The game then raises an access violation reading address `0x00000004`, immediately after the synthetic `CreateDevice` return. This is a device hand-off / immediate DirectInput contract failure, not a HID detection failure.

The v0.2.3 diagnostic build logs the focused post-creation DirectInput methods and faulting module/RVA. It avoids continuous poll/axis logging.
