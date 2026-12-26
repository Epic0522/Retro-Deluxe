#include <game/system/CourseMap.hh>
#include "ObjectKCL.hh"

#include "game/system/RaceManager.hh"
#include "game/system/ResourceManager.hh"

#include <egg/math/Math.hh>
#include <algorithm>

namespace Kinoko::Field {

bool ObjectKCL::cpuPathCollisionActive(u32) const {
    return !getUnit()->m_flag.onBit(eBoxColFlag::Intangible);
}

bool ObjectKCL::blocksCpuPath(const EGG::Vector3f &from, const EGG::Vector3f &to, u32 timeAhead) {
    if (!cpuPathCollisionActive(timeAhead)) return false;
    // Native transforms use timer-timeOffset with unsigned frame arithmetic.
    const u32 timeOffset = 0u - timeAhead;
    const f32 scale = getScaleY(timeOffset);
    if (m_objColMgr->routeRadius() == 0.0f) return false;
    // These timed gates rotate or fall vertically. A sphere containing every
    // source KCL corner bounds their XZ sweep, including the native shake.
    const f32 radius = m_objColMgr->routeRadius() * scale + 100.0f;
    if (std::max(from.x, to.x) < pos().x - radius || std::min(from.x, to.x) > pos().x + radius ||
            std::max(from.z, to.z) < pos().z - radius || std::min(from.z, to.z) > pos().z + radius) return false;
    return m_objColMgr->blocksRoute(from, to, getUpdatedMatrix(timeOffset), scale);
}

/// @addr{0x8081A980}
ObjectKCL::ObjectKCL(const System::MapdataGeoObj &params)
    : ObjectDrivable(params), m_lastMtxUpdateFrame(-2000), m_lastScaleUpdateFrame(-2000) {}

/// @addr{0x8067EAFC}
ObjectKCL::~ObjectKCL() {
    EGG::egg_delete(m_objColMgr);
}

/// @addr{0x8081AA58}
void ObjectKCL::createCollision() {
    char filepath[128];
    snprintf(filepath, sizeof(filepath), "%s.kcl", getKclName());

    auto *resMgr = System::ResourceManager::Instance();
    const void *file = resMgr->getFile(filepath, nullptr, System::ArchiveId::Course);
    if (!file) {
        // Retail RMCU 80807d18..7d60 falls back from a subpart's KCL
        // name to its resource name. Custom pillars can share one collision.
        snprintf(filepath, sizeof(filepath), "%s.kcl", getResources());
        file = resMgr->getFile(filepath, nullptr, System::ArchiveId::Course);
    }
    ASSERT(file);
    m_objColMgr = EGG::egg_new<ObjColMgr>(file);
}

/// @addr{0x80681490}
void ObjectKCL::calcCollisionTransform() {
    update(0);
}

/// @addr{0x8081AB4C}
void ObjectKCL::initCollision() {
    const EGG::Matrix34f &mat = getUpdatedMatrix(0);
    EGG::Matrix34f matInv;
    bool inverted = mat.ps_inverse(matInv);
    ASSERT(inverted);

    m_objColMgr->setMtx(mat);
    m_objColMgr->setInvMtx(matInv);
    m_objColMgr->setScale(getScaleY(0));

    const auto bounds = m_objColMgr->kclBoundsWorld();
    const auto high = bounds.max;
    const auto low = bounds.min;

    m_kclMidpoint = (high + low).multInv(2.0f);

    EGG::Vector3f highLowDiffAbs = (high - low).abs();
    f32 maxDiff = std::max(highLowDiffAbs.x, highLowDiffAbs.z);
    m_bboxHalfSideLength = maxDiff * 0.5f;
}

/// @addr{0x806810F8}
bool ObjectKCL::checkPointPartial(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask mask, CollisionInfoPartial *info, KCLTypeMask *maskOut) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColNoPush()) {
        return false;
    }

    return m_objColMgr->checkPointPartial(pos, prevPos, mask, info, maskOut);
}

/// @addr{0x806811B0}
bool ObjectKCL::checkPointPartialPush(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask mask, CollisionInfoPartial *info, KCLTypeMask *maskOut) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColPush()) {
        return false;
    }

    return m_objColMgr->checkPointPartialPush(pos, prevPos, mask, info, maskOut);
}

/// @addr{0x80681268}
bool ObjectKCL::checkPointFull(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask mask, CollisionInfo *info, KCLTypeMask *maskOut) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColNoPush()) {
        return false;
    }

    return m_objColMgr->checkPointFull(pos, prevPos, mask, info, maskOut);
}

/// @addr{0x80681320}
bool ObjectKCL::checkPointFullPush(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask mask, CollisionInfo *info, KCLTypeMask *maskOut) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColPush()) {
        return false;
    }

    return m_objColMgr->checkPointFullPush(pos, prevPos, mask, info, maskOut);
}

/// @addr{0x80680DF4}
bool ObjectKCL::checkSpherePartial(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask mask, CollisionInfoPartial *info,
        KCLTypeMask *maskOut, u32 timeOffset) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColNoPush()) {
        return false;
    }

    calcScale(timeOffset);
    update(timeOffset);

    return m_objColMgr->checkSpherePartial(radius, pos, prevPos, mask, info, maskOut);
}

/// @addr{0x80680EF0}
bool ObjectKCL::checkSpherePartialPush(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask mask, CollisionInfoPartial *info,
        KCLTypeMask *maskOut, u32 timeOffset) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColPush()) {
        return false;
    }

    calcScale(timeOffset);
    update(timeOffset);

    return m_objColMgr->checkSpherePartialPush(radius, pos, prevPos, mask, info, maskOut);
}

/// @addr{0x80680FEC}
bool ObjectKCL::checkSphereFull(f32 radius, const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask mask, CollisionInfo *info, KCLTypeMask *maskOut, u32 timeOffset) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColNoPush()) {
        return false;
    }

    calcScale(timeOffset);
    update(timeOffset);

    return m_objColMgr->checkSphereFull(radius, pos, prevPos, mask, info, maskOut);
}

/// @addr{0x806810E8}
bool ObjectKCL::checkSphereFullPush(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask mask, CollisionInfo *info, KCLTypeMask *maskOut,
        u32 timeOffset) {
    return checkCollision(radius, pos, prevPos, mask, info, maskOut, timeOffset);
}

/// @addr{0x806807E8}
void ObjectKCL::narrScLocal(f32 radius, const EGG::Vector3f &pos, KCLTypeMask mask,
        u32 /*timeOffset*/) {
    m_objColMgr->narrScLocal(radius, pos, mask);
}

/// @addr{0x80680B14}
bool ObjectKCL::checkPointCachedPartial(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask mask, CollisionInfoPartial *info, KCLTypeMask *maskOut) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColNoPush()) {
        return false;
    }

    return m_objColMgr->checkPointCachedPartial(pos, prevPos, mask, info, maskOut);
}

/// @addr{0x80680BCC}
bool ObjectKCL::checkPointCachedPartialPush(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask mask, CollisionInfoPartial *info, KCLTypeMask *maskOut) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColPush()) {
        return false;
    }

    return m_objColMgr->checkPointCachedPartialPush(pos, prevPos, mask, info, maskOut);
}

/// @addr{0x80680C84}
bool ObjectKCL::checkPointCachedFull(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask mask, CollisionInfo *info, KCLTypeMask *maskOut) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColNoPush()) {
        return false;
    }

    return m_objColMgr->checkPointCachedFull(pos, prevPos, mask, info, maskOut);
}

/// @addr{0x80680D3C}
bool ObjectKCL::checkPointCachedFullPush(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask mask, CollisionInfo *info, KCLTypeMask *maskOut) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColPush()) {
        return false;
    }

    return m_objColMgr->checkPointCachedFullPush(pos, prevPos, mask, info, maskOut);
}

/// @addr{0x806807F0}
bool ObjectKCL::checkSphereCachedPartial(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask mask, CollisionInfoPartial *info,
        KCLTypeMask *maskOut, u32 timeOffset) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColNoPush()) {
        return false;
    }

    update(timeOffset);
    calcScale(timeOffset);

    return m_objColMgr->checkSphereCachedPartial(radius, pos, prevPos, mask, info, maskOut);
}

/// @addr{0x806808FC}
bool ObjectKCL::checkSphereCachedPartialPush(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask mask, CollisionInfoPartial *info,
        KCLTypeMask *maskOut, u32 timeOffset) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColPush()) {
        return false;
    }

    update(timeOffset);
    calcScale(timeOffset);

    return m_objColMgr->checkSphereCachedPartialPush(radius, pos, prevPos, mask, info, maskOut);
}

/// @addr{0x80680A08}
bool ObjectKCL::checkSphereCachedFull(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask mask, CollisionInfo *info, KCLTypeMask *maskOut,
        u32 timeOffset) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColNoPush()) {
        return false;
    }

    update(timeOffset);
    calcScale(timeOffset);

    return m_objColMgr->checkSphereCachedFull(radius, pos, prevPos, mask, info, maskOut);
}

/// @addr{0x80680B04}
bool ObjectKCL::checkSphereCachedFullPush(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask mask, CollisionInfo *info, KCLTypeMask *maskOut,
        u32 timeOffset) {
    return checkCollisionCached(radius, pos, prevPos, mask, info, maskOut, timeOffset);
}

/// @addr{0x8081AD6C}
void ObjectKCL::update(u32 timeOffset) {
    u32 time = System::RaceManager::Instance()->timer() - timeOffset;
    if (m_lastMtxUpdateFrame == static_cast<s32>(time)) {
        return;
    }

    EGG::Matrix34f mat;

    if (timeOffset == 0) {
        calcTransform();
        mat = transform();
    } else {
        mat = getUpdatedMatrix(timeOffset);
    }

    EGG::Matrix34f matInv;
    mat.ps_inverse(matInv);
    m_objColMgr->setMtx(mat);
    m_objColMgr->setInvMtx(matInv);

    m_lastMtxUpdateFrame = time;
}

/// @addr{0x8081AF28}
void ObjectKCL::calcScale(u32 timeOffset) {
    u32 time = System::RaceManager::Instance()->timer() - timeOffset;
    if (m_lastScaleUpdateFrame == static_cast<s32>(time)) {
        return;
    }

    if (time == 0) {
        m_objColMgr->setScale(scale().y);
    } else {
        m_objColMgr->setScale(getScaleY(timeOffset));
    }

    m_lastScaleUpdateFrame = time;
}

/// @addr{0x8081AFB4}
bool ObjectKCL::checkCollision(f32 radius, const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask mask, CollisionInfo *info, KCLTypeMask *maskOut, u32 timeOffset) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColPush()) {
        return false;
    }

    update(timeOffset);
    calcScale(timeOffset);

    return m_objColMgr->checkSphereFullPush(radius, pos, prevPos, mask, info, maskOut);
}

/// @addr{0x8081B16C}
bool ObjectKCL::checkCollisionCached(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask mask, CollisionInfo *info, KCLTypeMask *maskOut,
        u32 timeOffset) {
    if (!System::CourseMap::Instance()->objectActive(mapObj(), System::CourseMap::Instance()->collisionPlayer)) return false;
    if (!shouldCheckColPush()) {
        return false;
    }

    update(timeOffset);
    calcScale(timeOffset);

    return m_objColMgr->checkSphereCachedFullPush(radius, pos, prevPos, mask, info, maskOut);
}

} // namespace Kinoko::Field
