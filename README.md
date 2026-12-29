# Real Driver's Mod

![Real Driver's Mod](banner.png)

Made for Real Car Enthusiasts to enhance the existing driving physics (Vanilla plus) in the Title game, build 1.0.2.1.

The game's original car handlings stay as they are. This mod mainly improves how tires, steering and pedals behave. A more controllable car, get rid of the feeling of "input lag", control drifts a lot easier and unleash the real potential of the new generation of physics.

It as well comes with a manual gearbox with clutch, steering wheel support with force feedback, and a drift camera. Plenty of deep-detailed adjustment options in the menu to fit your personal style. In other words everything a Real Driver is missing in the Vanilla game.

Steering Wheel gets its own handling model to make the car feel more under control while still staying very near to vanilla.

**[Download the latest version](../../releases/latest)** and take the file named `RealDriversMod-x.y.z.zip`. The "Source code" files that GitHub adds to each release do not contain the mod.

## Features

- Real Driver's Physics with adjustable grip, steering lock, caster and yaw correction
- Change drivetrains to FWD, RWD or AWD
- Manual transmission with clutch, clutch kick, neutral and reverse
- Steering wheels, pedals, shifters and handbrakes, with force feedback, numbered devices and buttons for turn signals, roof, repair and more
- Drift chase camera and dynamic first person look
- Adjust Final Drive and Gear Ratios
- Ride height, track width, wheel width, wheel spacers and camber, where the car has such parts
- Tachometer with gear, RPM and speed in km/h or mph
- Tire squeal volume, tire marks and steering wheel animation
- Multiple Input Devices recognized, switch between Controller/Keyboard or Wheel mid-play. Auto detects your last device and turns the other one off.

## Requirements

- Title, game build 1.0.2.1 (1794606036). Other builds are not supported.
- ViceHook 0.12 or newer. Many launchers and menus bring it along.
- Kerosene is optional.

| Launcher | Status |
|---|---|
| Vodka | Tested with all versions |
| VIctory Bogdy | An earlier test version worked |
| Other launchers with ViceHook 0.12 or newer | Should load, not tested |

A launcher without ViceHook cannot load the mod. In recent versions of darner, controller buttons used by the mod may also trigger actions in the game.

## Installation

1. Close the game and back up your save.
2. Download the zip from the [latest release](../../releases/latest) and extract it.
3. Put `RealDriversMod.asi` next to `ViceHook.dll` in the mods folder of your launcher. If your launcher has its own page for adding mods, add the file there.
4. Keep only one copy of the mod, and do not run another transmission mod. If you use Kerosene, turn off its own drivetrain and keep `pad_input` on.
5. Start the game, get into a car and press **Home**.

Home already used by another mod? In Kerosene, open **Addons > Real Driver's Mod**, choose **Open Mod Menu** and close the Kerosene menu. The mod's menu opens right after, and you can change its key under Keybindings.

No Home key and no Kerosene? Start the game once, close it, open `RealDriversMod.ini` beside `ViceHook.log` and change `OpenMenu=Home` to another key, for example `OpenMenu=F7`.

## Default controls

| Action | Keyboard | Controller |
|---|---|---|
| Open the menu | Home | |
| Manual or automatic | X | Tap D-pad Down |
| Shift down | Q | X |
| Shift up | E | B |
| Clutch | not assigned | LB |

You can change these in the menu under Keybindings. Wheels, pedals, shifters and handbrakes are assigned under FFB Wheel Settings, Wheel Bindings. A panel there lists your connected devices with their numbers. Start force feedback at 20% and hold the wheel. Keep your thumbs out of the spokes.

## Important note for Gear-Driven FFB Wheel Users (i.e. Logitech Wheels)

The Game's Car Physics react far too fast for Gear-Driven Wheels. They can't hold up with the yaw movements, especially on Sliding and Drifting Movements.
To get a better experience on Gear-Driven Wheels start with following settings and adjust them for your personal feeling:

In Steering and Stability:
- Steereing Prediction ~ 30ms
- Yaw Brake ~ 50-100%
- Yaw Speed Limit ~ 45°/s
- Wheel Yaw Interia ~ 50%

If it's still not good, try putting the Base Grip down in Main Settings.
And if none of them helps, it's probably time for you to change to a belt-driven or direct drive Wheel.

## Updating

1. Close the game.
2. Replace `RealDriversMod.asi` with the new one. Do not keep the old file beside it.
3. Keep `RealDriversMod.ini`. It holds your settings.

Some launchers use a new mods folder after a launcher update. Copy `RealDriversMod.ini` there if your settings are gone. The mod does not look for updates by itself.

## Uninstalling

Delete `RealDriversMod.asi` and, if you like, `RealDriversMod.ini`. Vehicle parts you fitted with the mod stay on the car.

## What it saves

- `RealDriversMod.ini`: your settings, keys, wheel bindings, and the drivetrain layout, final drive and gear ratios by car model and in-game license plate.
- Status lines in `ViceHook.log`, like other plugins.
- The mod does not go online and collects no personal data.

## Known limits

- Cars with a CVT or only one forward gear do not support the manual transmission or changed gear ratios.
- Each gear always stays shorter than the next one. The menu refuses a step that breaks this.
- With an older ViceHook the menu has no blur, and the mod does not notice an open phone. Close the menu before you use the phone.

## Reporting a problem

Open an issue with:

- the mod version and your launcher with its version
- what you did, what you expected and what happened
- the lines with `RealDriversMod` from `ViceHook.log`

**Remove your Windows user name from the log before you post it.** It can appear in folder paths. Please do not post game files or links to them.

## Sharing

The mod is free. Please link to this page instead of uploading the file elsewhere, so that everyone gets the current version.

## Credits

- [ViceHook SDK](https://github.com/0x000NULL/vicehook), MIT
- [Kerosene](https://github.com/ACDevkit/Kerosene) and its contributors, MIT: vehicle parts, transmission, engine audio, wheel physics and input filters
- SafetyHook with Zydis and Zycore
- Steering research by kipavy

The license texts are in the `licenses` folder of the zip.

Unofficial fan project, not affiliated with or endorsed by the game's developer or publisher. For story mode only.
