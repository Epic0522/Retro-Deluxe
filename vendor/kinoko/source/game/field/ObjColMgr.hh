#pragma once

#include "game/field/KColData.hh"

namespace Kinoko::Field {

/// @brief Manager for an object's KCL interactions.
/// @nosubgrouping
class ObjColMgr {
public:
    ObjColMgr(const void *file);
    ~ObjColMgr();

    void narrScLocal(f32 radius, const EGG::Vector3f &pos, KCLTypeMask flags);

    [[nodiscard]] EGG::Vector3f kclLowWorld() const;
    [[nodiscard]] EGG::Vector3f kclHighWorld() const;
    [[nodiscard]] EGG::BoundBox3f kclBoundsWorld() const;
    [[nodiscard]] f32 routeRadius() const { return m_routeRadius; }
    [[nodiscard]] const KColData &meshData() const { return *m_data; }
    [[nodiscard]] EGG::Vector3f meshPoint(const EGG::Vector3f &world) const {
        return m_mtxInv.ps_multVector(world) / m_kclScale;
    }
    [[nodiscard]] EGG::Vector3f worldPoint(const EGG::Vector3f &local) const {
        return m_mtx.ps_multVector(local * m_kclScale);
    }
    [[nodiscard]] EGG::Vector3f worldNormal(const EGG::Vector3f &local) const {
        return m_mtx.multVector33(local);
    }
    [[nodiscard]] bool hasMeshScale() const { return m_kclScale > 0.f; }

    // Read-only navigation query against the same authored wall and out-of-bounds triangles.
    // Unlike kart collision queries, this preserves all collision caches.
    [[nodiscard]] bool blocksRoute(const EGG::Vector3f &from, const EGG::Vector3f &to,
            const EGG::Matrix34f &matrix, f32 scale) const;

    [[nodiscard]] bool checkPointPartial(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
            KCLTypeMask flags, CollisionInfoPartial *infoOut, KCLTypeMask *typeMaskOut);
    [[nodiscard]] bool checkPointPartialPush(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
            KCLTypeMask flags, CollisionInfoPartial *info, KCLTypeMask *typeMaskOut);
    [[nodiscard]] bool checkPointFull(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
            KCLTypeMask flags, CollisionInfo *pInfo, KCLTypeMask *typeMaskOut);
    [[nodiscard]] bool checkPointFullPush(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
            KCLTypeMask flags, CollisionInfo *pInfo, KCLTypeMask *typeMaskOut);

    [[nodiscard]] bool checkSpherePartial(f32 radius, const EGG::Vector3f &pos,
            const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfoPartial *info,
            KCLTypeMask *typeMaskOut);
    [[nodiscard]] bool checkSpherePartialPush(f32 radius, const EGG::Vector3f &pos,
            const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfoPartial *info,
            KCLTypeMask *typeMaskOut);
    [[nodiscard]] bool checkSphereFull(f32 radius, const EGG::Vector3f &pos,
            const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfo *info,
            KCLTypeMask *typeMaskOut);
    [[nodiscard]] bool checkSphereFullPush(f32 radius, const EGG::Vector3f &pos,
            const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfo *info,
            KCLTypeMask *typeMaskOut);

    [[nodiscard]] bool checkPointCachedPartial(const EGG::Vector3f &pos,
            const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfoPartial *info,
            KCLTypeMask *typeMaskOut);
    [[nodiscard]] bool checkPointCachedPartialPush(const EGG::Vector3f &pos,
            const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfoPartial *info,
            KCLTypeMask *typeMaskOut);
    [[nodiscard]] bool checkPointCachedFull(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
            KCLTypeMask mask, CollisionInfo *pInfo, KCLTypeMask *typeMaskOut);
    [[nodiscard]] bool checkPointCachedFullPush(const EGG::Vector3f &pos,
            const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfo *pInfo,
            KCLTypeMask *typeMaskOut);

    [[nodiscard]] bool checkSphereCachedPartial(f32 radius, const EGG::Vector3f &pos,
            const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfoPartial *info,
            KCLTypeMask *typeMaskOut);
    [[nodiscard]] bool checkSphereCachedPartialPush(f32 radius, const EGG::Vector3f &pos,
            const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfoPartial *info,
            KCLTypeMask *typeMaskOut);
    [[nodiscard]] bool checkSphereCachedFull(f32 radius, const EGG::Vector3f &pos,
            const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfo *pInfo,
            KCLTypeMask *typeMaskOut);
    [[nodiscard]] bool checkSphereCachedFullPush(f32 radius, const EGG::Vector3f &pos,
            const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfo *pInfo,
            KCLTypeMask *typeMaskOut);

    /// @beginSetters
    void setMtx(const EGG::Matrix34f &mtx) {
        m_mtx = mtx;
    }

    void setInvMtx(const EGG::Matrix34f &mtx) {
        m_mtxInv = mtx;
    }

    void setScale(f32 val) {
        m_kclScale = val;
    }

    void setMovingObjVel(const EGG::Vector3f &v) {
        m_movingObjVel = v;
    }
    /// @endSetters

private:
    KColData *m_data;
    f32 m_routeRadius = 0.0f;
    EGG::Matrix34f m_mtx;
    EGG::Matrix34f m_mtxInv;
    f32 m_kclScale;
    EGG::Vector3f m_movingObjVel;
};

} // namespace Kinoko::Field
