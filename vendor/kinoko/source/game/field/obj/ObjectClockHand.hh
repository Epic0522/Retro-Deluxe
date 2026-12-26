#pragma once

#include "game/field/obj/ObjectKCL.hh"
#include "game/system/RaceManager.hh"
#include <algorithm>
#include <cmath>

namespace Kinoko::Field {

// Explicitly enabled by the RR course override. Ordinary DemoCol placements
// retain their source behaviour. Setting 0 is the clockwise period in ticks.
class ObjectClockHand final : public ObjectKCL {
public:
    explicit ObjectClockHand(const System::MapdataGeoObj &params)
        : ObjectKCL(params), m_initialRotation(rot()), m_period(params.setting(0)) {}

    u32 loadFlags() const override { return 1; }

    const EGG::Vector3f &getPosition() const override { return pos(); }

    void initCollision() override {
        ObjectKCL::initCollision();
        // The broad phase must cover every orientation around the pivot.
        const auto low=m_objColMgr->kclLowWorld()-pos();
        const auto high=m_objColMgr->kclHighWorld()-pos();
        const EGG::Vector3f reach{std::max(std::abs(low.x),std::abs(high.x)),
            std::max(std::abs(low.y),std::abs(high.y)),std::max(std::abs(low.z),std::abs(high.z))};
        m_bboxHalfSideLength=reach.length();
    }

    void calc() override { setTransform(getUpdatedMatrix(0)); }

    const EGG::Matrix34f &getUpdatedMatrix(u32 timeOffset) override {
        const auto *race=System::RaceManager::Instance();
        const u32 timer=race?race->timer():0;
        const u32 tick=timer>timeOffset?timer-timeOffset:0;
        auto rotation=m_initialRotation;
        rotation.y-=F_TAU*static_cast<f32>(tick%m_period)/static_cast<f32>(m_period);
        m_sample.makeRT(rotation,pos());
        return m_sample;
    }

    bool checkSphereFull(f32 radius,const EGG::Vector3f &position,
            const EGG::Vector3f &previous,KCLTypeMask mask,CollisionInfo *info,
            KCLTypeMask *maskOut,u32 timeOffset) override {
        const f32 oldFloor=info?info->floorDist:0;
        const bool hit=ObjectKCL::checkSphereFull(radius,position,previous,mask,info,maskOut,timeOffset);
        carry(hit,oldFloor,position,info,timeOffset);
        return hit;
    }

    bool checkSphereCachedFull(f32 radius,const EGG::Vector3f &position,
            const EGG::Vector3f &previous,KCLTypeMask mask,CollisionInfo *info,
            KCLTypeMask *maskOut,u32 timeOffset) override {
        const f32 oldFloor=info?info->floorDist:0;
        const bool hit=ObjectKCL::checkSphereCachedFull(radius,position,previous,mask,info,maskOut,timeOffset);
        carry(hit,oldFloor,position,info,timeOffset);
        return hit;
    }

protected:
    bool checkCollision(f32 radius,const EGG::Vector3f &position,
            const EGG::Vector3f &previous,KCLTypeMask mask,CollisionInfo *info,
            KCLTypeMask *maskOut,u32 timeOffset) override {
        const f32 oldFloor=info?info->floorDist:0;
        const bool hit=ObjectKCL::checkCollision(radius,position,previous,mask,info,maskOut,timeOffset);
        carry(hit,oldFloor,position,info,timeOffset);
        return hit;
    }

    bool checkCollisionCached(f32 radius,const EGG::Vector3f &position,
            const EGG::Vector3f &previous,KCLTypeMask mask,CollisionInfo *info,
            KCLTypeMask *maskOut,u32 timeOffset) override {
        const f32 oldFloor=info?info->floorDist:0;
        const bool hit=ObjectKCL::checkCollisionCached(radius,position,previous,mask,info,maskOut,timeOffset);
        carry(hit,oldFloor,position,info,timeOffset);
        return hit;
    }

private:
    void carry(bool hit,f32 oldFloor,const EGG::Vector3f &position,
            CollisionInfo *info,u32 timeOffset) {
        const auto *race=System::RaceManager::Instance();
        if(!hit||!info||info->floorDist<=oldFloor||!race||race->timer()<=timeOffset)return;
        const auto radius=position-pos();
        const f32 delta=-F_TAU/static_cast<f32>(m_period);
        const f32 cosine=std::cos(delta),sine=std::sin(delta);
        info->roadVelocity={radius.x-(cosine*radius.x-sine*radius.z),0,
                            radius.z-(sine*radius.x+cosine*radius.z)};
        info->floorObject=this;
    }

    EGG::Vector3f m_initialRotation;
    u32 m_period;
    EGG::Matrix34f m_sample;
};

} // namespace Kinoko::Field
