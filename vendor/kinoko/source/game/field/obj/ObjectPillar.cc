
#include "ObjectPillar.hh"

#include "game/field/ObjectDirector.hh"

namespace Kinoko::Field {

/// @addr{Inlined in 0x807FED80}
ObjectPillarBase::ObjectPillarBase(const System::MapdataGeoObj &params) : ObjectKCL(params) {}

/// @addr{0x807FFAA0}
ObjectPillarBase::~ObjectPillarBase() = default;

/// @addr{0x807FEB68}
ObjectPillarC::ObjectPillarC(const System::MapdataGeoObj &params)
    : ObjectCollidable(params), m_fallStart(static_cast<u32>(params.setting(0))) {}

/// @addr{0x807FFAE0}
ObjectPillarC::~ObjectPillarC() = default;

/// @addr{0x807FEC30}
void ObjectPillarC::calcCollisionTransform() {
    constexpr f32 HEIGHT = 1900.0f;

    if (!m_collision) {
        return;
    }

    EGG::Matrix34f mat = EGG::Matrix34f::zero;
    mat.makeT(EGG::Vector3f(0.0f, 2.0f * (HEIGHT * scale().y) / 3.0f, 0.0f));

    calcTransform();

    EGG::Vector3f speed = transform().ps_multVector(EGG::Vector3f::ez * 1000.0f);
    m_collision->transform(transform().multiplyTo(mat), scale(), speed);
}

/// @addr{0x807FED80}
ObjectPillar::ObjectPillar(const System::MapdataGeoObj &params)
    : ObjectKCL(params), m_state(State::Upright), m_fallStart(static_cast<u32>(params.setting(0))),
      m_targetRotation(F_PI * static_cast<f32>(params.setting(1)) / 180.0f), m_initRot(rot().x),
      m_setupRot(EGG::Vector3f::zero) {
    m_base = EGG::egg_new<ObjectPillarBase>(params);
    m_collidable = EGG::egg_new<ObjectPillarC>(params);

    m_base->load();
    m_collidable->load();

    m_groundFrame = std::numeric_limits<s32>::max();
}

/// @addr{0x807FFA34}
ObjectPillar::~ObjectPillar() = default;

/// @addr{0x807FEFD8}
void ObjectPillar::init() {
    ObjectBase::init();

    m_collidable->disableCollision();
    m_setupRot = rot();
    disableCollision();
}

/// @addr{0x807FF17C}
void ObjectPillar::calc() {
    u32 time = System::RaceManager::Instance()->timer();

    if (m_state == State::Upright && time < m_fallStart) {
        m_collidable->enableCollision();
    } else if (m_state == State::Upright && time == m_fallStart) {
        // The pillar has now started to fall.
        m_state = State::Break;
        cueSound(0x2ca, SoundCall::Start); // SE_CN_SBK_PILLAR_BRK
    } else if (m_state == State::Break) {
        f32 rot = calcRot(static_cast<s32>(time));
        if (rot < m_targetRotation) {
            setTransform(getUpdatedMatrix(0));
            m_collidable->setTransform(transform());

            setRot(EGG::Vector3f(rot, m_setupRot.y, m_setupRot.z));
        } else {
            // The pillar has finished falling.
            // We can now drive on top of the base and on the pillar itself.
            m_state = State::Ground;

            m_collidable->disableCollision();
            enableCollision();
            m_groundFrame = time;
            cueSound(0x2cb, SoundCall::Start); // SE_CN_SBK_PILLAR_GND
        }

    } else {
        m_state = State::Ground;
    }
}

/// @addr{0x807FF83C}
const EGG::Matrix34f &ObjectPillar::getUpdatedMatrix(u32 timeOffset) {
    const u32 frame = System::RaceManager::Instance()->timer() - timeOffset;
    // Navigation encodes a future offset with unsigned subtraction. Keep
    // ordinary collision/presentation on the existing native calculation.
    const f32 rot = timeOffset > 0x80000000u ? predictedRot(frame) : calcRot(frame);
    m_workMat.makeRT(EGG::Vector3f(rot, m_setupRot.y, m_setupRot.z), pos());
    return m_workMat;
}

/// @addr{0x807FF90C}
f32 ObjectPillar::calcRot(s32 frame) const {
    constexpr f32 STEP = 1e-7f;

    if (m_groundFrame < frame) {
        return m_targetRotation;
    }

    frame -= m_fallStart;
    return std::min(m_targetRotation, m_initRot + STEP * static_cast<f32>(frame * frame * frame));
}

f32 ObjectPillar::predictedRot(u32 frame) const {
    if (frame <= m_fallStart) return m_initRot;
    // Forecasts can span whole sectors. Use a float cube so a future frame
    // cannot overflow the native short fall interval's signed integer cube.
    const f32 elapsed = static_cast<f32>(frame - m_fallStart);
    return std::min(m_targetRotation, m_initRot + 1e-7f * elapsed * elapsed * elapsed);
}

bool ObjectPillar::cpuPathCollisionActive(u32 timeAhead) const {
    if (!timeAhead) return ObjectKCL::cpuPathCollisionActive(0);
    const u32 frame = System::RaceManager::Instance()->timer() + timeAhead;
    return frame > m_fallStart && predictedRot(frame) >= m_targetRotation;
}

} // namespace Kinoko::Field
