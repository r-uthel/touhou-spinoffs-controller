# Architecture and implementation plan

## Goal

Make the DualSense available to Touhou 7.5 as a normal DirectInput 8 game controller **inside the game's process**, using the already-installed game-folder `dinput8.dll` proxy as the integration point.

The target game requests the legacy `DIJOYSTATE` data format. The patch must satisfy that contract without changing the original executable or requiring a separate launcher.

## Do not assume a virtual controller is required

The game already enumerates DirectInput game controllers. The user's current proxy already wraps `IDirectInput8A` and `IDirectInputDevice8A` interfaces. Before adding another backend, instrument the existing proxy and establish:

1. Whether system DirectInput `EnumDevices(DI8DEVCLASS_GAMECTRL, DIEDFL_ATTACHEDONLY)` reports the DualSense.
2. Whether `CreateDevice` succeeds for that device.
3. Whether it can be acquired under the game's exclusive/foreground cooperative level.
4. Whether `Poll` and `GetDeviceState(sizeof(DIJOYSTATE))` return useful state.
5. Whether the game's saved device selector chooses the returned device.

This diagnostic-first approach avoids building a synthetic device unnecessarily.

## Preferred implementation stages

### Stage 0 — preserve and understand the current proxy

- Obtain the exact source tree and build project for the installed TH075 `DINPUT8.dll`.
- Record exports, architecture, compiler version, dependencies, and build flags.
- Rebuild it unchanged and compare exports/behavior before touching controller code.
- Preserve forwarding to the system `dinput8.dll`.
- Preserve current `SetCooperativeLevel` handling for `DISCL_NOWINKEY` and `AllowWindowsKey`.
- Preserve all currently proxied DirectInput interface versions and methods.

No replacement DLL should be deployed until this stage is reproducible.

### Stage 1 — add opt-in diagnostics

Add a small file logger controlled by a config flag, disabled by default in release builds. Log only the minimum necessary data:

- DirectInput object creation and interface version.
- Enumeration callback entries (GUIDs, device type, product/vendor IDs, capabilities).
- Device creation HRESULTs.
- Data-format and cooperative-level HRESULTs.
- Acquire, Poll, and GetDeviceState HRESULTs.
- Device object and selected index mapping.
- Compact state snapshots when diagnostic mode is enabled.

Avoid logging every frame. Use rate limiting and transition-based logging so diagnostics cannot materially affect input latency.

### Stage 2 — test native DirectInput

If DirectInput already exposes the DualSense and its state is valid, keep the native device path. Fix selection/configuration only if evidence proves the game is selecting no device or the wrong enumeration index.

If enumeration succeeds but state format or acquisition behavior is incompatible, add the smallest necessary normalization in the existing proxy.

### Stage 3 — add an in-process HID-backed DirectInput device only if required

If the native DirectInput device is missing or unusable, add a proxy-provided virtual `IDirectInputDevice8A` implementation backed by Windows HID reads for the DualSense.

The virtual device must:
- Appear through `IDirectInput8A::EnumDevices` as a joystick/game controller.
- Have a stable synthetic instance GUID and product identity.
- Be creatable through `IDirectInput8A::CreateDevice`.
- Implement correct COM lifetime and reference counting.
- Support the `c_dfDIJoystick` format requested by TH075.
- Return a complete, initialized `DIJOYSTATE` for every successful `GetDeviceState`.
- Implement `Poll`, `Acquire`, `Unacquire`, `GetDeviceInfo`, `GetCapabilities`, `SetDataFormat`, `SetProperty`, and cooperative-level behavior required by the game.
- Preserve the game's axis range (-1000 to +1000).
- Normalize triggers and sticks consistently, with configurable deadzone.
- Preserve D-pad as a hat or expose it as directional state without losing diagonals.
- Map face buttons and other buttons deterministically.
- Return correct DirectInput HRESULTs; never report success for unsupported operations without valid output.

The virtual device is a process-local COM object. Do not install a kernel driver or create a global virtual gamepad.

### Stage 4 — installation and rollback

- Ship only the rebuilt proxy and required new dependencies, with manifest and checksums.
- Never overwrite the user's only copy of the existing proxy.
- Installer/patcher must create a verified backup and support restoration.
- Do not package the game executable, translation DLL, data archives, or copyrighted assets.

## Planned module boundaries

Names are proposals; implementation files do not exist yet.

| Module | Responsibility |
| --- | --- |
| `proxy/DirectInput8Proxy` | Existing export and COM forwarding layer |
| `directinput/DeviceEnumeration` | Native pass-through plus optional synthetic-device entry |
| `directinput/VirtualJoystickDevice` | DirectInput 8 device COM implementation |
| `dualsense/HidDevice` | Locate/open supported HID interface and read reports |
| `dualsense/ReportDecoder` | Decode buttons, hat, axes, and triggers |
| `common/Diagnostics` | Rate-limited logging and HRESULT formatting |
| `install/BackupAndRestore` | Optional safe install/restore tooling |

## Build constraints

- The target process is 32-bit; the loaded proxy must be x86.
- Build as a Windows DLL with the same export names/ordinals expected by the current game-folder proxy.
- Preserve current dependencies and runtime model; do not add SDL or another library until the existing source/build has been inspected and a concrete need established.
- Prefer a self-contained build with pinned dependencies and no network access at runtime.
- No release binary is valid until tested against the user's exact proxy baseline and English-patched target installation.

## Acceptance criteria

1. Game starts normally with modified DLL.
2. Rescaler and window behavior remain unchanged.
3. `AllowWindowsKey` behavior remains unchanged.
4. Controller appears in game's DirectInput enumeration.
5. Controller is created, acquired, polled, and read without repeated errors.
6. Left stick and D-pad produce all eight directions, including diagonals.
7. Face buttons and required shoulder/options buttons map correctly.
8. Keyboard input continues working.
9. Focus loss/regain does not leave the device stuck or produce permanently held buttons.
10. Unplug/reconnect and USB/Bluetooth mode changes fail safely.
11. No measurable input lag, excessive CPU use, or unbounded diagnostic logging.
12. Original proxy can be restored exactly from backup.
