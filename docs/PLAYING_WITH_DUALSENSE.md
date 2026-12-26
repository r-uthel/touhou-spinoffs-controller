# Playing TH075 with a DualSense

This guide covers the working v0.2.5 setup with a PS5 DualSense controller.

## Set up the controller

1. Connect the DualSense before opening the game or its configuration utility.
2. Make sure the project's `dinput8.dll` is beside `th075.exe`.
3. In the existing `[Input]` section of `th075_rescaler.ini`, make sure this setting is enabled:

   ```ini
   EnableDualSenseHID=1
   ```

   Do not add a second `[Input]` section if one is already there.

## Set your player 1 buttons

Open `config_e.exe` from the game folder. In the **1P** column, click each field and then move the stick or press the button you want to assign.

| Configuration field | DualSense input |
|---|---|
| UP | Left stick up |
| DOWN | Left stick down |
| LEFT | Left stick left |
| RIGHT | Left stick right |
| A | **Circle (O)** |
| B | **Cross (X)** |
| C | **Square (□)** |
| D | **Triangle (△)** |
| Pause | Options (optional) |

For directions, push the left stick firmly toward the edge in the requested direction. For A, B, C, and D, press the matching face button shown above. The mapping is deliberately **A = Circle, B = Cross, C = Square, D = Triangle**.

You can leave the **2P** column alone for single-player. When you're done, click **OK** to save the bindings.

## Play

Launch `th075.exe` and play using the bindings you just saved. You only need to configure them again if you want to change the layout.

If the configuration utility captures input from the wrong device, temporarily disconnect other controllers or disable virtual gamepads while setting the bindings, then try again.
