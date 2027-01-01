#pragma once
#include <string>
// Menu values survive a reload. They share RealDriversMod.ini with the
// keybindings, each in its own section.
namespace store {
// Names in the file, same order as settings[]. Keep them when a menu title
// changes. nullptr is not stored here: Drive Layout, Final Drive and gears belong
// to one car, see drive_memory.h.
constexpr const wchar_t* names[]={
 L"DriftPhysics",L"RearHandbrake",L"SteeringLock",L"YawCorrection",L"StickSpeed",L"SpeedThreshold",
 L"ExtraSteering",L"CountersteerFilter",L"YawInertia",L"DynamicCaster",L"DriftEntry",L"FullAssist",
 L"BaseGripPercent",L"SlipGripLoss",L"RearLockGripLoss",L"ThrottleBrake",L"ChaseCam",L"CameraNoseBias",
 L"FrontWheelAngle",L"PowerAfterClutch",L"AutomaticGearOffset",L"BoostDurationMs",L"ManualShifts",nullptr,
 L"AwdCaster",L"AwdYaw",L"TireSquealVolume",
 L"CameraDistanceCm",L"CameraHeightCm",L"CameraAimHeightCm",L"CameraFov",L"CameraFollowSpeed",
 L"HudSize",L"HudMph",
 L"TireMarkStrength",L"TireMarkWidth",L"SteeringWheelRange",L"AwdExtraSteering",L"SteeringWheelSmoothing",L"FirstPersonLookLimit",
 L"FirstPersonDriftLook",L"FirstPersonSteerLook",L"FirstPersonFov",
 L"WheelInput",L"ForceFeedback",L"ForceDamping",L"ForceInvert",L"WheelSteeringRatio",L"WheelCenterPrecision",L"WheelYawInertia",
 L"WheelYawBrake",L"WheelYawLimit",L"WheelCaster",L"WheelUndersteerLoss",L"WheelSelfCentering",
 L"EngineInertia",L"ClutchKick",L"StraightStability",L"RearAxleStability",L"HudMode",L"WheelVibration",L"WheelSoundVibration",L"WheelSteeringPrediction",L"WheelForceTest",L"WheelForceMethod",nullptr,L"ChaseCamVehicles",
 nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,
 L"CameraLookSensitivity",L"WheelDpadAsController"
};
static_assert(std::size(names)==std::size(settings));
constexpr const wchar_t* section=L"Settings";
inline bool save(){
 if(!binds::path[0])return false;
 // One write for all values. Keybindings in the same file stay untouched.
 std::wstring text;
 for(size_t i=0;i<std::size(settings);++i)if(names[i]){
  text+=names[i];text+=L'=';text+=std::to_wstring(*settings[i].value);text+=L'\0';
 }
 return WritePrivateProfileSectionW(section,text.c_str(),binds::path)!=FALSE;
}
// Returns how many values were taken over. Damaged or out of range ones keep the default.
inline int load(){
 if(!binds::path[0])return 0;
 int taken=0;
 for(size_t i=0;i<std::size(settings);++i)if(names[i]){
  wchar_t text[32]{};
  if(!GetPrivateProfileStringW(section,names[i],L"",text,32,binds::path))continue;
  wchar_t* end=nullptr;long v=wcstol(text,&end,10);
  if(end==text||*end||v<settings[i].low||v>settings[i].high)continue;
  *settings[i].value=int(v);++taken;
 }
 // Up to 0.20.2: DriftCamera was only on or off, and followed the drift physics. BaseGrip used
 // 101 for the grip of the game. The next save writes the new names only.
 wchar_t fresh[8]{};
 if(!GetPrivateProfileStringW(section,L"ChaseCam",L"",fresh,8,binds::path)&&!GetPrivateProfileIntW(section,L"DriftCamera",1,binds::path))cameraMode=modeOff;
 if(!GetPrivateProfileStringW(section,L"BaseGripPercent",L"",fresh,8,binds::path)){
  const int old=int(GetPrivateProfileIntW(section,L"BaseGrip",0,binds::path));
  if(old==101)baseGrip=gripStock;else if(old>=40&&old<=100)baseGrip=old;
 }
 // Up to 0.25.1 this setting was called WheelExhaustVibration and began at 0.
 if(!GetPrivateProfileStringW(section,L"WheelSoundVibration",L"",fresh,8,binds::path)){
  const int old=int(GetPrivateProfileIntW(section,L"WheelExhaustVibration",-1,binds::path));
  if(old>=0&&old<=200)wheelPop=old<=100?50+old/20*10:old/10*10;
 }
 return taken;
}
// Wait for a pause in the adjustments, so that writing never disturbs a held key.
inline void update(ULONGLONG now,bool immediately=false){
 if(!settingsChanged||(!immediately&&now-settingsChanged<1000))return;
 settingsChanged=0;
 logLine(save()?"[RealDriversMod] Settings saved":"[RealDriversMod] Settings could not be saved");
}
}
