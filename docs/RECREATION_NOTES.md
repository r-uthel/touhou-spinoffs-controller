# Existing DLL recreation notes

## Scope

This is a **clean-room behavioral recreation**, not a byte-identical rebuild of the uploaded 477,217-byte DLL. The original source and original project files were not supplied. The replacement is intended to preserve the observed public contract and the behavior needed by TH075 and its existing rescaler configuration.

## Binary facts confirmed from the uploaded DLL

- PE architecture: x86 (IMAGE_FILE_MACHINE_I386).
- Export: `DirectInput8Create`, ordinal 1.
- No additional named exports were found.
- The imported modules include Kernel32 and Microsoft UCRT API-set DLLs.
- Static strings supplied/observed for the existing proxy identify a TH075-specific DirectInput 8 proxy, ANSI interface wrappers, and logging around `SetCooperativeLevel`.
- The current runtime module trace showed the game-folder proxy and system DirectInput DLL both loaded in the game process.

The repository source implementation intentionally avoids linking against `dinput8.lib`; it loads the architecture-matched system DLL from the Windows system directory to avoid recursive loading of the game-folder proxy.

## Recreated behavior in this first source pass

- Single exported entry point: `DirectInput8Create` at ordinal 1.
- Dynamic forwarding to the system `dinput8.dll`.
- ANSI `IDirectInput8A` wrapper for the interface used by reconstructed TH075 source.
- ANSI `IDirectInputDevice8A` wrapper for devices created through that interface.
- Every method in those two interfaces forwards to the original system COM object except `SetCooperativeLevel`.
- `SetCooperativeLevel` strips `DISCL_NOWINKEY` only when `[Input] AllowWindowsKey=1` is read from `th075_rescaler.ini`.
- The INI setting is read when cooperative level is set, rather than baked into the build.
- Unknown interface requests are passed through unwrapped to avoid returning an incompatible vtable.
- Trace messages are emitted only when `TH075_DINPUT8_TRACE` is set.

## Deliberate limitations of this first pass

- It wraps ANSI DirectInput 8 interfaces. Wide-character and older top-level DirectInput interfaces are forwarded untouched.
- It does not yet emulate a DualSense if system DirectInput fails to expose a usable game controller.
- It does not yet recreate unknown behaviors that may exist in the original proxy beyond the confirmed forwarding and `AllowWindowsKey` flag adjustment.
- It has not yet been built or tested in the user's exact installation.

## Validation required before installation

1. Build x86 Release and verify the export name and ordinal.
2. Compare startup, rescaler/window behavior, and `AllowWindowsKey` behavior against the original DLL.
3. Verify DirectInput device enumeration, creation, cooperative level, acquisition, polling, and `DIJOYSTATE` values.
4. Verify keyboard input and any other DirectInput consumers.
5. Add the HID-backed DirectInput compatibility device only after native enumeration results demonstrate that it is necessary.

Do not overwrite the only copy of the original DLL. The installer must make a byte-verified backup and provide a tested rollback path.
