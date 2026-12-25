# Build guide

## Required tools

- Windows 10/11 or a Windows GitHub Actions runner.
- Visual Studio 2022 Build Tools or Visual Studio with the **Desktop development with C++** workload.
- CMake 3.24 or newer (included with current Visual Studio installations).

The output must be **Win32/x86** because the target game is a 32-bit process.

## Local build (PowerShell)

Run from the repository root:

```powershell
cmake -S . -B build -A Win32
cmake --build build --config Release --parallel
```

Expected output:

```text
build/Release/dinput8.dll
```

## Inspect the binary

From a Visual Studio Developer PowerShell:

```powershell
dumpbin /headers .\build\Release\dinput8.dll
dumpbin /exports .\build\Release\dinput8.dll
dumpbin /dependents .\build\Release\dinput8.dll
```

Confirm the image machine is x86 (14C) and the DLL exports `DirectInput8Create` at ordinal 1.

## Automated build

Pushing changes to `src/proxy/**`, `CMakeLists.txt`, or the workflow starts the Windows x86 workflow. The successful run uploads an artifact named `th075-dinput8-proxy-x86`.

## Safe test procedure

1. Do not test over the only game installation.
2. Copy the entire game folder to a separate test directory.
3. Save a byte-for-byte backup of the existing `DINPUT8.dll`.
4. Place the newly built DLL in the test copy only.
5. Test startup, keyboard, rescaler/window behavior, focus changes, and `AllowWindowsKey`.
6. Compare logs and behavior against the original installation.
7. Restore the original DLL if any regression occurs.

Do not deploy the new proxy to the main installation until the baseline tests pass. The current source does not yet inject DualSense state.
