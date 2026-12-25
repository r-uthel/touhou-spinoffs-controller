# Project status

## Current phase

**Phase 0: target identification and integration-source collection.**

No controller compatibility code has been implemented, compiled, or tested. This repository records target identity, observed runtime behavior, source references, design constraints, and missing inputs.

## Verified

- [x] Main target is English-patched TH075 requiring base v1.11.
- [x] Main `th075.exe` SHA-256 matches the pinned Japanese TH075 v1.11 target hash.
- [x] DualSense HID controller interface is present; USB VID/PID is 054C:0CE6.
- [x] Current game-folder `DINPUT8.dll` proxy is loaded inside the actual game process.
- [x] System DirectInput 8 DLL is also loaded.
- [x] Existing game-folder `d3d8.dll` rescaler is loaded.
- [x] English patch module `th075e.dll` is loaded.
- [x] Reconstructed TH075 source shows DirectInput 8 joystick enumeration, acquisition, polling, and `DIJOYSTATE` reads.

## Inferred / not yet proven

- [ ] Config record `device == -1` may indicate an unassigned controller, but exact semantics have not been established.
- [ ] Native DirectInput may already enumerate the DualSense; no in-process enumeration trace has been captured.
- [ ] Existing proxy may be extendable without a separate virtual-device backend; this depends on native enumeration and state results.
- [ ] A HID-backed virtual DirectInput device may be needed if native enumeration is inadequate.

## Blockers

- [ ] Obtain existing TH075 `DINPUT8.dll` source project and build files, or explicitly confirm that they are unavailable.
- [ ] Record proxy exports, dependencies, architecture, and build settings.
- [ ] Add controlled diagnostics to the current proxy.
- [ ] Confirm the game's device selector semantics.
- [ ] Rebuild the existing proxy unchanged before integration work begins.

## Next action

Upload the source/build project for the installed TH075 `DINPUT8.dll` to this repository, following [UPLOAD_CHECKLIST.md](UPLOAD_CHECKLIST.md). If source is unavailable, provide sanitized export/import metadata and say that source is unavailable.
