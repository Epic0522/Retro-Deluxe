#pragma once

#include "game/field/obj/ObjectCollidable.hh"
#include <cmath>

namespace Kinoko::Field {

// The DX desert replaces castleballoon1 with a tornado and supplies its own
// ObjFlow cylinder and GeoHitTableKart reaction21. Ordinary balloons retain
// their non-colliding implementation. Route/bob timing matches the existing
// retail flyer presenter (RMCP806dd2d8/806dd5e0).
class ObjectCastleBalloon final : public ObjectCollidable {
public:
    explicit ObjectCastleBalloon(const System::MapdataGeoObj &params)
        : ObjectCollidable(params) {}

    u32 loadFlags() const override { return 1; }

    void init() override {
        if (m_railInterpolator) {
            m_railInterpolator->init(0.0f, 0);
            setPos(m_railInterpolator->curPos());
        }
        m_frame = 0;
    }

    void calc() override {
        if (!m_railInterpolator) return;
        m_railInterpolator->calc();
        EGG::Vector3f position = m_railInterpolator->curPos();
        position.y += static_cast<s16>(mapObj()->setting(1)) *
                std::sin(6.28318530718f * static_cast<f32>(m_frame++) / 500.0f);
        setPos(position);
    }

private:
    u32 m_frame = 0;
};

} // namespace Kinoko::Field
