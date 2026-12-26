# Touhou Spinoffs Controller

An in-process, game-folder controller compatibility project for Touhou fighting-game spinoffs, beginning with **Touhou 7.5 / Immaterial and Missing Power (TH075)**.

The immediate target is an English-patched v1.11 installation and a Sony DualSense controller. The intended result is a drop-in modification loaded with the game, allowing the game itself to read controller input through its existing DirectInput path. No external mapper, keyboard emulation, Steam Input dependency, or separate launcher is intended.

> **Status: v0.1.0-preview published.** This is a behavioral recreation, not a byte-identical reconstruction of the original binary. It forwards to Windows DirectInput and preserves the observed `AllowWindowsKey` adjustment. DualSense emulation has not yet been added. [Download the preview](https://github.com/r-uthel/touhou-spinoffs-controller/releases/tag/v0.1.0-preview).

## Goals

- Load automatically inside `th075.exe` from the game folder.
- Preserve the installed DirectInput 8 proxy behavior, including `AllowWindowsKey`.
- Make the DualSense available as a conventional DirectInput game controller.
- Prefer the game's native DirectInput enumeration and state path where possible.
- Add an in-process HID-backed compatibility device only if native DirectInput does not expose usable DualSense state.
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
- Both player configuration records begin with `0xFF` in the signed device field. Its operational meaning remains unverified.

## Build

The Windows x86 workflow builds `dinput8.dll` from `src/proxy` using CMake and the Visual Studio toolchain. A successful workflow uploads a 30-day artifact named `th075-dinput8-proxy-x86`.

See [docs/RECREATION_NOTES.md](docs/RECREATION_NOTES.md), [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), and [docs/UPLOAD_CHECKLIST.md](docs/UPLOAD_CHECKLIST.md).

## Safety and asset policy

This repository has contained game executables and configuration binaries. Because it is public, switch it to **Private** before adding any further game installation files. Deleting files in a later commit does not remove them from Git history. Do not commit unique device instance strings, Bluetooth addresses, full local paths, additional game binaries, game archives, or copyrighted game assets.

No project license has been selected. Third-party code must not be copied into this repository until its exact source, license, and integration obligations have been reviewed.

## Reference project

The TH075 v1.11 reconstruction used for input-path research is [N0zoM1z0/th075](https://github.com/N0zoM1z0/th075), pinned to commit `cb940134723f677f1f398df3e5a35a1251c9c667`. Its source files are referenced, not vendored.
