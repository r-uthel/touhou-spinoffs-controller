# Upload checklist

The repository is public. Do **not** upload proprietary game binaries, game archives, the full game folder, personal Windows device instance IDs, Bluetooth addresses, or local absolute paths.

The goal is to obtain enough source/build material to extend the *existing* game-folder DirectInput proxy safely.

## Priority 1 — existing DINPUT8 proxy source (essential)

Upload the complete source project used to build the currently installed TH075-specific `DINPUT8.dll`, if available:

- All `.cpp`, `.c`, `.h`, and `.hpp` files.
- `.sln`, `.vcxproj`, `.filters`, CMake or other build files.
- `.def` files, export lists, resource files, and generated export declarations.
- Project-local headers and configuration templates.
- Exact dependency versions and include/library paths (remove personal absolute paths).
- Compiler and linker settings, target architecture, runtime library selection, and preprocessor definitions.
- Existing unit tests or test utilities.
- License and origin information for proxy source and copied components.

Preserve its current implementation, including the COM wrappers for DirectInput interfaces and the `AllowWindowsKey` cooperative-level behavior.

If source is unavailable, say so explicitly. Do not replace the proxy until its exports and binary behavior have been audited.

## Priority 2 — existing proxy metadata

If available, provide sanitized text outputs for:

```powershell
dumpbin /headers DINPUT8.dll
dumpbin /exports DINPUT8.dll
dumpbin /dependents DINPUT8.dll
dumpbin /imports DINPUT8.dll
```

Also provide the PE machine type, build timestamp, and PDB path or linker map filename (not the PDB itself if it contains machine-local paths or private symbols).

## Priority 3 — rescaler integration context

If available, upload the source project for the installed game-folder `d3d8.dll` rescaler, or provide its project URL and license. The controller patch should not modify it unless a demonstrated dependency requires that.

The sanitized `th075_rescaler.ini` may be added if useful. Remove unrelated personal settings.

## Priority 4 — non-proprietary local configuration evidence

Potentially useful:
- Sanitized `config.ini` (90-byte controller/key binding file), after checking for personal information.
- Relevant controller/input section of the translation readme.
- Text export of configuration utility controller-related strings.
- DirectInput enumeration/operation trace from the running game.

Do not add game executables, translation DLLs, config executables, data archives, music, sprites, or other copyrighted game files.

## Priority 5 — runtime diagnostics

A diagnostic build of the current proxy should record:
- DirectInput enumeration results.
- Product/vendor IDs and instance GUIDs (omit machine-specific paths).
- Enumeration order.
- `CreateDevice`, `SetDataFormat`, `SetCooperativeLevel`, `Acquire`, `Poll`, and `GetDeviceState` HRESULTs.
- Whether the returned state changes when each DualSense control is pressed.

Mask serial numbers and unique device instance strings before adding logs to this public repository.

## Suggested repository layout for uploads

```text
vendor/
  existing-th075-dinput8-proxy/
    source/
    metadata/
  existing-th075-d3d8-rescaler/
    metadata/

evidence/
  local/
    config-ini-sanitized.txt
    runtime-modules-sanitized.txt
    directinput-trace.txt
```

Do not add placeholder copies of proprietary binaries to these directories.
