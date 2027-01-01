# Changelog

Newest version first.

## 0.30.9

- Fixed in WingVIn: the tachometer was missing, and the keys for shifting and for the menu did not work
- The source code of the mod is now in the `source` folder of the repository

## 0.30.8

- New in Wheel Bindings: D-Pad as Controller. The D-pad of the wheel does the same as on a controller. Turn it off to assign it freely
- Manual Mode of the wheel is now called Manual / Automatic and is on the first page of Wheel Bindings

## 0.30.7

- New in Wheel Bindings: Nitro Boost (Car Functions) and Open Map (Camera, HUD and Radio)

## 0.30.6

- Drift Chase Cam: the right stick and the mouse turn the camera more slowly, closer to the game's own camera
- New: Look Sensitivity in Camera / Drift Chase Cam, from 10 to 400%

## 0.30.5

- Fixed: the front wheels could jump to a smaller steering angle for a single frame

## 0.30.4

- Drivetrain Layout: with AWD, the game's traction control and wheel speed now include all four wheels of a car that drives only one axle from the factory
- Drivetrain Layout stays active after a repair or a change of tires
- The menu says when Drivetrain Layout does not work because the vehicle does not have four wheels

## 0.30.3

- Keybindings: Manual Mode of the controller can be cleared with Delete, so that D-pad Down only does what the game uses it for

## 0.30.2

- Fixed: a car with front wheel drive from the factory did not move after a change to RWD, and a rear wheel drive car not after a change to FWD

## 0.30.1

- While you use the phone and cannot shift by hand, the automatic drives. The manual gear returns when the phone is closed

## 0.30.0

- Fixed: the Drift Chase Cam could stay on screen during cutscenes
- Using the phone or taking a call in a vehicle no longer switches off the physics and the manual gear, also with controller and keyboard

## 0.29.1

- Fixed: Drivetrain Layout, Final Drive and Gear Ratios of a car could be missing after a reload. Lost values come back when you enter the car

## 0.29.0

- New Gear Ratios in Car Specific Setup, Drivetrain: change every gear on its own, with a chart of the speed of each gear. Saved for each car
- Car Specific Setup now has two pages: Drivetrain, and Wheels and Suspension

## 0.28.0

- New Vehicles setting for the Drift Chase Cam. Cars Only is the default, motorcycles keep the camera of the game
- Fixed: a phone call or using the phone while driving switched off the steering wheel and its force feedback

## 0.27.1

- Fixed: the mod could stay active in the tuning shop with a motorcycle, so the menu buttons switched between manual and automatic

## 0.27.0

- New Final Drive in Car Specific Setup: change the ratio of the differential, from 50 to 200%. Saved for each car
- Fixed: motorcycles could not be pushed back with the brake while shifting manually

## 0.26.4

- New Test Force in Force Feedback: pushes your wheel gently to both sides and says whether the motor works, without driving
- New Force Method: three ways to send the force to the wheel driver. Test Force finds the right one by itself
- The device panel also shows on the Force Feedback page and says what is missing until the wheel pulls
- Gas, brake and handbrake of the wheel are also reported to the controls of the game, so more sound mods can react to them

## 0.26.2

- New in Force Feedback: Road Vibration for road, curbs and hits, and Sound Vibration for loud sounds like exhaust and tires. The controller vibration of the game plays on the steering wheel. The controller stays quiet while the wheel drives
- The vibration setting of the game does not change the wheel
- New Steering Prediction setting in Steering and Stability, off by default. It makes up for a part of the steering delay of the game
- The steering wheel in the car follows your wheel without smoothing
- Fixed: after a teleport with a trainer the mod stayed off until you left the car. It goes on by itself now, also with manual shifting
- D-pad Down on the controller keeps its own function in the game, also while driving
- Fixed the Windows button on the wheel. The windows now open at the normal speed, like they close

## 0.23.3

- Fixed force feedback on wheels that report their axes in a different order. It could be missing or act on the wrong axis. Reported for the Logitech G920, a Logitech G series wheel and the Fanatec CSL DD, not yet confirmed on them
- Fixed wheel bases that Windows lists twice, as Fanatec bases can be
- The mod tries other ways to start the motor if the driver refuses the first one
- The device panel shows why there is no force feedback

## 0.23.2

First public release.

- Real Driver's Physics, drivetrain layout per car, manual transmission with clutch, and tachometer
- Steering wheel, pedal, shifter and handbrake support with force feedback, a list of connected devices and many assignable car functions
- Drift chase camera and first person drift look
- Fitment parts, tire squeal volume, tire marks and steering wheel animation
- Works with ViceHook 0.12 or newer, with or without Kerosene
- Page in Kerosene's Addons menu to open the mod's menu and to switch the mod off and on
