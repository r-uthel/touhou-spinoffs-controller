# Project status

## Current phase

**Phase 1: clean-room DirectInput proxy recreation — v0.1.0-preview published.**

The project now has a first-pass x86 proxy implementation and a Windows CI build workflow. It is not yet a tested replacement for the user's installed DLL.

## Verified

- [x] Main target is English-patched TH075 requiring base v1.11.
- [x] Main `th075.exe` SHA-256 matches the pinned Japanese TH075 v1.11 target hash.
- [x] DualSense HID controller interface is present; USB VID/PID is 054C:0CE6.
- [x] Current game-folder `DINPUT8.dll` proxy is loaded inside the actual game process.
- [x] System DirectInput 8 DLL is also loaded.
- [x] Existing game-folder `d3d8.dll` rescaler is loaded.
- [x] English patch module `th075e.dll` is loaded.
- [x] Reconstructed TH075 source shows DirectInput 8 joystick enumeration, acquisition, polling, and `DIJOYSTATE` reads.
- [x] Uploaded proxy binary is x86 and exports `DirectInput8Create` at ordinal 1.

## Implemented in source (not yet runtime-verified)

- [x] Dynamic loading of the system `dinput8.dll` without linking to the local proxy.
- [x] ANSI DirectInput 8 interface wrapper.
- [x] ANSI DirectInput Device 8 wrapper with method forwarding.
- [x] Conditional `DISCL_NOWINKEY` removal based on `[Input] AllowWindowsKey`.
- [x] Export definition for `DirectInput8Create` ordinal 1.
- [x] Windows x86 GitHub Actions build workflow.

## Inferred / not yet proven

- [ ] Config record `device == -1` may indicate an unassigned controller; exact semantics have not been established.
- [ ] Native DirectInput may already enumerate the DualSense; no in-process enumeration trace has been captured.
- [ ] The existing proxy's behavior beyond the confirmed forwarding and Win-key flag adjustment has not been fully reconstructed.
- [ ] A HID-backed virtual DirectInput device may be needed if native enumeration is inadequate.

## Blockers

- [x] Confirm the x86 source build succeeds on Windows.
- [x] Verify x86 PE architecture, `DirectInput8Create` ordinal 1, and absence of a separately installed VC runtime DLL.
- [ ] Runtime-test TH075, the rescaler, keyboard, and `AllowWindowsKey`.
- [ ] Add diagnostics for enumeration and device-state HRESULTs.
- [ ] Confirm the game's device selector semantics.
- [ ] Add DualSense state adaptation only if native DirectInput is unusable.

## Published preview

- Release: https://github.com/r-uthel/touhou-spinoffs-controller/releases/tag/v0.1.0-preview
- Build workflow run: https://github.com/r-uthel/touhou-spinoffs-controller/actions/runs/51931554976
- DLL SHA-256: `923C8B654B4BB8F8B09DA1484EE5F542C0A5B913BA3A5B0A6754AF9636EE5B8D`
- Verified as PE32/x86, exporting `DirectInput8Create` at ordinal 1, importing `KERNEL32.dll` only.

The preview is not yet a DualSense compatibility patch and has not been tested inside the user's game installation. Test only in a separate game-folder copy and retain the original proxy for rollback.

## Next action

Add runtime diagnostics for native DirectInput enumeration and state retrieval, then implement DualSense HID adaptation only if the native device is unusable. See [RECREATION_NOTES.md](RECREATION_NOTES.md).
