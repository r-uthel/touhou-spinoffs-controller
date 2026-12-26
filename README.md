# Touhou Spinoffs Controller

An in-process, game-folder controller compatibility project for Touhou fighting-game spinoffs, beginning with **Touhou 7.5 / Immaterial and Missing Power (TH075)**.

The immediate target is an English-patched v1.11 installation and a Sony DualSense controller. The intended result is a drop-in modification loaded with the game, allowing the game itself to read controller input through its existing DirectInput path. No external mapper, keyboard emulation, Steam Input dependency, or separate launcher is intended.

> **Latest development build: v0.2.5 native-slot routing (CI verified).** Fixes the `DIPROP_RANGE` pseudo-GUID crash, replaces the native DualSense entry in-place with the HID-backed device (preserving its enumeration index), corrects axis usage metadata, and logs button transitions only when the state changes.

**Want to play?** Start with the [DualSense playing guide](docs/PLAYING_WITH_DUALSENSE.md) for setup and the recommended button layout (A = Circle, B = Cross, C = Square, D = Triangle).

## Goals

- Load automatically inside `th075.exe` from the game folder.
- Preserve the installed DirectInput 8 proxy behavior, including `AllowWindowsKey`.
- Make the DualSense available as a conventional DirectInput game controller.
- Prefer the game's native DirectInput enumeration and state path where possible.
- Expose an in-process HID-backed DirectInput device for the DualSense without installing a driver or launching an external mapper.
- Preserve analog axes, D-pad, face buttons, simultaneous diagonals, foreground/exclusive acquisition, and existing keyboard input.
- Keep the original game executable and English translation untouched.
- Make builds reproducible and provide diagnostics for enumeration, acquisition, polling, and device-state failures.

## Current findings

- Main target: 32-bit `th075.exe`, 2,576,384 bytes.
- Target SHA-256: `BD441E99075436E8DCAD26F86FFCF5E6AAC4F58B0ED3EE7442E4CB39D8E22C98`. This matches the pinned Japanese TH075 v1.11 target hash in the upstream reconstruction.
- English patch documentation identifies translation v1.1 (2009-02-28) and requires base game v1.11.
- DualSense USB identity: VID `054C`, PID `0CE6`.
- The installed game-folder `DINPUT8.dll` proxy is loaded in the actual game process. The system DirectInput DLL is also loaded.
- Reconstructed game input enumerates `DI8DEVCLASS_GAMECTRL`, requests `c_dfDIJoystick`, polls, and reads `DIJOYSTATE`.
- TH075's built-in defaults set each player's signed `InputBindingKeys.device` field to `-1`, which selects keyboard input. Joystick input is read only when that field is nonnegative. Static analysis of `config_e.exe` found no explicit controller selector or DualSense-specific page, but it does enumerate attached DirectInput game controllers and auto-capture joystick axes/buttons while a binding field is being edited; captured bindings store the enumerated device index. This path has now been confirmed working by the user with the DualSense setup.

## Build

The Windows x86 workflow builds `dinput8.dll` from the proxy and HID-backed DirectInput modules using CMake and the Visual Studio toolchain. It links only Windows system libraries in addition to the statically linked MSVC runtime. CI build verified on 2026-12-26: PE32/x86, `DirectInput8Create` ordinal 1, imports `HID.DLL`, `SETUPAPI.dll`, `KERNEL32.dll`, and `USER32.dll`.

## Current DualSense implementation

- Detects the Sony DualSense HID gamepad collection by VID 054C / PID 0CE6.
- Replaces the native DualSense entry with the synthetic DirectInput 8 instance in the same enumeration position when Windows exposes a named DualSense and the HID collection is present. This preserves an existing saved numeric device index and avoids presenting two separate DualSense entries. If Windows does not expose a native DualSense entry, the synthetic device is appended.
- Creates an in-process `IDirectInputDevice8A` implementation for that instance.
- Reads HID input reports on a dedicated overlapped-I/O thread and parses the Windows HID report descriptor.
- Maps left/right sticks, analog triggers, D-pad hat, face buttons, shoulder buttons, Create, Options, stick clicks, PS, touchpad and mute into `DIJOYSTATE`.
- Preserves the proxy's observed `AllowWindowsKey` handling.

The user has confirmed that the controller now works in-game. TH075 defaults to keyboard (`device=-1`), so controller bindings must be captured and saved before play. The original `config_e.exe` has no visible controller picker; it captures generic DirectInput input when a binding field is edited. The preview does not provide force feedback or buffered DirectInput event data.

The published v0.2.0-preview DLL SHA-256 is `7B81B994861E3371E38B5E3F017A6070E231AD534486E6C06C671EEC86CEEC71`. Download it from the [GitHub release](https://github.com/r-uthel/touhou-spinoffs-controller/releases/tag/v0.2.0-preview).

See [docs/RECREATION_NOTES.md](docs/RECREATION_NOTES.md), [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), [docs/UPLOAD_CHECKLIST.md](docs/UPLOAD_CHECKLIST.md), [the static analysis of `config_e.exe`](docs/CONFIG_E_REVERSE_ENGINEERING.md), and [its dialog control layout](docs/config_e_dialog_layout.csv).

## Safety and asset policy

This repository has contained game executables and configuration binaries. Because it is public, switch it to **Private** before adding any further game installation files. Deleting files in a later commit does not remove them from Git history. Do not commit unique device instance strings, Bluetooth addresses, full local paths, additional game binaries, game archives, or copyrighted game assets.

No project license has been selected. Third-party code must not be copied into this repository until its exact source, license, and integration obligations have been reviewed.

## Reference project

The TH075 v1.11 reconstruction used for input-path research is [N0zoM1z0/th075](https://github.com/N0zoM1z0/th075), pinned to commit `cb940134723f677f1f398df3e5a35a1251c9c667`. Its source files are referenced, not vendored.


## Startup diagnostics

The diagnostics build writes `TH075-DInput8.log` to the Windows Downloads known folder. If Downloads is redirected, the log follows that location. It records proxy initialization, the exact INI path resolved beside `dinput8.dll`, whether that file exists, raw and effective setting values, DirectInput enumeration results, HID discovery/open/read, device acquisition, and the first successful state read. Unhandled exceptions include their code and fault address.

The synthetic HID device is disabled by default. First test ordinary startup with no configuration change. To opt in to the DualSense HID device, add this line under the existing `[Input]` section of `th075_rescaler.ini`:

```ini
EnableDualSenseHID=1
```

Remove the line or set it to `0` to bypass the synthetic HID device and use the original DirectInput forwarding path.


## Runtime findings and fixes

- The v0.2.3 crash was caused by calling `IsEqualGUID` on `DIPROP_RANGE`. DirectInput property identifiers are encoded pseudo-GUID pointer values; `IsEqualGUID` dereferenced the encoded address `0x4`. The implementation now compares the property identifier address directly, and the user's next log confirmed all six `DIPROP_RANGE` calls completed.
- TH075 enumerates every game-controller entry in order and stores joystick states by numeric device index. Before v0.2.5, the native DualSense was passed through and the synthetic DualSense was appended as an additional device. The new build substitutes the synthetic device at the native DualSense's original position.
- TH075's default configuration sets `device=-1`, so the game reads keyboard state rather than joystick state until a nonnegative controller index is written into the player's binding record in `config.ini`. The original `config_e.exe` has no explicit selector; its DirectInput capture path captures input from the active controller while a binding field is being edited. See [the static analysis](docs/CONFIG_E_REVERSE_ENGINEERING.md).
- Button state transition logs are event-only: the HID-decoded mask and the mask returned by `GetDeviceState` are logged only when they change; there is no per-frame telemetry.
