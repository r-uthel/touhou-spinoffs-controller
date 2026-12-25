# Research findings

Consolidated from user-provided local diagnostics on 2026-12-26. This document distinguishes verified observations from inferences and open questions. Full local filesystem paths, unique device instance strings, Bluetooth addresses, and audio endpoint GUIDs are intentionally omitted because this repository is public.

## 1. Target game identity

### Verified from the local installation

| Item | Value |
| --- | --- |
| Main target | English-patched Touhou 7.5 / Immaterial and Missing Power |
| Base executable | `th075.exe` |
| Executable size | 2,576,384 bytes |
| Executable SHA-256 | `BD441E99075436E8DCAD26F86FFCF5E6AAC4F58B0ED3EE7442E4CB39D8E22C98` |
| Translation readme | `th075e_readme.txt` |
| Translation version in readme | 1.1, dated 2009-02-28 |
| Required base version in readme | TH075 v1.11 |
| Translation module | `th075e.dll`, loaded by the game |

The executable hash matches the pinned Japanese TH075 v1.11 target hash documented by the upstream reconstruction project.

References:
- [Upstream target declaration](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/AGENTS.md)
- [Upstream reconstruction handoff](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/docs/RE_HANDOFF.md)

A separate Trial2 executable exists in the user's collection but is not the target for this project.

## 2. DualSense identity

Verified controller USB identity:
- Vendor ID: `054C` (Sony)
- Product ID: `0CE6` (DualSense)
- Windows exposes a HID game-controller interface.
- The user's Windows controller test reports working buttons and axes.

Only the VID/PID pair is recorded. Unique Windows instance paths, Bluetooth MAC address, container IDs, and audio endpoint GUIDs are intentionally omitted.

## 3. Existing proxy and runtime modules

### Game-folder modules loaded by the actual game process

| Module | Location category | SHA-256 | Observation |
| --- | --- | --- | --- |
| `DINPUT8.dll` | Game folder | `DC1DFC1021EFC5B894008A19CED2C2D1366E444F5AF7016F0E233C2DCD5009FC` | Existing TH075-specific DirectInput 8 proxy; loaded by the game |
| `d3d8.dll` | Game folder | `AA24E4F4F310DBC57204EE82ADFF5B0F6CC541ECE0CE26602C5C79DA19C00528` | Existing rescaler DLL; loaded by the game |
| `th075e.dll` | Game folder | `26AE9F831508F6A9423834DB5ECCC04B78FB55B0AEEB029AEBAFF8F7CB9BE47D` | English translation module; loaded by the game |

### System modules observed in the same process

The runtime list also contained system `dinput8.dll`, `d3d8.dll`, `d3d8thk.dll`, `WINMM.dll`, `winmmbase.dll`, and `HID.DLL`. No XInput module appeared in the captured module list.

This is a module observation, not proof that the game calls every API exported by those modules. The reconstructed input source is stronger evidence for the game's DirectInput calls.

### Existing game-folder DirectInput proxy behavior

Static strings/symbols observed in the installed `DINPUT8.dll` include:

- `DirectInput8Create`
- `ProxyDI8::EnumDevices`
- `ProxyDI8::CreateDevice`
- `ProxyDevice::GetDeviceState`
- `ProxyDevice::Poll`
- `ProxyDevice::GetCapabilities`
- `ProxyDevice::SetCooperativeLevel`
- `ProxyDevice::CreateEffect`

The proxy forwards to system DirectInput and adjusts cooperative-level flags by stripping `DISCL_NOWINKEY` when `th075_rescaler.ini` has `[Input] AllowWindowsKey=1`.

**Integration constraint:** do not replace this DLL with a generic proxy. Preserve its forwarding, COM interface coverage, and rescaler-related cooperative-level adjustment.

The exact source code and build project for this proxy have not yet been supplied.

## 4. Reconstructed TH075 DirectInput path

Reference repository: [N0zoM1z0/th075](https://github.com/N0zoM1z0/th075), pinned to commit `cb940134723f677f1f398df3e5a35a1251c9c667).

Relevant upstream source:
- [InputDevice.cpp](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/src/input/InputDevice.cpp)
- [InputJoystick.cpp](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/src/input/InputJoystick.cpp)
- [InputJoystick.hpp](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/src/input/InputJoystick.hpp)
- [InputMapping4388D0.hpp](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/src/input/InputMapping4388D0.hpp)
- [GameConfigStorage.hpp](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/src/config/GameConfigStorage.hpp)
- [WinMainF1171.cpp](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/src/platform/WinMainF1171.cpp)

The reconstructed source shows that the game:
1. Calls `DirectInput8Create` for `IID_IDirectInput8A`.
2. Calls `IDirectInput8A::EnumDevices` with `DI8DEVCLASS_GAMECTRL` and `DIEDFL_ATTACHEDONLY`.
3. Creates an `IDirectInputDevice8A` for each enumerated device.
4. Requests `c_dfDIJoystick` (legacy `DIJOYSTATE` format).
5. Sets `DISCL_EXCLUSIVE | DISCL_FOREGROUND`.
6. Enumerates axes and requests a range of -1000 to +1000.
7. Calls `Poll()`, then `GetDeviceState(sizeof(DIJOYSTATE), ...)`.

The game keeps joystick device objects and a corresponding `DIJOYSTATE` array. This is the expected compatibility contract for the first implementation.

The source also creates a separate keyboard device using `c_dfDIKeyboard` with nonexclusive foreground cooperation. Keyboard behavior must not regress.

## 5. Configuration file observations

The observed `config.ini` is 90 bytes. The two player binding records are each 40 bytes (0x28), consistent with `sizeof(InputBindingKeys) == 0x28` in the reconstruction.

The reconstructed structure is:

```cpp
struct InputBindingKeys {
    signed char device;
    unsigned char unknown001[3];
    int left, right, up, down;
    int buttons[5]; // A, B, C, D, then pause/cancel
};
```

Both records in the user's file begin with byte `0xFF`. Interpreted as the declared signed byte, that is -1. The remaining fields contain keyboard scan-code values.

**Unverified:** the precise meaning of -1 in the game's configuration logic, the valid device-index range, and whether this field is the immediate reason controller input is not accepted. Do not treat changing that byte to zero as a confirmed fix.

## 6. Configuration utilities

The installation includes Japanese and English configuration executables plus `config_loader.exe`. Static strings from the configuration executable include `DirectInput8Create`, `DINPUT8.dll`, and `PAD%d-%d`.

The user reports that no configuration executable offers usable controller/device selection or button assignment in their environment. No successful GUI capture or physical-button assignment has been verified. The project must not depend on the configuration GUI being able to configure the DualSense.

## 7. Current blockers

- Source code and project files for the installed TH075 `DINPUT8.dll` proxy are missing.
- Need a diagnostic enumeration trace from inside the game's DirectInput calls: device GUID/name/product and vendor IDs, enumeration order, CreateDevice result, cooperative-level result, and Acquire/Poll/GetDeviceState HRESULTs.
- Need to establish whether native system DirectInput already enumerates the DualSense in a format the game can consume.
- Need to confirm the config device field's semantics from upstream load/update code or runtime observation.
- Need the existing proxy's export table, architecture, dependencies, and compiler/toolchain before rebuilding it.

## Evidence labels

- **Verified local:** user-supplied PowerShell output, hashes, module list, static strings, and config byte dump.
- **Verified upstream source:** pinned TH075 reconstruction source files linked above.
- **Inference:** conclusions drawn from structure layout or proxy strings but not demonstrated by runtime behavior.
- **Open:** facts requiring missing source, runtime trace, or further inspection.
