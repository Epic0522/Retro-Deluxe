#pragma once
namespace mkw {
// Presentation range is twice the retail distance. It also sets the
// takeoff distance for dodging a Red Shell that already has a lock.
inline constexpr float ShellWarningRange=12000.f;
inline constexpr float RedShellJumpDodgeRange=.7f*ShellWarningRange;
inline constexpr float PoweredWarningRangeSquared=40000000.f;
inline bool shellWarningInRange(float distance){return distance>=0.f&&distance<=ShellWarningRange;}
inline bool poweredWarningInRange(float squaredDistance){return squaredDistance<PoweredWarningRangeSquared;}
}
