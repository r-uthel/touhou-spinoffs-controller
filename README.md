# Touhou Spinoffs Controller

An in-process, game-folder controller compatibility project for Touhou fighting-game spinoffs, beginning with **Touhou 7.5 / Immaterial and Missing Power (TH075)**.

The immediate target is an English-patched v1.11 installation and a Sony DualSense controller. The intended result is a drop-in modification loaded with the game, allowing the game itself to read controller input through its existing DirectInput path. No external mapper, keyboard emulation, Steam Input dependency, or separate launcher is intended.

> **Status: research and integration planning. No patch or buildable source is committed yet.** The first implementation must extend or safely replace the existing game-folder `dinput8.dll` proxy without losing its current rescaler-related behavior.

## Goals

- Load automatically inside `th075.exe` from the game folder.
- Preserve the installed DirectInput 8 proxy and its current behavior.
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
- The installed game-folder `DINPUT8.dll` proxy is loaded in the actual game process. The system DirectInput DLL is also loaded, consistent with proxy forwarding.
- The reconstructed game input path enumerates `DI8DEVCLASS_GAMECTRL`, creates DirectInput devices, requests `c_dfDIJoystick`, polls them, and reads `DIJOYSTATE`.
- Both player configuration records begin with `0xFF` in the signed device field. Its operational meaning and whether it causes the observed issue remain unverified.

See [Research findings](docs/RESEARCH_FINDINGS.md), [Architecture](docs/ARCHITECTURE.md), [Status](docs/STATUS.md), and [Upload checklist](docs/UPLOAD_CHECKLIST.md).

## Repository and asset policy

This repository is currently **public**. Do not commit private machine identifiers, full local filesystem paths, unique device instance strings, Bluetooth addresses, game executables, game archives, proprietary game assets, or a complete game installation. Share only the minimum sanitized diagnostics needed for development. Game and translation binaries remain user-owned local files.

No project license has been selected yet. Third-party code must not be copied into this repository until its exact source, license, and integration obligations have been reviewed.

## Next step

Upload the source project used to build the existing game-folder `dinput8.dll` (including project/build files and export definitions) using [docs/UPLOAD_CHECKLIST.md](docs/UPLOAD_CHECKLIST.md). If that source is unavailable, say so explicitly and provide sanitized export/import metadata instead. Do not commit the installed proxy binary to this public repository.

## Reference project

The TH075 v1.11 reconstruction used for input-path research is [N0zoM1z0/th075](https://github.com/N0zoM1z0/th075), pinned in these notes to commit `cb940134723f677f1f398df3e5a35a1251c9c667`. Its source is referenced, not vendored.
