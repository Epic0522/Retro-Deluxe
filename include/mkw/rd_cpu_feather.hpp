#pragma once
#include <mkw/race_items.hpp>
#include <mkw/race_warning_range.hpp>
#include <algorithm>

namespace mkw {
// Shared by race AI, battle AI and the route fallback. Only the command for
// a Feather in inventory is replaced. Human inputs and roulette stay native.
struct CpuFeather {
    static constexpr unsigned QuietTicks=8*60;
    unsigned quiet=0;
    bool pressed=false;

    enum class Threat { Clear, Tracking, Dodge };
    static Threat threat(unsigned player,const ItemRacer& r,const ItemActor& a){
        if(!a.active||a.explosion)return Threat::Clear;
        const Vec3 delta=a.position-r.position;
        if(a.target==int(player)){
            if(a.kind==ItemKind::RedShell&&!a.redTrap)
                return dot(delta,delta)<=RedShellJumpDodgeRange*RedShellJumpDodgeRange
                        ?Threat::Dodge:Threat::Tracking;
            // A Blue selects the leader long before the attack. Wait for
            // the final wind-up so the feather lasts through its dive.
            if(a.kind==ItemKind::BlueShell)
                return a.guidance.phase>=4?Threat::Dodge:Threat::Tracking;
        }
        if(a.kind!=ItemKind::GreenShell||dot(delta,delta)>3000.f*3000.f)return Threat::Clear;
        const Vec3 relative=a.velocity-(r.haveVelocity?r.velocity:r.movementDirection*r.speed);
        const float closing=-dot(delta,relative);
        if(closing<=0.f)return Threat::Clear;
        const float time=closing/std::max(.001f,dot(relative,relative));
        if(time>18.f||(a.owner==int(player)&&a.age+time<=a.ownerImmunity))return Threat::Clear;
        const Vec3 miss=delta+relative*time;
        const float reach=r.radius+a.radius+65.f;
        return dot(miss,miss)<=reach*reach?Threat::Dodge:Threat::Clear;
    }

    bool step(unsigned player,const ItemRacer& r,std::span<const ItemActor> actors){
        Threat danger=Threat::Clear;
        for(const auto& a:actors){
            danger=std::max(danger,threat(player,r,a));
            if(danger==Threat::Dodge)break;
        }
        quiet=danger==Threat::Clear?std::min(QuietTicks,quiet+1):0;
        const bool ready=r.grounded&&!r.unavailable&&!r.finished&&!r.controlLocked&&!r.itemLocked&&
            !r.inCannon&&!r.inAction&&!r.bullet&&!r.star&&!r.mega&&!r.platformDodge;
        // A rejected attempt needs a release tick before another press.
        pressed=!pressed&&ready&&(danger==Threat::Dodge||quiet==QuietTicks);
        return pressed;
    }
};
}
