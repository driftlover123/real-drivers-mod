# Source code of Real Driver's Mod 0.30.9

This folder holds the code of the mod as released in version 0.30.9, so that you can see what you install.

## Build

1. Install the Visual Studio C++ build tools ("Desktop development with C++").
2. Run `build.bat`. It creates `RealDriversMod.asi`.

The result works like the released file, but its checksum differs, because the compiler writes the build time into it and the result also depends on the folder.

## Where to look

| File | Content |
|---|---|
| `AutoTuningPlus.cpp` | Start of the plugin, settings and main loop. The name is the old name of the mod |
| `manual.h`, `gear_ratios.h`, `final_drive.h` | Manual transmission and gears |
| `drift.h`, `drift_callbacks.h`, `balance.h` | Driving physics |
| `wheel_device.h`, `wheel_logic.h`, `wheel_drive.h` | Steering wheels and force feedback |
| `drift_camera.h`, `mouse_look.h` | Drift chase camera and its mouse control |
| `controls.h`, `own_filter.h`, `input_stubs.h` | Keep the keys and buttons of the mod from the game |
| `tuning_menu.h`, `tach.h` | Menu and tachometer |
| `compat.h`, `keys.h` | Differences between launchers, reading of keys |

## Windows messages and keys

- `mouse_look.h` places a message hook on the thread of the game window only. It reads mouse movement for the drift camera and changes nothing.
- The mod reads the keys for shifting, driving and its menu, and keeps the keys it uses from the game.
- It has no network code. It writes its settings to `RealDriversMod.ini` and status lines to `ViceHook.log`.

## Third-party code

The license texts are in `licenses`.

- ViceHook SDK (`main.h`, `types.h`, `nativecaller.h`, `ViceHook.def`): MIT
- Kerosene (`kerosene_addon.h`, `input_stubs.h` and adapted parts of the vehicle parts, transmission, engine audio and wheel physics): MIT
- SafetyHook, Zydis and Zycore (`audio`): see `Audio-LICENSE.txt`

The other code is published for reading. It has no open source license.
