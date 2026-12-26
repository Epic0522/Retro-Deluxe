#include "ObjColMgr.hh"

#include "game/field/CourseColMgr.hh"
#include <cstring>
#include <cmath>

namespace Kinoko::Field {

/// @addr{0x807C4CE8}
ObjColMgr::ObjColMgr(const void *file)
    : m_mtx(EGG::Matrix34f::ident), m_mtxInv(EGG::Matrix34f::ident), m_kclScale(1.0f),
      m_movingObjVel(EGG::Vector3f::zero) {
    m_data = EGG::egg_new<KColData>(file);
    if (m_data->prisms().size() > 1) {
        const auto &bounds = m_data->bbox();
        m_routeRadius = bounds.min.abs().maximize(bounds.max.abs()).length();
    }
}

/// @addr{0x807C4D6C}
ObjColMgr::~ObjColMgr() {
    ASSERT(m_data);
    EGG::egg_delete(m_data);
}

/// @addr{0x807C4DC8}
void ObjColMgr::narrScLocal(f32 radius, const EGG::Vector3f &pos, KCLTypeMask flags) {
    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    CourseColMgr::Instance()->scaledNarrowScopeLocal(m_kclScale, radius, m_data, posWrtModel,
            flags);
}

/// @addr{0x807C4E4C}
EGG::Vector3f ObjColMgr::kclLowWorld() const {
    EGG::Vector3f posLocal = m_data->bbox().min * m_kclScale;
    return m_mtx.ps_multVector(posLocal);
}

/// @addr{0x807C4E7C}
EGG::Vector3f ObjColMgr::kclHighWorld() const {
    EGG::Vector3f posLocal = m_data->bbox().max * m_kclScale;
    return m_mtx.ps_multVector(posLocal);
}

EGG::BoundBox3f ObjColMgr::kclBoundsWorld() const {
    const auto low = m_data->bbox().min * m_kclScale;
    const auto high = m_data->bbox().max * m_kclScale;
    EGG::BoundBox3f bounds;
    bounds.resetBound();
    // Two transformed diagonal endpoints can underestimate a rotated box.
    // Long custom drivable models need every corner in the broad phase.
    for (unsigned corner = 0; corner < 8; ++corner) {
        const EGG::Vector3f local{corner & 1 ? high.x : low.x,
                corner & 2 ? high.y : low.y, corner & 4 ? high.z : low.z};
        const auto world = m_mtx.ps_multVector(local);
        bounds.min = bounds.min.minimize(world);
        bounds.max = bounds.max.maximize(world);
    }
    return bounds;
}

bool ObjColMgr::blocksRoute(const EGG::Vector3f &from, const EGG::Vector3f &to,
        const EGG::Matrix34f &matrix, f32 scale) const {
    if (scale <= 0.0f) return false;
    EGG::Matrix34f computedInverse;
    const EGG::Matrix34f *inverse = &m_mtxInv;
    if (std::memcmp(&matrix, &m_mtx, sizeof(matrix)) != 0) {
        if (!matrix.ps_inverse(computedInverse)) return false;
        inverse = &computedInverse;
    }
    const auto a = inverse->ps_multVector(from) / scale;
    const auto b = inverse->ps_multVector(to) / scale;
    const auto low = a.minimize(b), high = a.maximize(b);
    const auto &bounds = m_data->bbox();
    if (high.x < bounds.min.x || low.x > bounds.max.x ||
            high.y < bounds.min.y || low.y > bounds.max.y ||
            high.z < bounds.min.z || low.z > bounds.max.z) return false;
    const auto vertices = m_data->vertices();
    const auto normals = m_data->nrms();
    const auto prisms = m_data->prisms();
    for (size_t i = 1; i < prisms.size(); ++i) {
        const auto &p = prisms[i];
        if (!(KCL_ATTRIBUTE_TYPE_BIT(p.attribute) & (KCL_TYPE_DRIVER_WALL | KCL_TYPE_BIT(COL_TYPE_FALL_BOUNDARY) | KCL_TYPE_BIT(COL_TYPE_SOLID_OOB)))) continue;
        const auto origin = vertices[p.pos_i];
        const auto normal = normals[p.fnrm_i];
        if ((KCL_ATTRIBUTE_TYPE_BIT(p.attribute) & KCL_TYPE_DIRECTIONAL) &&
                (b - a).dot(normal) < 0.0f) continue;
        const f32 start = (a - origin).dot(normal);
        const f32 end = (b - origin).dot(normal);
        const f32 delta = start - end;
        if (std::abs(delta) < 0.00001f) continue;
        const f32 t = start / delta;
        if (t < 0.0f || t > 1.0f) continue;
        const auto hit = a + (b - a) * t - origin;
        if (hit.dot(normals[p.enrm1_i]) <= 0.01f &&
                hit.dot(normals[p.enrm2_i]) <= 0.01f &&
                hit.dot(normals[p.enrm3_i]) <= p.height + 0.01f) return true;
    }
    return false;
}

/// @addr{0x807C4EAC}
bool ObjColMgr::checkPointPartial(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask flags, CollisionInfoPartial *info, KCLTypeMask *typeMaskOut) {
    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfoPartial tempInfo;
        tempInfo.bbox.setZero();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkPointPartial(m_kclScale, m_data, posWrtModel, prevPosWrtModel, flags,
                    &tempInfo, typeMaskOut)) {
            tempInfo.bbox.min = m_mtx.ps_multVector33(tempInfo.bbox.min);
            tempInfo.bbox.max = m_mtx.ps_multVector33(tempInfo.bbox.max);

            EGG::Vector3f min = tempInfo.bbox.min;
            tempInfo.bbox.min = min.minimize(tempInfo.bbox.max);
            tempInfo.bbox.max = min.maximize(tempInfo.bbox.max);

            info->bbox.min = info->bbox.min.minimize(tempInfo.bbox.min);
            info->bbox.max = info->bbox.max.maximize(tempInfo.bbox.max);

            return true;
        }

        return false;
    }

    return courseColMgr->checkPointPartial(m_kclScale, m_data, posWrtModel, prevPosWrtModel, flags,
            info, typeMaskOut);
}

/// @addr{0x807C506C}
bool ObjColMgr::checkPointPartialPush(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask flags, CollisionInfoPartial *info, KCLTypeMask *typeMaskOut) {
    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfoPartial tempInfo;
        tempInfo.bbox.setZero();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkPointPartialPush(m_kclScale, m_data, posWrtModel, prevPosWrtModel,
                    flags, &tempInfo, typeMaskOut)) {
            tempInfo.bbox.min = m_mtx.ps_multVector33(tempInfo.bbox.min);
            tempInfo.bbox.max = m_mtx.ps_multVector33(tempInfo.bbox.max);

            EGG::Vector3f min = tempInfo.bbox.min;
            tempInfo.bbox.min = min.minimize(tempInfo.bbox.max);
            tempInfo.bbox.max = min.maximize(tempInfo.bbox.max);

            info->bbox.min = info->bbox.min.minimize(tempInfo.bbox.min);
            info->bbox.max = info->bbox.max.maximize(tempInfo.bbox.max);

            return true;
        }

        return false;
    }

    return courseColMgr->checkPointPartialPush(m_kclScale, m_data, posWrtModel, prevPosWrtModel,
            flags, info, typeMaskOut);
}

/// @addr{0x807C522C}
bool ObjColMgr::checkPointFull(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask flags, CollisionInfo *info, KCLTypeMask *typeMaskOut) {
    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfo tempInfo;
        tempInfo.reset();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkPointFull(m_kclScale, m_data, posWrtModel, prevPosWrtModel, flags,
                    &tempInfo, typeMaskOut)) {
            info->transformInfo(tempInfo, m_mtx, m_movingObjVel);

            return true;
        }

        return false;
    }

    return courseColMgr->checkPointFull(m_kclScale, m_data, posWrtModel, prevPosWrtModel, flags,
            info, typeMaskOut);
}

/// @addr{0x807C53A4}
bool ObjColMgr::checkPointFullPush(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask flags, CollisionInfo *info, KCLTypeMask *typeMaskOut) {
    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfo tempInfo;
        tempInfo.reset();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkPointFullPush(m_kclScale, m_data, posWrtModel, prevPosWrtModel,
                    flags, &tempInfo, typeMaskOut)) {
            info->transformInfo(tempInfo, m_mtx, m_movingObjVel);

            return true;
        }

        return false;
    }

    return courseColMgr->checkPointFullPush(m_kclScale, m_data, posWrtModel, prevPosWrtModel, flags,
            info, typeMaskOut);
}

/// @addr{0x807C551C}
bool ObjColMgr::checkSpherePartial(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfoPartial *info,
        KCLTypeMask *typeMaskOut) {
    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfoPartial tempInfo;
        tempInfo.bbox.setZero();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkSpherePartial(m_kclScale, radius, m_data, posWrtModel,
                    prevPosWrtModel, flags, &tempInfo, typeMaskOut)) {
            tempInfo.bbox.min = m_mtx.ps_multVector33(tempInfo.bbox.min);
            tempInfo.bbox.max = m_mtx.ps_multVector33(tempInfo.bbox.max);

            EGG::Vector3f min = tempInfo.bbox.min;
            tempInfo.bbox.min = min.minimize(tempInfo.bbox.max);
            tempInfo.bbox.max = min.maximize(tempInfo.bbox.max);

            info->bbox.min = info->bbox.min.minimize(tempInfo.bbox.min);
            info->bbox.max = info->bbox.max.maximize(tempInfo.bbox.max);

            return true;
        }

        return false;
    }

    return courseColMgr->checkSpherePartial(m_kclScale, radius, m_data, posWrtModel,
            prevPosWrtModel, flags, info, typeMaskOut);
}

/// @addr{0x807C56F8}
bool ObjColMgr::checkSpherePartialPush(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfoPartial *info,
        KCLTypeMask *typeMaskOut) {
    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfoPartial tempInfo;
        tempInfo.bbox.setZero();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkSpherePartialPush(m_kclScale, radius, m_data, posWrtModel,
                    prevPosWrtModel, flags, &tempInfo, typeMaskOut)) {
            tempInfo.bbox.min = m_mtx.ps_multVector33(tempInfo.bbox.min);
            tempInfo.bbox.max = m_mtx.ps_multVector33(tempInfo.bbox.max);

            EGG::Vector3f min = tempInfo.bbox.min;
            tempInfo.bbox.min = min.minimize(tempInfo.bbox.max);
            tempInfo.bbox.max = min.maximize(tempInfo.bbox.max);

            info->bbox.min = info->bbox.min.minimize(tempInfo.bbox.min);
            info->bbox.max = info->bbox.max.maximize(tempInfo.bbox.max);

            return true;
        }

        return false;
    }

    return courseColMgr->checkSpherePartialPush(m_kclScale, radius, m_data, posWrtModel,
            prevPosWrtModel, flags, info, typeMaskOut);
}

/// @addr{0x807C58D4}
bool ObjColMgr::checkSphereFull(f32 radius, const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask flags, CollisionInfo *info, KCLTypeMask *typeMaskOut) {
    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfo tempInfo;
        tempInfo.reset();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkSphereFull(m_kclScale, radius, m_data, posWrtModel, prevPosWrtModel,
                    flags, &tempInfo, typeMaskOut)) {
            info->transformInfo(tempInfo, m_mtx, m_movingObjVel);

            return true;
        }

        return false;
    }

    return courseColMgr->checkSphereFull(m_kclScale, radius, m_data, posWrtModel, prevPosWrtModel,
            flags, info, typeMaskOut);
}

/// @addr{0x807C5A68}
bool ObjColMgr::checkSphereFullPush(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask flags, CollisionInfo *info,
        KCLTypeMask *typeMaskOut) {
    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfo tempInfo;
        tempInfo.reset();

        if (courseColMgr->noBounceWallInfo() || courseColMgr->hasWallRideContact()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkSphereFullPush(m_kclScale, radius, m_data, posWrtModel,
                    prevPosWrtModel, flags, &tempInfo, typeMaskOut)) {
            info->transformInfo(tempInfo, m_mtx, m_movingObjVel);

            return true;
        }

        return false;
    }

    return courseColMgr->checkSphereFullPush(m_kclScale, radius, m_data, posWrtModel,
            prevPosWrtModel, flags, info, typeMaskOut);
}

/// @addr{0x807C5BFC}
bool ObjColMgr::checkPointCachedPartial(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask flags, CollisionInfoPartial *info, KCLTypeMask *typeMaskOut) {
    if (m_data->prismCache(0) == 0) {
        return false;
    }

    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfoPartial tempInfo;
        tempInfo.bbox.setZero();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkPointCachedPartial(m_kclScale, m_data, posWrtModel, prevPosWrtModel,
                    flags, &tempInfo, typeMaskOut)) {
            tempInfo.bbox.min = m_mtx.ps_multVector33(tempInfo.bbox.min);
            tempInfo.bbox.max = m_mtx.ps_multVector33(tempInfo.bbox.max);

            EGG::Vector3f min = tempInfo.bbox.min;
            tempInfo.bbox.min = min.minimize(tempInfo.bbox.max);
            tempInfo.bbox.max = min.maximize(tempInfo.bbox.max);

            info->bbox.min = info->bbox.min.minimize(tempInfo.bbox.min);
            info->bbox.max = info->bbox.max.maximize(tempInfo.bbox.max);

            return true;
        }

        return false;
    }

    return courseColMgr->checkPointCachedPartial(m_kclScale, m_data, posWrtModel, prevPosWrtModel,
            flags, info, typeMaskOut);
}

/// @addr{0x807C5DD4}
bool ObjColMgr::checkPointCachedPartialPush(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask flags, CollisionInfoPartial *info, KCLTypeMask *typeMaskOut) {
    if (m_data->prismCache(0) == 0) {
        return false;
    }

    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfoPartial tempInfo;
        tempInfo.bbox.setZero();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkPointCachedPartialPush(m_kclScale, m_data, posWrtModel,
                    prevPosWrtModel, flags, &tempInfo, typeMaskOut)) {
            tempInfo.bbox.min = m_mtx.ps_multVector33(tempInfo.bbox.min);
            tempInfo.bbox.max = m_mtx.ps_multVector33(tempInfo.bbox.max);

            EGG::Vector3f min = tempInfo.bbox.min;
            tempInfo.bbox.min = min.minimize(tempInfo.bbox.max);
            tempInfo.bbox.max = min.maximize(tempInfo.bbox.max);

            info->bbox.min = info->bbox.min.minimize(tempInfo.bbox.min);
            info->bbox.max = info->bbox.max.maximize(tempInfo.bbox.max);

            return true;
        }

        return false;
    }

    return courseColMgr->checkPointCachedPartialPush(m_kclScale, m_data, posWrtModel,
            prevPosWrtModel, flags, info, typeMaskOut);
}

/// @addr{0x807C5FAC}
bool ObjColMgr::checkPointCachedFull(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask flags, CollisionInfo *info, KCLTypeMask *typeMaskOut) {
    if (m_data->prismCache(0) == 0) {
        return false;
    }

    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfo tempInfo;
        tempInfo.reset();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkPointCachedFull(m_kclScale, m_data, posWrtModel, prevPosWrtModel,
                    flags, &tempInfo, typeMaskOut)) {
            info->transformInfo(tempInfo, m_mtx, m_movingObjVel);

            return true;
        }

        return false;
    }

    return courseColMgr->checkPointCachedFull(m_kclScale, m_data, posWrtModel, prevPosWrtModel,
            flags, info, typeMaskOut);
}

/// @addr{0x807C613C}
bool ObjColMgr::checkPointCachedFullPush(const EGG::Vector3f &pos, const EGG::Vector3f &prevPos,
        KCLTypeMask flags, CollisionInfo *info, KCLTypeMask *typeMaskOut) {
    if (m_data->prismCache(0) == 0) {
        return false;
    }

    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfo tempInfo;
        tempInfo.reset();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkPointCachedFullPush(m_kclScale, m_data, posWrtModel, prevPosWrtModel,
                    flags, &tempInfo, typeMaskOut)) {
            info->transformInfo(tempInfo, m_mtx, m_movingObjVel);

            return true;
        }

        return false;
    }

    return courseColMgr->checkPointCachedFullPush(m_kclScale, m_data, posWrtModel, prevPosWrtModel,
            flags, info, typeMaskOut);
}

/// @addr{0x807C62CC}
bool ObjColMgr::checkSphereCachedPartial(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask typeflags, CollisionInfoPartial *info,
        KCLTypeMask *typeMaskOut) {
    if (m_data->prismCache(0) == 0) {
        return false;
    }

    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfoPartial tempInfo;
        tempInfo.bbox.setZero();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkSphereCachedPartial(m_kclScale, radius, m_data, posWrtModel,
                    prevPosWrtModel, typeflags, &tempInfo, typeMaskOut)) {
            tempInfo.bbox.min = m_mtx.ps_multVector33(tempInfo.bbox.min);
            tempInfo.bbox.max = m_mtx.ps_multVector33(tempInfo.bbox.max);

            EGG::Vector3f min = tempInfo.bbox.min;
            tempInfo.bbox.min = min.minimize(tempInfo.bbox.max);
            tempInfo.bbox.max = min.maximize(tempInfo.bbox.max);

            info->bbox.min = info->bbox.min.minimize(tempInfo.bbox.min);
            info->bbox.max = info->bbox.max.maximize(tempInfo.bbox.max);

            return true;
        }

        return false;
    }

    return courseColMgr->checkSphereCachedPartial(m_kclScale, radius, m_data, posWrtModel,
            prevPosWrtModel, typeflags, info, typeMaskOut);
}

/// @addr{0x807C64C0}
bool ObjColMgr::checkSphereCachedPartialPush(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask typeflags, CollisionInfoPartial *info,
        KCLTypeMask *typeMaskOut) {
    if (m_data->prismCache(0) == 0) {
        return false;
    }

    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfoPartial tempInfo;
        tempInfo.bbox.setZero();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkSphereCachedPartialPush(m_kclScale, radius, m_data, posWrtModel,
                    prevPosWrtModel, typeflags, &tempInfo, typeMaskOut)) {
            tempInfo.bbox.min = m_mtx.ps_multVector33(tempInfo.bbox.min);
            tempInfo.bbox.max = m_mtx.ps_multVector33(tempInfo.bbox.max);

            EGG::Vector3f min = tempInfo.bbox.min;
            tempInfo.bbox.min = min.minimize(tempInfo.bbox.max);
            tempInfo.bbox.max = min.maximize(tempInfo.bbox.max);

            info->bbox.min = info->bbox.min.minimize(tempInfo.bbox.min);
            info->bbox.max = info->bbox.max.maximize(tempInfo.bbox.max);

            return true;
        }

        return false;
    }

    return courseColMgr->checkSphereCachedPartialPush(m_kclScale, radius, m_data, posWrtModel,
            prevPosWrtModel, typeflags, info, typeMaskOut);
}

/// @addr{0x807C66B4}
bool ObjColMgr::checkSphereCachedFull(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask typeflags, CollisionInfo *info,
        KCLTypeMask *typeMaskOut) {
    if (m_data->prismCache(0) == 0) {
        return false;
    }

    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfo tempInfo;
        tempInfo.reset();

        if (courseColMgr->noBounceWallInfo()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkSphereCachedFull(m_kclScale, radius, m_data, posWrtModel,
                    prevPosWrtModel, typeflags, &tempInfo, typeMaskOut)) {
            info->transformInfo(tempInfo, m_mtx, m_movingObjVel);

            return true;
        }

        return false;
    }

    return courseColMgr->checkSphereCachedFull(m_kclScale, radius, m_data, posWrtModel,
            prevPosWrtModel, typeflags, info, typeMaskOut);
}

/// @addr{0x807C6860}
bool ObjColMgr::checkSphereCachedFullPush(f32 radius, const EGG::Vector3f &pos,
        const EGG::Vector3f &prevPos, KCLTypeMask typeflags, CollisionInfo *info,
        KCLTypeMask *typeMaskOut) {
    if (m_data->prismCache(0) == 0) {
        return false;
    }

    EGG::Vector3f posWrtModel = m_mtxInv.ps_multVector(pos);
    bool hasPrevY = prevPos.y != std::numeric_limits<f32>::infinity();
    EGG::Vector3f prevPosWrtModel = hasPrevY ? m_mtxInv.ps_multVector(prevPos) : EGG::Vector3f::inf;
    auto *courseColMgr = CourseColMgr::Instance();

    if (info) {
        CollisionInfo tempInfo;
        tempInfo.reset();

        if (courseColMgr->noBounceWallInfo() || courseColMgr->hasWallRideContact()) {
            courseColMgr->setLocalMtx(&m_mtx);
        }

        if (courseColMgr->checkSphereCachedFullPush(m_kclScale, radius, m_data, posWrtModel,
                    prevPosWrtModel, typeflags, &tempInfo, typeMaskOut)) {
            info->transformInfo(tempInfo, m_mtx, m_movingObjVel);

            return true;
        }

        return false;
    }

    return courseColMgr->checkSphereCachedFullPush(m_kclScale, radius, m_data, posWrtModel,
            prevPosWrtModel, typeflags, info, typeMaskOut);
}

} // namespace Kinoko::Field
