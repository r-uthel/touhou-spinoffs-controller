# `config_e.exe` — static analysis and UI reference

This document records a non-executing inspection of the user-provided English configuration utility. It is intended as a reference for preserving the original utility's compact Win32 appearance if a replacement becomes necessary.

## Examined artifact

| Property | Observed value |
|---|---|
| File name | `config_e.exe` |
| File size | 73,728 bytes |
| SHA-256 | `8ad7e863ab0fd68043d9aad8435bbb5decfd149fbec7457b983de57f3f03d3ef` |
| Format | PE32, Intel 386, Windows GUI |
| Preferred image base | `0x00400000` |
| Entry point RVA | `0x000045AC` |
| PE timestamp | 2004-11-28 09:20:15 UTC (header timestamp; not proof of an exact build date) |
| CLR / .NET | No CLR runtime header |
| Symbols | Stripped; no useful PDB path or symbol table |

The executable was inspected as data only. It was **not launched**, installed, modified, or executed under Wine/Windows.

The binary itself is deliberately not stored in this public repository. It appears to be a game-distributed utility, carries no accompanying redistribution license, and the repository's asset policy excludes additional game executables. The hash above identifies the exact artifact used for this analysis without republishing it.

## Findings at a glance

There is **no visible DualSense-specific setting, controller-name field, device dropdown, or controller-selection page** in this utility's dialog resource.

However, the executable does more than keyboard-only remapping. Its DirectInput code:

1. creates a DirectInput 8 interface;
2. enumerates attached game-controller devices (`DI8DEVCLASS_GAMECTRL`, `DIEDFL_ATTACHEDONLY`);
3. creates and acquires each enumerated controller using the standard `c_dfDIJoystick` format;
4. polls their `DIJOYSTATE` state, including axes and buttons; and
5. scans keyboard and joystick state while a binding is being captured.

The input-capture routine recognizes joystick axis movement and button presses and records the enumerated device index together with the captured input. The UI does not identify the controller by name. In practical terms, this is a **generic, implicit DirectInput binding mechanism**, not an explicit controller configuration screen.

This is a static-code finding, not a runtime-tested claim that every controller or the current proxy build will work with it.

## DirectInput behavior

The relevant code paths in the PE image are:

| Address | Observed behavior |
|---|---|
| `0x004012C0` | Calls `DirectInput8Create` for DirectInput 8 ANSI. |
| `0x00401310` | Creates the system keyboard device, sets keyboard data format/cooperative level, and acquires it. |
| `0x004013B0` | Polls the keyboard with a 256-byte `GetDeviceState` buffer; reacquires and clears the state on failure. |
| `0x004013F0` | Calls `IDirectInput8::EnumDevices` for game controllers, attached-only. |
| `0x00401770` | Enumeration callback creates each controller, sets joystick data format and foreground/exclusive cooperative level, queries capabilities, configures axes, and acquires. |
| `0x004018C0` | Axis enumeration callback sets `DIPROP_RANGE` to `[-1000, 1000]`. |
| `0x00401700` | Polls each enumerated joystick and retrieves an 80-byte `DIJOYSTATE`. |
| `0x00401E70` | Main capture/update routine. Scans the 256-byte keyboard state and the enumerated joystick states for input activity. |

### What the capture routine observes

The joystick state checks include:

- `lX` and `lY` axis movement past approximately `+500` or `-500`;
- the first 16 entries in `DIJOYSTATE::rgbButtons`; and
- each device in the DirectInput enumeration list.

The keyboard state is scanned separately. When keyboard input is captured, the binding's device byte is set to `0xFF` (signed `-1`). When joystick input is captured, the binding stores a nonnegative device index from the enumeration list. The button capture stores the detected button index; directional capture recognizes axis movement.

Consequently, the utility does not present a controller picker. It detects input from the attached devices while the user is editing a binding. Since the UI doesn't show device names, multiple attached controllers can make the source of an input ambiguous. Temporarily disconnecting or disabling other pads/virtual controllers while capturing is a sensible test precaution, not a requirement proven by the binary.

## Dialog appearance and layout

The dialog is resource type `RT_DIALOG`, resource ID `101` (`0x65`).

| Property | Resource value |
|---|---|
| Caption | `IaMP configuration` |
| Dialog units | 279 × 235 |
| Font | Arial, 8 point |
| Child controls | 60 |
| Presentation | Standard Win32 dialog controls; no custom-drawn page chrome |

The original layout is intentionally compact:

- A `Button configuration` group occupies the left portion of the dialog.
- Two side-by-side groups, `1P` and `2P`, each contain nine labels and nine blank edit fields.
- The binding order is Up, Down, Left, Right, A, B, C, D, Pause.
- A `Difficulty` group contains four radio-style options: Easy, Normal, Hard, Lunatic.
- The right column contains standard options checkboxes and two horizontal trackbars for SFX and BGM volume.
- Standard OK and Cancel buttons sit at the lower right.

The resource uses the standard button, edit, and static control classes plus the common-controls trackbar class. It contains no combo-box or list-box control and no controller-name text. The complete child-control IDs, captions, styles, and dialog-unit rectangles are recorded in [`config_e_dialog_layout.csv`](config_e_dialog_layout.csv).

### Style contract for any replacement

Preserve the original's visual language unless there is a concrete usability reason to change it:

- native Win32 dialog proportions and compact density;
- Arial 8-point typography;
- standard group boxes, checkboxes, radio buttons, edit fields, and trackbars;
- the two-player binding columns and existing row order;
- the right-side difficulty/options/audio grouping;
- no custom header, sidebar, oversized cards, new color system, or unrelated redesign.

A future controller-specific addition should fit into this existing composition and should not replace or rearrange the current keyboard bindings.

## Relationship to the game's saved bindings

The upstream TH075 reconstruction describes the 40-byte player binding record as:

- signed device byte at offset `0x00`;
- three padding/unknown bytes;
- four integer direction fields beginning at offset `0x04`;
- five integer action-button fields beginning at offset `0x14`.

Two player records occupy the first `0x50` bytes of `config.ini`. The game uses a negative device value for keyboard input; a nonnegative value indexes its enumerated joystick list. For a joystick binding, the runtime reads `lX`, `lY`, and the five configured `rgbButtons` indices.

Useful source references in the pinned TH075 reconstruction:

- [`InputJoystick.cpp`](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/src/input/InputJoystick.cpp) — game-controller enumeration, setup, and polling.
- [`InputMapping4388D0.hpp`](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/src/input/InputMapping4388D0.hpp) — binding-record layout.
- [`InputHeldCounts406E80.cpp`](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/src/input/InputHeldCounts406E80.cpp) — runtime keyboard-versus-joystick behavior.
- [`ConfigLoadF194.cpp`](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/src/config/ConfigLoadF194.cpp) — binary `config.ini` load order.
- [`ConfigSaveF187.cpp`](https://github.com/N0zoM1z0/th075/blob/cb940134723f677f1f398df3e5a35a1251c9c667/src/config/ConfigSaveF187.cpp) — binary `config.ini` save order.

## Implication for the DualSense project

A replacement configuration application is **not currently a prerequisite**. The existing utility appears to have a generic DirectInput capture path already. The v0.2.5 native-slot substitution is aligned with the way TH075 stores joystick devices by enumeration index, and should also allow the configuration utility to see the HID-backed entry when it enumerates controllers through the same game-folder DirectInput proxy.

A focused runtime test should come before any replacement work:

1. Use a separate game-folder copy containing the current proxy and keep `EnableDualSenseHID=1`.
2. Temporarily disable other game-controller devices such as vJoy while testing, so their input cannot be mistaken for the DualSense.
3. Open the original configuration utility from that game folder.
4. Activate a blank binding field and produce the desired DualSense stick/button input.
5. Save, then inspect the binding record or test the resulting mapping in TH075.

If the utility does not capture the DualSense through the proxy, the next implementation can add an explicit controller identity/selection surface while preserving this layout. That would be an additive enhancement, not a reason to discard the existing dialog or rewrite its settings handling.
