#pragma once
// Motorcycles have no reverse gear. The game pushes them back when the brake is held at
// rest, and for that it needs its own pedals and gearbox. While the rider pushes, the mod
// keeps its hands off both. The selected gear is remembered and comes back afterwards.
namespace walkBack {
struct State {
 bool on=false;
 bool step(bool noReverse,bool clutch,float gas,float brake,float speed){
  const float v=std::fabs(speed);
  // Starts at rest only, so braking while riding stays with the mod. Pushing is slow.
  on=noReverse&&!clutch&&gas<.05f&&brake>.1f&&std::isfinite(v)&&v<(on?4.f:.6f);
  return on;
 }
};
}
