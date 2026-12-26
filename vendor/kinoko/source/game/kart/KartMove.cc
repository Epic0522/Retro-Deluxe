#include <mkw/rd_feather_jump.hpp>
#include "game/field/obj/ObjectCannon.hh"
#include "KartMove.hh"
#include "BattleEvents.hh"
#include <mkw/rd_platform_runtime.hpp>
#include <mkw/rd_glider_flight.hpp>
#include <mkw/rd_hover_transition.hpp>
#include <mkw/rd_stadium_hover.hpp>
#include <mkw/rd_toad_harbor_hover.hpp>

#include "game/kart/KartBody.hh"
#include "game/kart/KartCollide.hh"
#include "game/kart/KartDynamics.hh"
#include "game/kart/KartJump.hh"
#include "game/kart/KartObjectManager.hh"
#include "game/kart/KartParam.hh"
#include "game/kart/KartPhysics.hh"
#include "game/kart/KartScale.hh"
#include "game/kart/KartSub.hh"
#include "game/kart/KartSuspension.hh"
#include "game/kart/KartSuspensionPhysics.hh"

#include "game/field/CollisionDirector.hh"
#include "game/field/ObjectDrivableDirector.hh"
#include "game/field/KCollisionTypes.hh"
#include "game/field/ObjectDirector.hh"
#include "game/field/ObjColMgr.hh"
#include "game/field/obj/ObjectDrivable.hh"

#include "game/item/ItemDirector.hh"
#include "game/item/KartItem.hh"

#include "game/system/CourseMap.hh"
#include "game/system/RaceManager.hh"
#include "game/system/RaceConfig.hh"
#include "game/system/map/MapdataCannonPoint.hh"
#include "game/system/map/MapdataJugemPoint.hh"

#include <egg/math/Math.hh>
#include <egg/math/Quat.hh>

namespace Kinoko::Kart {

namespace {
// Retail manual and automatic drift both step the remaining heading
// back towards zero using the combined driver and vehicle statistic.
f32 decayDriftAngle(f32 angle, f32 decrement) {
    return angle > 0.f ? std::max(0.f, angle - decrement) : std::min(0.f, angle + decrement);
}
}

struct CannonParameter {
    f32 speed;
    f32 height;
    f32 decelFactor;
    f32 endDecel;
};

static constexpr std::array<CannonParameter, 3> CANNON_PARAMETERS = {{
        {500.0f, 0.0f, 6000.0f, -1.0f},
        {500.0f, 5000.0f, 6000.0f, -1.0f},
        {120.0f, 2000.0f, 1000.0f, 45.0f},
}};

/// @addr{0x80577FC4}
KartMove::KartMove() : m_smoothedUp(EGG::Vector3f::ey), m_scale(1.0f, 1.0f, 1.0f) {
    if (auto *config = System::RaceConfig::Instance()) {
        m_engineClassRate = config->raceScenario().engineClassRate();
        m_speedModifier = config->raceScenario().speedModifier();
    }
    m_totalScale = 1.0f;
    m_hitboxScale = 1.0f;
    m_shockSpeedMultiplier = 1.0f;
    m_invScale = 1.0f;
    m_padType.makeAllZero();
    m_flags.makeAllZero();
    m_jump = nullptr;
}

/// @addr{0x80587B78}
KartMove::~KartMove() {
    EGG::egg_delete(m_jump);
    EGG::egg_delete(m_halfPipe);
    EGG::egg_delete(m_kartScale);
}

/// @addr{0x8057821C}
void KartMove::createSubsystems(const KartParam::Stats &stats) {
    m_jump = EGG::egg_new<KartJump>(this);
    m_halfPipe = EGG::egg_new<KartHalfPipe>();
    m_kartScale = EGG::egg_new<KartScale>(stats);
}

/// @stage All
/// @brief Each frame, looks at player input and kart stats. Saves turn-related info.
/// @addr{0x8057A8B4}
void KartMove::calcTurn() {
    m_realTurn = 0.0f;
    m_rawTurn = 0.0f;

    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::InAction, eStatus::CannonStart, eStatus::InCannon,
                eStatus::OverZipper)) {
        return;
    }

    if (status.onBit(eStatus::BeforeRespawn)) {
        return;
    }

    if (status.offBit(eStatus::Hop) || m_hopStickX == 0) {
        m_rawTurn = -state()->stickX();
        if (status.onBit(eStatus::JumpPadMushroomCollision)) {
            m_rawTurn *= 0.35f;
        } else if (status.onBit(eStatus::AirtimeOver20)) {
            m_rawTurn *= 0.01f;
        }
    } else {
        m_rawTurn = static_cast<f32>(m_hopStickX);
    }

    f32 reactivity;
    if (state()->isDrifting()) {
        reactivity = param()->stats().driftReactivity;
        if (!param()->isBike() && mkw::racePlatformFeature(mkw::PlatformFeature::Snaking)) {
            reactivity = std::max(reactivity, .50f);
        }
    } else {
        reactivity = param()->stats().handlingReactivity;
    }

    m_weightedTurn = m_rawTurn * reactivity + m_weightedTurn * (1.0f - reactivity);
    m_weightedTurn = std::max(-1.0f, std::min(1.0f, m_weightedTurn));

    m_realTurn = m_weightedTurn;

    if (!state()->isDrifting()) {
        return;
    }

    m_realTurn = (m_weightedTurn + static_cast<f32>(m_hopStickX)) * 0.5f;
    m_realTurn = m_realTurn * 0.8f + 0.2f * static_cast<f32>(m_hopStickX);
    if (status.onBit(eStatus::DriftManual) && !param()->isBike() &&
            mkw::racePlatformFeature(mkw::PlatformFeature::Snaking)) {
        m_realTurn = m_weightedTurn * .72f + static_cast<f32>(m_hopStickX) * .28f;
    }
    m_realTurn = std::max(-1.0f, std::min(1.0f, m_realTurn));
}

/// @addr{0x8057829C}
void KartMove::setTurnParams() {
    static constexpr std::array<DriftingParameters, 3> DRIFTING_PARAMS_ARRAY = {{
            {10.0f, 0.5f, 0.5f, 1.0f},
            {10.0f, 0.5f, 0.5f, 0.2f},
            {10.0f, 0.22f, 0.5f, 0.2f},
    }};

    init(false, false);
    m_dir = bodyFront();
    m_lastDir = m_dir;
    m_vel1Dir = m_dir;
    m_landingDir = m_dir;
    m_smoothedForward = m_dir;
    m_outsideDriftLastDir = m_dir;
    m_driftingParams = &DRIFTING_PARAMS_ARRAY[static_cast<u32>(param()->stats().driftType)];
    m_kartScale->reset();
}

/// @addr{0x805784D4}
void KartMove::init(bool b1, bool b2) {
    clearCpuDriftVisual();
    m_startEffectSerial = 0;
    m_startEffectDuration = 0;
    m_lastSpeed = 0.0f;
    m_baseSpeed = param()->stats().speed * m_engineClassRate * m_speedModifier;
    m_jumpPadSoftSpeedLimit = m_softSpeedLimit = m_baseSpeed;
    m_speed = 0.0f;
    setKartSpeedLimit();
    m_acceleration = 0.0f;
    m_speedDragMultiplier = 1.0f;
    m_up = EGG::Vector3f::ey;
    m_smoothedUp = EGG::Vector3f::ey;
    m_smoothedForward = EGG::Vector3f::ez;
    m_vel1Dir = EGG::Vector3f::ez;
    m_lastDir = EGG::Vector3f::ez;
    m_dir = EGG::Vector3f::ez;
    m_landingDir = EGG::Vector3f::ez;
    m_dirDiff = EGG::Vector3f::zero;
    m_hasLandingDir = false;
    m_outsideDriftAngle = 0.0f;
    m_landingAngle = 0.0f;
    m_outsideDriftLastDir = EGG::Vector3f::ez;
    m_speedRatio = 0.0f;
    m_speedRatioCapped = 0.0f;
    m_kclSpeedFactor = 1.0f;
    m_kclRotFactor = 1.0f;
    m_kclWheelSpeedFactor = 1.0f;
    m_kclWheelRotFactor = 1.0f;

    if (!b2) {
        m_floorCollisionCount = 0;
    }

    m_hopStickX = 0;
    m_hopFrame = 0;
    m_hopUp = EGG::Vector3f::ey;
    m_hopDir = EGG::Vector3f::ez;
    m_divingRot = 0.0f;
    m_standStillBoostRot = 0.0f;
    m_driftState = DriftState::NotDrifting;
    m_smtCharge = 0;
    m_platformCharge = {};
    m_landingChargeBoost = KartBoost::Type::Max;
    m_landingChargeQueued = false;
    m_wallSearch = m_wallRide = m_wallContactGrace = m_wallHopFrames = m_wallLandingFrames = m_wallDepartureFrames =
            m_antiGravityFrames = 0;
    m_halfPipeHoverFrames = 0;
    m_cannonHover = m_hoverCannonLanding = false;
    m_spinBoostCooldown = 0;
    if (!m_entireCourseHover) m_antiGravitySerial = 0;
    m_snakingOpposite = false;
    m_wallRideUp = EGG::Vector3f::ey;
    m_featherFlightFrames = 0;
    m_worldAirTicks = 0;
    m_worldLanded = false;
    clearChargeJumpFlight();
    m_featherLanded = false;
    m_mtCharge = 0;
    m_outsideDriftBonus = 0.0f;
    m_boost.reset();
    m_floorInkClear=false;
    m_zipperBoostTimer = 0;
    m_zipperBoostMax = 0;
    m_reject.reset();
    m_offroadInvincibility = 0;
    m_ssmtCharge = 0;
    m_ssmtLeewayTimer = 0;
    m_ssmtDisableAccelTimer = 0;
    m_nonZipperAirtime = 0;
    m_realTurn = 0.0f;
    m_weightedTurn = 0.0f;

    if (!b1) {
        m_battleRecovery.reset();
        m_scale.set(1.0f);
        m_totalScale = 1.0f;
        m_hitboxScale = 1.0f;
        m_shockSpeedMultiplier = 1.0f;
        m_megaScale = 1.0f;
        m_megaEnding = false;
        m_starTimer = 0;
        m_megaTimer = 0;
        m_powDodgeTimer = 0;
        m_invScale = 1.0f;
        m_mushroomBoostTimer = 0;
        m_shockTimer = 0;
        m_crushTimer = 0;
    }

    m_jumpPadMinSpeed = 0.0f;
    m_jumpPadMaxSpeed = 0.0f;
    m_jumpPadBoostMultiplier = 0.0f;
    m_jumpPadProperties = nullptr;
    m_rampBoost = 0;
    m_autoDriftAngle = 0.0f;
    m_autoDriftStartFrameCounter = 0;

    m_cannonEntryOfsLength = 0.0f;
    m_cannonEntryPos.setZero();
    m_cannonEntryOfs.setZero();
    m_cannonOrthog.setZero();
    m_cannonProgress.setZero();

    m_hopVelY = 0.0f;
    m_hopPosY = 0.0f;
    m_hopGravity = 0.0f;
    m_timeInRespawn = 0;
    m_respawnPreLandTimer = 0;
    m_respawnPostLandTimer = 0;
    m_respawnTimer = 0;
    m_bumpTimer = 0;
    m_drivingDirection = DrivingDirection::Forwards;
    m_padType.makeAllZero();
    m_flags.makeAllZero();
    m_jump->reset();
    m_halfPipe->reset();
    m_rawTurn = 0.0f;
}

/// @addr{0x8058348C}
void KartMove::clear() {
    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::OverZipper)) {
        status.setBit(eStatus::ActionMidZipper);
    }

    clearBoost();
    clearJumpPad();
    clearRampBoost();
    clearZipperBoost();
    clearSsmt();
    clearOffroadInvincibility();
    m_halfPipe->end(false);
    m_jump->end();
    clearRejectRoad();
}

/// @brief Initializes the kart's position and rotation. Calls tire suspension initializers.
/// @addr{0x80584044}
void KartMove::setInitialPhysicsValues(const EGG::Vector3f &position, const EGG::Vector3f &angles) {
    EGG::Quatf quaternion = EGG::Quatf::FromRPY(angles * DEG2RAD);
    EGG::Vector3f newPos = position;
    Field::CollisionInfo info;
    Field::KCLTypeMask kcl_flags = KCL_NONE;

    bool bColliding = Field::CollisionDirector::Instance()->checkSphereFullPush(100.0f, newPos,
            EGG::Vector3f::inf, KCL_ANY, &info, &kcl_flags, 0);

    if (bColliding && (kcl_flags & KCL_TYPE_FLOOR)) {
        newPos = newPos + info.tangentOff + (info.floorNrm * -100.0f);
        newPos += info.floorNrm * bsp().initialYPos;
    }

    setPos(newPos);
    setRot(quaternion);

    sub()->initPhysicsValues();

    physics()->setPos(pos());
    physics()->setVelocity(dynamics()->velocity());

    m_landingDir = bodyFront();
    m_dir = bodyFront();
    m_smoothedForward = bodyFront();
    m_up = bodyUp();
    dynamics()->setTop(m_up);

    for (u16 tireIdx = 0; tireIdx < suspCount(); ++tireIdx) {
        suspension(tireIdx)->setInitialState();
    }
}

/// @stage All
/// @brief Each frame, calculates the kart's movement.
/// @addr{0x805788DC}
/// @details Calls various functions to handle drifts, hops, boosts.
/// Afterwards, calculates the kart's speed and rotation.
/// @brief Retail PlayerSub10_updateSlipstream (USA 0x80580784). A racer inside the
/// sphere (radius 1000 + own bound) 1000 units behind another racer along its
/// KartMove direction (+0x5c) and within that racer's cone (cos 0.982 kart /
/// 0.99 bike), both at least half speed, drafts. After 90 frames of drafting the
/// 135-frame slipstream boost (state bit 65) starts; its physical effects are the
/// 115 boost speed-limit floor in calcAcceleration and the bump weight floor in
/// KartCollide. Each racer re-checks on its turn (one racer per frame).
void KartMove::calcSlipstream() {
    constexpr f32 MIN_SPEED_RATIO = 0.5f;
    constexpr f32 DISTANCE = 1000.0f;
    constexpr f32 CONE_KART = 0.982f;
    constexpr f32 CONE_BIKE = 0.99f;
    constexpr s16 CHARGE_FRAMES = 90;
    constexpr s16 BOOST_FRAMES = 135;
    constexpr f32 CHARGE_STEP = 0.005f;
    constexpr f32 CHARGE_MAX = 1.1f;
    constexpr f32 BOOST_CHARGE = 1.4f;

    auto &status = KartObjectProxy::status();
    const auto *objects = KartObjectManager::Instance();
    const size_t count = objects ? objects->count() : 0;
    if (count < 2) {
        return;
    }
    const u8 self = param()->playerIdx();
    const bool turn = System::RaceManager::Instance()->timer() % count == self;

    if (turn && !m_slipstreamBoost && !m_bulletActive) {
        bool found = false;
        if (status.offBit(eStatus::InAction) && speedRatioCapped() >= MIN_SPEED_RATIO) {
            const EGG::Vector3f &me = pos();
            // Retail KartCollide +0x14: bounding radius * hitbox scale.
            const f32 reach = collide()->boundingRadius() + DISTANCE;
            for (size_t i = 0; i < count; ++i) {
                if (i == self) {
                    continue;
                }
                const KartObject *other = objects->object(i);
                if (other->move()->speedRatioCapped() < MIN_SPEED_RATIO) {
                    continue;
                }
                const EGG::Vector3f &forward = other->move()->dir();
                const EGG::Vector3f gap = me - (other->pos() - forward * DISTANCE);
                if (gap.squaredLength() >= reach * reach) {
                    continue;
                }
                const EGG::Vector3f ahead = other->pos() - me;
                const f32 cone = other->param()->isBike() ? CONE_BIKE : CONE_KART;
                if (ahead.length() * cone < forward.dot(ahead)) {
                    found = true;
                    break;
                }
            }
        }
        if (found) {
            m_slipstreamCharging = true;
        } else {
            m_slipstreamTimer = 0;
            m_slipstreamCharge = 1.0f;
            m_slipstreamCharging = false;
        }
        return;
    }

    if (!m_slipstreamCharging) {
        if ((m_slipstreamBoost && ++m_slipstreamTimer > BOOST_FRAMES) ||
                speedRatioCapped() < MIN_SPEED_RATIO || status.onBit(eStatus::InAction)) {
            m_slipstreamTimer = 0;
            m_slipstreamCharge = 1.0f;
            m_slipstreamBoost = false;
        }
        return;
    }

    m_slipstreamCharge = std::min(CHARGE_MAX, m_slipstreamCharge + CHARGE_STEP);
    if (++m_slipstreamTimer >= CHARGE_FRAMES &&
            status.offBit(eStatus::BeforeRespawn, eStatus::InAction) && !m_bulletActive) {
        m_slipstreamCharging = false;
        m_slipstreamBoost = true;
        m_slipstreamTimer = 0;
        m_slipstreamCharge = BOOST_CHARGE;
    }
}

void KartMove::calc() {
    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::InRespawn)) {
        calcInRespawn();
        return;
    }

    dynamics()->resetInternalVelocity();
    m_burnout.calc();
    calcSsmtStart();
    m_halfPipe->calc();
    calcTop();
    tryEndJumpPad();
    calcRespawnBoost();
    calcSpecialFloor();
    m_jump->calc();
    calcPlatformDriving();
    applyChargeJumpBounce();

    m_bumpTimer = std::max(m_bumpTimer - 1, 0);

    calcAutoDrift();
    calcDirs();
    if (!m_wallRide && !platformJumpFlight()) calcStickyRoad();
    calcOffroad();
    calcTurn();

    if (!m_wallRide && !platformJumpFlight()) {
        if (status.offBit(eStatus::AutoDrift) && !chargeJumping()) {
            if (preparingChargeJump() && status.onBit(eStatus::Hop)) {
                // Keep the native hop timer so a steering input can take over
                // on any frame, including the frame the wheels touch down.
                calcPreDrift();
            } else {
                calcManualDrift();
            }
        }
        if (chargeJumping() || preparingChargeJump()) {
            m_outsideDriftAngle = decayDriftAngle(m_outsideDriftAngle,
                    param()->stats().driftOutsideDecrement);
        }
    }

    calcWheelie();
    calcSsmt();
    calcBoost();
    calcMushroomBoost();
    calcZipperBoost();
    calcSlipstream();
    // RMCU PlayerSub10 update order: POW (0x8057a844), Mega, Star, shock, crush.
    calcPow();
    calcMega();
    calcStar();
    calcShock();
    calcCrushed();
    calcBattleRecovery();
    calcScale();

    if (status.onBit(eStatus::InCannon)) {
        calcCannon();
    }

    calcOffroadInvincibility();
    calcVehicleSpeed();
    if (chargeJumpStage() && m_speedRatioCapped > .85f) m_acceleration -= .035f;
    // Pulsar 200cc keeps accelerate + drift + brake pressed together.
    if (m_speedModifier > 1.0f && status.onBit(eStatus::DriftManual) &&
            status.onBit(eStatus::Accelerate) && status.onBit(eStatus::Brake) &&
            status.onBit(eStatus::TouchingGround) &&
            status.offBit(eStatus::Boost, eStatus::RampBoost, eStatus::JumpPad, eStatus::InAction)) {
        m_acceleration = -1.5f;
    }
    calcAcceleration();
    calcRotation();
}

KartMove::BattleRefillHook KartMove::s_battleRefillHook = nullptr;
void *KartMove::s_battleRefillContext = nullptr;

void KartMove::SetBattleRefillHook(BattleRefillHook hook, void *context) {
    s_battleRefillHook = hook;
    s_battleRefillContext = context;
}

void KartMove::beginBattleProtection() {
    const unsigned mode = static_cast<unsigned>(System::RaceConfig::Instance()->raceScenario().gameMode);
    if (mode != 3 && mode != 9 && mode != 10) return;
    m_battleRecovery.protect();
    status().setBit(eStatus::BattleDamageProtection);
}

void KartMove::loseAllBalloons() {
    if (status().onBit(static_cast<eStatus>(131))) return;
    m_battleRecovery.empty();
    status().setBit(eStatus::BattleDamageProtection, eStatus::BattleEmpty, eStatus::BattleRefillWait);
}

void KartMove::calcBattleRecovery() {
    auto &st = status();
    const bool eligible = st.offBit(eStatus::BeforeRespawn, eStatus::InRespawn,
            eStatus::AfterRespawn, static_cast<eStatus>(131));
    const auto event = m_battleRecovery.step(eligible);
    st.changeBit(m_battleRecovery.protectedFromDamage(), eStatus::BattleDamageProtection);
    switch (event) {
    case BattleRecovery::Event::Vanish:
        st.resetBit(eStatus::BattleRefillWait).setBit(eStatus::BattleRespawnWait);
        if (st.offBit(eStatus::BattleVanish, eStatus::BattleHidden)) st.setBit(eStatus::BattleVanish);
        break;
    case BattleRecovery::Event::Hidden:
        st.resetBit(eStatus::BattleVanish).setBit(eStatus::BattleHidden);
        Item::ItemDirector::Instance()->kartItem(param()->playerIdx()).clear();
        break;
    case BattleRecovery::Event::Wipe:
        ++m_battleWipeSerial;
        break;
    case BattleRecovery::Event::Respawn:
        // RMCU 8057acf0..ad6c: the later vanish state requests a normal
        // respawn. Zero-balloon detection itself never teleports the kart.
        st.resetBit(eStatus::BattleRespawnWait);
        triggerRespawn();
        break;
    default:
        break;
    }
}

/// RMCU 0x8057a844. A trick (Up) arms a ten-frame dodge, or cuts a POW spin in its first
/// eight frames to one rotation; a POW target touching the ground during the hit window
/// starts the POW action (the action gates still apply).
void KartMove::calcPow() {
    constexpr s16 DODGE_FRAMES = 10;
    constexpr u32 SPIN_DODGE_FRAMES = 8;
    if (--m_powDodgeTimer < 0) {
        m_powDodgeTimer = 0;
        if (inputs()->currentState().trick == System::Trick::Up) {
            if (action()->currentAction() == Action::UNK_11) {
                if (action()->frame() < SPIN_DODGE_FRAMES) {
                    action()->dodgePow();
                }
            } else {
                m_powDodgeTimer = DODGE_FRAMES;
            }
        }
    }
    if (action()->powPending()) {
        if (platformItemDodge()) action()->setPowTarget(false);
        else if (status().onBit(eStatus::TouchingGround)) action()->start(Action::UNK_11);
    }
}

/// @addr{0x80584334}
void KartMove::calcRespawnStart() {
    constexpr float RESPAWN_HEIGHT = 700.0f;

    auto *race = System::RaceManager::Instance();
    const auto *jugemPoint = race->jugemPoint(param()->playerIdx());
    EGG::Vector3f respawnPos, respawnRot;
    if (jugemPoint) {
        respawnPos = jugemPoint->pos();
        respawnRot = EGG::Vector3f(0.f, jugemPoint->rot().y, 0.f);
    } else {
        race->findKartStartPoint(respawnPos, respawnRot, param()->playerIdx());
    }
    respawnPos.y += RESPAWN_HEIGHT;

    setInitialPhysicsValues(respawnPos, respawnRot);

    Item::ItemDirector::Instance()->kartItem(param()->playerIdx()).clear();

    status().resetBit(eStatus::TriggerRespawn).setBit(eStatus::InRespawn);

    // RMCU 8057322c..80573324: offline Balloon Battle, empty count and
    // the first respawn tick. The callback also checks the race stage.
    if (s_battleRefillHook) s_battleRefillHook(s_battleRefillContext, param()->playerIdx());

    // Retail DoRespawn (USA 0x8057de08): the point's sound zone (KMP::Holder<JGPT> +0x2c).
    if (s16 zone = jugemPoint ? jugemPoint->soundZone() : 0; zone > 0) {
        cueSoundTrigger(static_cast<u8>(zone - 1));
    }
}

/// @addr{0x80579A50}
void KartMove::calcInRespawn() {
    constexpr f32 LAKITU_VELOCITY = 1.5f;
    constexpr u16 RESPAWN_DURATION = 110;

    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::InRespawn)) {
        return;
    }

    EGG::Vector3f newPos = pos();
    newPos.y -= LAKITU_VELOCITY;
    dynamics()->setPos(newPos);
    dynamics()->setNoGravity(true);

    if (++m_timeInRespawn > RESPAWN_DURATION) {
        status.resetBit(eStatus::InRespawn).setBit(eStatus::AfterRespawn, eStatus::RespawnKillY);
        m_timeInRespawn = 0;
        m_flags.setBit(eFlags::Respawned);
        dynamics()->setNoGravity(false);
    }
}

/// @addr{0x80581C90}
void KartMove::calcRespawnBoost() {
    constexpr s16 RESPAWN_BOOST_DURATION = 30;
    constexpr s16 RESPAWN_BOOST_INPUT_LENIENCY = 4;

    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::AfterRespawn)) {
        if (status.onBit(eStatus::TouchingGround)) {
            if (m_respawnPreLandTimer > 0) {
                if (status.offBit(eStatus::BeforeRespawn, eStatus::InAction)) {
                    activateBoost(KartBoost::Type::AllMt, RESPAWN_BOOST_DURATION);
                    m_respawnTimer = RESPAWN_BOOST_DURATION;
                }
            } else {
                m_respawnPostLandTimer = RESPAWN_BOOST_INPUT_LENIENCY;
            }

            status.resetBit(eStatus::AfterRespawn);
            m_flags.resetBit(eFlags::Respawned);
        }

        m_respawnPreLandTimer = std::max(0, m_respawnPreLandTimer - 1);

        if (m_flags.onBit(eFlags::Respawned) && status.onBit(eStatus::AccelerateStart)) {
            m_respawnPreLandTimer = RESPAWN_BOOST_INPUT_LENIENCY;
            m_flags.resetBit(eFlags::Respawned);
        }
    } else {
        if (m_respawnPostLandTimer > 0) {
            if (status.onBit(eStatus::AccelerateStart)) {
                if (status.offBit(eStatus::BeforeRespawn, eStatus::InAction)) {
                    activateBoost(KartBoost::Type::AllMt, RESPAWN_BOOST_DURATION);
                    m_respawnTimer = RESPAWN_BOOST_DURATION;
                }

                m_respawnPostLandTimer = 0;
            }

            m_respawnPostLandTimer = std::max(0, m_respawnPostLandTimer - 1);
        } else {
            status.resetBit(eStatus::RespawnKillY);
        }
    }

    m_respawnTimer = std::max(0, m_respawnTimer - 1);
}

/// @addr{0x8057D398}
void KartMove::calcTop() {
    // Killer::UpdateUps USA805b20a8: route flight owns both up vectors,
    // including a transient wheel contact with a gap landing ramp.
    if(m_bulletActive&&m_bulletRouteFlight){
        m_smoothedUp=m_up=m_bulletRouteUp;
        dynamics()->setTop(m_up);dynamics()->setStabilizationFactor(.2f);
        return;
    }
    f32 stabilizationFactor = 0.1f;
    m_hasLandingDir = false;
    EGG::Vector3f inputTop = state()->top();
    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::GroundStart) && m_nonZipperAirtime >= 3) {
        m_smoothedUp = inputTop;
        m_up = inputTop;
        m_landingDir = m_dir.perpInPlane(m_smoothedUp, true);
        m_dirDiff = m_landingDir.proj(m_landingDir);
        m_hasLandingDir = true;
    } else {
        if (status.onBit(eStatus::Hop) && m_hopPosY > 0.0f) {
            stabilizationFactor = m_driftingParams->stabilizationFactor;
        } else if (status.onBit(eStatus::TouchingGround)) {
            if ((m_flags.onBit(eFlags::TrickableSurface) || state()->trickableTimer() > 0) &&
                    inputTop.dot(m_dir) > 0.0f && m_speed > 50.0f &&
                    collide()->surfaceFlags().onBit(KartCollide::eSurfaceFlags::NotTrickable)) {
                inputTop = m_up;
            } else {
                m_up = inputTop;
            }

            f32 scalar = 0.8f;

            if (status.onBit(eStatus::HalfPipeRamp) ||
                    (status.offBit(eStatus::Boost, eStatus::RampBoost, eStatus::Wheelie,
                             eStatus::OverZipper) &&
                            (status.offBit(eStatus::ZipperBoost) || m_zipperBoostTimer > 15))) {
                f32 topDotZ = 0.8f - 6.0f * (EGG::Mathf::abs(inputTop.dot(componentZAxis())));
                scalar = std::min(0.8f, std::max(0.3f, topDotZ));
            }

            m_smoothedUp += (inputTop - m_smoothedUp) * scalar;
            m_smoothedUp.normalise();

            f32 bodyDotFront = bodyFront().dot(m_smoothedUp);

            if (bodyDotFront < -0.1f) {
                stabilizationFactor += std::min(0.2f, EGG::Mathf::abs(bodyDotFront) * 0.5f);
            }

            if (collide()->surfaceFlags().onBit(KartCollide::eSurfaceFlags::BoostRamp)) {
                stabilizationFactor = 0.4f;
            }
        } else {
            calcAirtimeTop();
        }
    }

    dynamics()->setStabilizationFactor(stabilizationFactor);

    m_nonZipperAirtime = status.onBit(eStatus::OverZipper) ? 0 : state()->airtime();
    m_flags.changeBit(collide()->surfaceFlags().onBit(KartCollide::eSurfaceFlags::Trickable),
            eFlags::TrickableSurface);
}

/// @addr{0x8057D888}
/// @brief Calculates rotation of the bike due to excessive airtime.
void KartMove::calcAirtimeTop() {
    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::OverZipper) || status.offBit(eStatus::AirtimeOver20)) {
        return;
    }

    if (m_smoothedUp.y <= 0.99f) {
        m_smoothedUp += (EGG::Vector3f::ey - m_smoothedUp) * 0.03f;
        m_smoothedUp.normalise();
    } else {
        m_smoothedUp = EGG::Vector3f::ey;
    }

    if (m_up.y <= 0.99f) {
        m_up += (EGG::Vector3f::ey - m_up) * 0.03f;
        m_up.normalise();
    } else {
        m_up = EGG::Vector3f::ey;
    }
}

/// @stage 2
/// @brief Every frame, calculates any boost resulting from a boost panel.
/// @addr{0x80587590}
void KartMove::calcSpecialFloor() {
    const auto *raceMgr = System::RaceManager::Instance();
    if (!raceMgr->isStageReached(System::RaceManager::Stage::Race)) {
        return;
    }

    if (m_padType.onBit(ePadType::BoostPanel)) {
        tryStartBoostPanel();
    }

    if (m_padType.onBit(ePadType::BoostRamp)) {
        tryStartBoostRamp();
    }

    if (m_padType.onBit(ePadType::JumpPad)) {
        tryStartJumpPad();
    }

    m_padType.makeAllZero();
}

/// @addr{0x8057A140}
void KartMove::setBulletGroundContact(bool contact,const EGG::Vector3f& normal) {
    m_bulletGroundContact=contact;
    if(contact&&!m_bulletRouteFlight){m_smoothedUp=m_up=normal;dynamics()->setTop(normal);}
}

void KartMove::calcDirs() {
    if (platformJumpFlight()) m_dir = m_hopDir;
    if (m_wallRide || platformJumpFlight()) {
        m_vel1Dir = m_smoothedForward = m_dir;
        m_dirDiff.setZero();
        m_flags.resetBit(eFlags::LaunchBoost);
        status().resetBit(eStatus::GroundDirs);
        return;
    }
    // Retail's tyre-plane direction pass still owns ground contact. Only
    // airborne, route-marked Killer flight bypasses that projection.
    if (m_bulletActive && status().offBit(eStatus::InCannon) &&
            (m_bulletRouteFlight || m_bulletGroundContact || (dynamics()->noGravity() && status().offBit(eStatus::TouchingGround)))) {
        m_dir = dynamics()->mainRot().rotateVector(EGG::Vector3f::ez);
        if(m_bulletGroundContact&&!m_bulletRouteFlight)m_dir=m_dir.perpInPlane(m_smoothedUp,true);
        m_vel1Dir = m_dir;
        m_smoothedForward = m_dir; // Camera must advance with the transformed body, not keep its pre-Bullet yaw.
        m_dirDiff.setZero();
        return;
    }
    EGG::Vector3f right = dynamics()->mainRot().rotateVector(EGG::Vector3f::ex);
    EGG::Vector3f local_88 = right.cross(m_smoothedUp);
    local_88.normalise();
    m_flags.setBit(eFlags::LaunchBoost);
    auto &status = KartObjectProxy::status();
    status.resetBit(eStatus::GroundDirs);

    const bool chargePreparation = preparingChargeJump() && status.onBit(eStatus::Hop);
    if (status.offBit(eStatus::InATrick, eStatus::OverZipper) &&
            (chargePreparation ||
                    ((status.onBit(eStatus::TouchingGround) || status.offBit(eStatus::RampBoost) ||
                             !m_jump->isBoostRampEnabled()) &&
                            status.offBit(eStatus::JumpPad) && state()->airtime() <= 5) ||
                    status.onBit(eStatus::JumpPadMushroomCollision,
                            eStatus::NoSparkInvisibleWall))) {
        EGG::Vector3f local_94 = local_88;
        // A drift hop holds the takeoff heading. Charge preparation keeps
        // following the steered nose and the residual drift angle instead.
        if (status.onBit(eStatus::Hop) && !chargePreparation) {
            local_94 = m_hopDir;
        }

        EGG::Matrix34f mat;
        mat.setAxisRotation(DEG2RAD * (m_autoDriftAngle + m_outsideDriftAngle + m_landingAngle),
                m_smoothedUp);
        EGG::Vector3f local_b8 = mat.multVector(local_94);
        local_b8 = local_b8.perpInPlane(m_smoothedUp, true);

        EGG::Vector3f dirDiff = local_b8 - m_dir;

        if (dirDiff.squaredLength() <= std::numeric_limits<f32>::epsilon()) {
            m_dir = local_b8;
            m_dirDiff.setZero();
        } else {
            EGG::Vector3f origDirCross = m_dir.cross(local_b8);
            m_dirDiff += m_kclRotFactor * dirDiff;
            m_dir += m_dirDiff;
            m_dir.normalise();
            m_dirDiff *= 0.1f;
            EGG::Vector3f newDirCross = m_dir.cross(local_b8);

            if (origDirCross.dot(newDirCross) < 0.0f) {
                m_dir = local_b8;
                m_dirDiff.setZero();
            }
        }

        // Retail sets state bit 61 here unless in a burnout (or state bit 72).
        if (status.offBit(eStatus::Burnout)) {
            status.setBit(eStatus::GroundDirs);
        }
        m_vel1Dir = m_dir.perpInPlane(m_smoothedUp, true);
        m_flags.resetBit(eFlags::LaunchBoost);
    } else {
        m_vel1Dir = m_dir;
    }

    if (status.offBit(eStatus::OverZipper)) {
        m_jump->tryStart(m_smoothedUp.cross(m_dir));
    }

    EGG::Vector3f nextDir = m_up.cross(local_88);
    m_smoothedForward = nextDir.cross(m_up);
    m_smoothedForward.normalise();

    if (m_hasLandingDir) {
        f32 dot = m_dir.dot(m_landingDir);
        EGG::Vector3f cross = m_dir.cross(m_landingDir);
        f32 crossDot = cross.length();
        f32 angle = EGG::Mathf::atan2(crossDot, dot);
        angle = EGG::Mathf::abs(angle);

        f32 fVar4 = 1.0f;
        if (cross.dot(m_smoothedUp) < 0.0f) {
            fVar4 = -1.0f;
        }

        m_landingAngle += (angle * RAD2DEG) * fVar4;
    }

    if (m_landingAngle <= 0.0f) {
        if (m_landingAngle < 0.0f) {
            m_landingAngle = std::min(0.0f, m_landingAngle + 2.0f);
        }
    } else {
        m_landingAngle = std::max(0.0f, m_landingAngle - 2.0f);
    }
}

/// @addr{0x80583B88}
void KartMove::calcStickyRoad() {
    constexpr f32 STICKY_RADIUS = 200.0f;
    constexpr Field::KCLTypeMask STICKY_MASK =
            KCL_TYPE_BIT(COL_TYPE_STICKY_ROAD) | KCL_TYPE_BIT(COL_TYPE_MOVING_WATER);

    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::OverZipper)) {
        status.resetBit(eStatus::StickyRoad);
        return;
    }

    if ((status.offBit(eStatus::StickyRoad) &&
                collide()->surfaceFlags().offBit(KartCollide::eSurfaceFlags::Trickable)) ||
            EGG::Mathf::abs(m_speed) <= 20.0f) {
        return;
    }

    EGG::Vector3f pos = dynamics()->pos();
    EGG::Vector3f vel = dynamics()->movingObjVel() + m_speed * m_vel1Dir;
    Field::CollisionInfo colInfo;
    colInfo.bbox.setZero();
    Field::KCLTypeMask kcl_flags = KCL_NONE;
    bool stickyRoad = false;

    for (size_t i = 0; i < 3; ++i) {
        EGG::Vector3f newPos = pos + vel;
        if (Field::CollisionDirector::Instance()->checkSphereFull(STICKY_RADIUS, newPos,
                    EGG::Vector3f::inf, STICKY_MASK, &colInfo, &kcl_flags, 0)) {
            m_vel1Dir = m_vel1Dir.perpInPlane(colInfo.floorNrm, true);
            dynamics()->setMovingObjVel(dynamics()->movingObjVel().rej(colInfo.floorNrm));
            dynamics()->setMovingRoadVel(dynamics()->movingRoadVel().rej(colInfo.floorNrm));

            if (status.onBit(eStatus::MovingWaterStickyRoad)) {
                m_up = colInfo.floorNrm;
                m_smoothedUp = colInfo.floorNrm;
            }

            stickyRoad = true;

            break;
        }
        vel *= 0.5f;
        pos += -STICKY_RADIUS * componentYAxis();
    }

    if (!stickyRoad) {
        status.resetBit(eStatus::StickyRoad);
    }
}

/// @stage 2
/// @brief Each frame, computes rotation and speed scalars from the floor KCL.
/// @addr{0x8057C3D4}
void KartMove::calcOffroad() {
    auto &status = KartObjectProxy::status();

    // Retail RMCU 0x69b3c directly checks Bullet, Cloud and Mega state.
    // Their immunity ends with the state, without creating a boost timer.
    if (m_bulletActive || status.onBit(eStatus::BoostOffroadInvincibility,
                eStatus::ThunderCloud, eStatus::Mega)) {
        m_kclSpeedFactor = 1.0f;
        m_kclRotFactor = param()->stats().kclRot[0];
    } else {
        bool anyWheel = status.onBit(eStatus::AnyWheelCollision);
        if (anyWheel) {
            m_kclSpeedFactor = m_kclWheelSpeedFactor;
            m_floorCollisionCount = m_floorCollisionCount != 0 ? m_floorCollisionCount : 1;
            m_kclRotFactor = m_kclWheelRotFactor / static_cast<f32>(m_floorCollisionCount);
        }

        if (status.onBit(eStatus::VehicleBodyFloorCollision)) {
            const CollisionData &colData = collisionData();
            if (anyWheel) {
                if (colData.speedFactor < m_kclWheelSpeedFactor) {
                    m_kclSpeedFactor = colData.speedFactor;
                }
                m_kclRotFactor = (m_kclWheelRotFactor + colData.rotFactor) /
                        static_cast<f32>(m_floorCollisionCount + 1);
            } else {
                m_kclSpeedFactor = colData.speedFactor;
                m_kclRotFactor = colData.rotFactor;
            }
        }
    }

    calcRisingWater();
    // Retail GP offroad frames (USA 80575ce4): actual offroad contact,
    // grounded, outside rescue and without a slowdown immunity.
    if (status.onBit(eStatus::TouchingGround) && status.offBit(eStatus::BeforeRespawn) &&
            collide()->surfaceFlags().onBit(KartCollide::eSurfaceFlags::Offroad) &&
            !m_bulletActive && status.offBit(eStatus::BoostOffroadInvincibility,
                    eStatus::ThunderCloud, eStatus::Mega)) {
        ++m_offroadFrameSerial;
    }
}

/// @addr{0x8058677C}
void KartMove::calcRisingWater() {
    // Original RMCU 8057ff90 clears word at KartState+8 bit 21:
    // KartState has a vtable before its bitfield, so this is status 53,
    // not MovingWaterDecaySpeed (85). KartEffect reads this water flag.
    status().resetBit(eStatus::Diving);
    auto *objDir = Field::ObjectDirector::Instance();
    auto *psea = objDir->psea();
    if (!psea) {
        return;
    }

    f32 pos = wheelPos(0).y;
    u16 count = tireCount();
    for (u16 wheelIdx = 0; wheelIdx < count; ++wheelIdx) {
        f32 tmp = wheelEdgePos(wheelIdx).y;
        if (wheelIdx == 0 || tmp < pos) {
            pos = tmp;
        }
    }

    if (objDir->risingWaterKillPlaneHeight() > pos) {
        collide()->activateOob(true, nullptr, false, false);
    }

    f32 dist = -objDir->distAboveRisingWater(pos);
    if (dist > 0.0f) {
        status().setBit(eStatus::Diving); // Original 805800f0..f8, before boost immunity.
        if (status().offBit(Kart::eStatus::BoostOffroadInvincibility)) {
            f32 speedScale = std::min(1.0f, dist / 100.0f);
            m_kclSpeedFactor = 1.0f - (1.0f - param()->stats().kclSpeed[3]) * speedScale;
        }
    }
}

/// @addr{0x80582694}
void KartMove::calcBoost() {
    auto &status = KartObjectProxy::status();

    if (m_boost.calc()) {
        status.setBit(eStatus::Accelerate);
    } else {
        status.resetBit(eStatus::Boost);
    }

    calcRampBoost();
}

/// @addr{0x80582804}
void KartMove::calcRampBoost() {
    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::RampBoost)) {
        return;
    }

    status.setBit(eStatus::Accelerate);
    if (--m_rampBoost < 1) {
        m_rampBoost = 0;
        status.resetBit(eStatus::RampBoost);
    }
}

/// @addr{Inlined in 0x805828CC}
/// @stage 2
/// @brief Computes the current cooldown duration between braking and reversing.
void KartMove::calcDisableBackwardsAccel() {
    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::DisableBackwardsAccel)) {
        return;
    }

    if (--m_ssmtDisableAccelTimer < 0 ||
            (m_flags.offBit(eFlags::SsmtLeeway) && status.offBit(eStatus::Brake))) {
        status.resetBit(eStatus::DisableBackwardsAccel);
        m_ssmtDisableAccelTimer = 0;
    }
}

/// @addr{0x805828CC}
/// @stage 2
/// @brief Calculates standstill mini-turbo components, if applicable.
void KartMove::calcSsmt() {
    constexpr s16 MAX_SSMT_CHARGE = 75;
    constexpr s16 SSMT_BOOST_FRAMES = 30;
    constexpr s16 LEEWAY_FRAMES = 1;
    constexpr s16 DISABLE_ACCEL_FRAMES = 20;

    calcDisableBackwardsAccel();

    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::ChargingSSMT)) {
        if (++m_ssmtCharge > MAX_SSMT_CHARGE) {
            m_ssmtCharge = MAX_SSMT_CHARGE;
            m_flags.setBit(eFlags::SsmtCharged);
            m_ssmtLeewayTimer = 0;
        }

        return;
    }

    m_ssmtCharge = 0;

    if (m_flags.offBit(eFlags::SsmtCharged)) {
        return;
    }

    if (m_flags.onBit(eFlags::SsmtLeeway)) {
        if (--m_ssmtLeewayTimer < 0) {
            m_ssmtLeewayTimer = 0;
            m_flags.resetBit(eFlags::SsmtCharged, eFlags::SsmtLeeway);
            m_ssmtDisableAccelTimer = DISABLE_ACCEL_FRAMES;
            status.setBit(eStatus::DisableBackwardsAccel);
        } else {
            if (status.offBit(eStatus::Accelerate, eStatus::Brake)) {
                activateBoost(KartBoost::Type::AllMt, SSMT_BOOST_FRAMES);
                m_ssmtLeewayTimer = 0;
                m_flags.resetBit(eFlags::SsmtCharged, eFlags::SsmtLeeway);
            }
        }
    } else {
        if (status.onBit(eStatus::Accelerate) && status.offBit(eStatus::Brake)) {
            activateBoost(KartBoost::Type::AllMt, SSMT_BOOST_FRAMES);
            m_ssmtLeewayTimer = 0;
            m_flags.resetBit(eFlags::SsmtCharged, eFlags::SsmtLeeway);
        } else {
            m_ssmtLeewayTimer = LEEWAY_FRAMES;
            m_flags.setBit(eFlags::SsmtLeeway);
            status.setBit(eStatus::DisableBackwardsAccel);
            m_ssmtDisableAccelTimer = LEEWAY_FRAMES;
        }
    }
}

/// @stage 2
/// @addr{0x8057E804}
/// @brief Each frame, checks for hop or slipdrift. Computes drift direction based on player input.
/// @return Whether or not we are hopping or slipdrifting.
bool KartMove::calcPreDrift() {
    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::TouchingGround, eStatus::Hop, eStatus::DriftManual)) {
        if (status.onBit(eStatus::StickLeft, eStatus::StickRight)) {
            if (status.offBit(eStatus::DriftInput)) {
                status.resetBit(eStatus::SlipdriftCharge);
            } else if (status.offBit(eStatus::SlipdriftCharge)) {
                if (m_hopStickX == 0) {
                    if (status.onBit(eStatus::StickRight)) {
                        m_hopStickX = -1;
                    } else if (status.onBit(eStatus::StickLeft)) {
                        m_hopStickX = 1;
                    }
                    status.setBit(eStatus::SlipdriftCharge);
                    onHop();
                }
            }
        }
    }

    if (status.onBit(eStatus::Hop)) {
        if (m_hopStickX == 0) {
            if (status.onBit(eStatus::StickRight)) {
                m_hopStickX = -1;
            } else if (status.onBit(eStatus::StickLeft)) {
                m_hopStickX = 1;
            }
        }
        if (m_hopFrame < 3) {
            ++m_hopFrame;
        }
    } else if (status.onBit(eStatus::SlipdriftCharge)) {
        m_hopFrame = 0;
    }

    return status.onBit(eStatus::Hop, eStatus::SlipdriftCharge);
}

/// @stage All
/// @brief Clears drift state. Called when touching ground and drift is canceled.
/// @addr{0x8057EA50}
void KartMove::resetDriftManual() {
    m_hopStickX = 0;
    m_hopFrame = 0;
    status().resetBit(eStatus::Hop, eStatus::DriftManual);
    m_driftState = DriftState::NotDrifting;
    m_smtCharge = 0;
    m_mtCharge = 0;
}

/// @stage 2
/// @addr{0x8057E348}
void KartMove::clearDrift() {
    m_flags.resetBit(eFlags::DriftReset, eFlags::AutoDriftHop);
    m_outsideDriftAngle = 0.0f;
    m_hopStickX = 0;
    m_hopFrame = 0;
    m_driftState = DriftState::NotDrifting;
    m_smtCharge = 0;
    m_mtCharge = 0;
    m_outsideDriftBonus = 0.0f;
    status().resetBit(eStatus::Hop, eStatus::SlipdriftCharge, eStatus::DriftManual,
            eStatus::DriftAuto);
    m_autoDriftAngle = 0.0f;
    m_hopStickX = 0;
    m_autoDriftStartFrameCounter = 0;
}

/// @addr{0x80582DB4}
void KartMove::clearJumpPad() {
    m_jumpPadMinSpeed = 0.0f;
    status().resetBit(eStatus::JumpPad);
}

/// @addr{0x80582DD8}
void KartMove::clearRampBoost() {
    m_rampBoost = 0;
    status().resetBit(eStatus::RampBoost);
}

/// @addr{0x80582F38}
void KartMove::clearZipperBoost() {
    m_zipperBoostTimer = 0;
    status().resetBit(eStatus::ZipperBoost);
}

/// @addr{0x80582D94}
void KartMove::clearBoost() {
    m_boost.resetActive();
    status().resetBit(eStatus::Boost);
}

/// @addr{0x80582F58}
void KartMove::clearSsmt() {
    m_ssmtCharge = 0;
    m_ssmtLeewayTimer = 0;
    m_ssmtDisableAccelTimer = 0;
    m_flags.resetBit(eFlags::SsmtCharged, eFlags::SsmtLeeway);
}

/// @addr{0x80582F7C}
void KartMove::clearOffroadInvincibility() {
    m_offroadInvincibility = 0;
    status().resetBit(eStatus::BoostOffroadInvincibility);
}

void KartMove::clearRejectRoad() {
    status().resetBit(eStatus::RejectRoadTrigger, eStatus::NoSparkInvisibleWall);
}

namespace {
f32 driftSurfaceScale(const KartCollide &collision, const Status &status,
        const CollisionData &bodyContact, f32 speedFactor) {
    const auto *config = System::RaceConfig::Instance();
    if (!config || !config->raceScenario().freeRoam || status.onBit(eStatus::Diving)) {
        return 1.0f;
    }

    // Body-only floor hits can be cleared from the surface flags before the
    // wheel pass. Their closest KCL entry still identifies off-road support.
    constexpr auto offroadMask = KCL_TYPE_BIT(COL_TYPE_WEAK_OFF_ROAD) |
            KCL_TYPE_BIT(COL_TYPE_OFF_ROAD) | KCL_TYPE_BIT(COL_TYPE_HEAVY_OFF_ROAD);
    if (collision.surfaceFlags().onBit(KartCollide::eSurfaceFlags::Offroad) ||
            (status.onBit(eStatus::VehicleBodyFloorCollision) &&
                    (bodyContact.closestFloorFlags & offroadMask))) {
        return speedFactor;
    }
    return 1.0f;
}
} // namespace

/// @stage 2
/// @brief Each frame, handles automatic transmission drifting.
/// @addr{0x8057E0DC}
void KartMove::calcAutoDrift() {
    constexpr s16 AUTO_DRIFT_START_DELAY = 12;

    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::AutoDrift)) {
        return;
    }

    const bool entryHop = m_flags.onBit(eFlags::AutoDriftHop);
    const bool grounded = status.onBit(eStatus::TouchingGround);
    const bool interrupted = status.onBit(eStatus::InAction, eStatus::BeforeRespawn, eStatus::InRespawn,
            eStatus::CannonStart, eStatus::InCannon, eStatus::OverZipper, eStatus::Bullet);
    if (entryHop && (interrupted || status.offBit(eStatus::Hop) || (grounded && m_hopVelY <= 0.f))) {
        m_flags.resetBit(eFlags::AutoDriftHop);
        status.resetBit(eStatus::Hop);
    }

    // Judge the drift against the speed available on this off-road surface.
    const f32 minimumSpeed = MINIMUM_DRIFT_THRESOLD * m_baseSpeed / m_speedModifier *
            driftSurfaceScale(*collide(), status, collisionData(), m_kclSpeedFactor);
    if (m_speed >= minimumSpeed && !chargeJumping() && !preparingChargeJump() && !m_wallRide &&
            !platformJumpFlight() &&
            status.offBit(eStatus::OverZipper, eStatus::RejectRoadTrigger, eStatus::Wheelie) &&
            EGG::Mathf::abs(state()->stickX()) > 0.85f) {
        m_autoDriftStartFrameCounter =
                std::min<s16>(AUTO_DRIFT_START_DELAY, m_autoDriftStartFrameCounter + 1);
    } else {
        m_autoDriftStartFrameCounter = 0;
    }

    const bool entering = m_autoDriftStartFrameCounter >= AUTO_DRIFT_START_DELAY;
    if (entering && !entryHop && !m_cpu && grounded && !interrupted &&
            status.offBit(eStatus::DriftAuto, eStatus::Hop, eStatus::JumpPad, eStatus::InATrick)) {
        const auto *race = System::RaceManager::Instance();
        const unsigned player = param()->playerIdx();
        const auto &scenario = System::RaceConfig::Instance()->raceScenario();
        // Automatic keeps its native steering threshold. The local driver
        // uses the same takeoff and suspension as the manual drift hop.
        if (scenario.players[player].type == System::RaceConfig::Player::Type::Local &&
                race->stage() == System::RaceManager::Stage::Race && !race->player(player).finished()) {
            startAutomaticDriftHop();
        }
    }
    if (entering && m_flags.offBit(eFlags::AutoDriftHop)) {
        status.setBit(eStatus::DriftAuto);

        if (status.onBit(eStatus::TouchingGround)) {
            if (state()->stickX() < 0.0f) {
                m_hopStickX = 1;
                m_autoDriftAngle -= 30.0f * param()->stats().driftAutomaticTightness;

            } else {
                m_hopStickX = -1;
                m_autoDriftAngle += 30.0f * param()->stats().driftAutomaticTightness;
            }
        }

        f32 halfTarget = 0.5f * param()->stats().driftOutsideTargetAngle;
        m_autoDriftAngle = std::min(halfTarget, std::max(-halfTarget, m_autoDriftAngle));
    } else {
        status.resetBit(eStatus::DriftAuto);
        m_hopStickX = 0;

        m_autoDriftAngle = decayDriftAngle(m_autoDriftAngle, param()->stats().driftOutsideDecrement);
    }

    EGG::Quatf angleAxis;
    angleAxis.setAxisRotation(-m_autoDriftAngle * DEG2RAD, m_up);
    physics()->composeExtraRot(angleAxis);
}

void KartMove::startAutomaticDriftHop() {
    auto &flags = status();
    if (flags.onBit(eStatus::AutoDrift) && flags.onBit(eStatus::TouchingGround) &&
            flags.offBit(eStatus::Hop, eStatus::InAction, eStatus::BeforeRespawn, eStatus::InRespawn,
                    eStatus::CannonStart, eStatus::InCannon, eStatus::JumpPad, eStatus::InATrick,
                    eStatus::OverZipper, eStatus::Bullet, eStatus::Brake) &&
            !platformJumpFlight() && !m_wallRide) {
        hop();
        m_flags.setBit(eFlags::AutoDriftHop);
    }
}

/// @stage 2
/// @brief Each frame, handles hopping, drifting, and mini-turbos.
/// @addr{0x8057DC44}
void KartMove::calcManualDrift() {
    bool isHopping = calcPreDrift();
    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::OverZipper)) {
        const EGG::Vector3f rotZ = dynamics()->mainRot().rotateVector(EGG::Vector3f::ez);

        if (status.offBit(eStatus::TouchingGround) &&
                param()->stats().driftType != KartParam::Stats::DriftType::Inside_Drift_Bike &&
                status.offBit(eStatus::JumpPadMushroomCollision) &&
                status.onBit(eStatus::DriftManual, eStatus::SlipdriftCharge) &&
                m_flags.onBit(eFlags::LaunchBoost)) {
            const EGG::Vector3f up = dynamics()->mainRot().rotateVector(EGG::Vector3f::ey);
            EGG::Vector3f driftRej = m_outsideDriftLastDir.rej(up);

            if (driftRej.normalise() != 0.0f) {
                f32 rejCrossDirMag = driftRej.cross(rotZ).length();
                f32 angle = EGG::Mathf::atan2(rejCrossDirMag, driftRej.dot(rotZ));
                f32 sign = 1.0f;
                if ((rotZ.z * (rotZ.x - driftRej.x)) - (rotZ.x * (rotZ.z - driftRej.z)) > 0.0f) {
                    sign = -1.0f;
                }

                m_outsideDriftAngle += angle * RAD2DEG * sign;
            }
        }

        m_outsideDriftLastDir = rotZ;
    }

    // TODO: Is this backwards/inverted?
    if (((status.offBit(eStatus::Hop) || m_hopFrame < 3) &&
                status.offBit(eStatus::SlipdriftCharge)) ||
            (status.onBit(eStatus::InAction) || status.offBit(eStatus::TouchingGround))) {
        if (canHop()) {
            hop();
            isHopping = true;
        }
    } else {
        startManualDrift();
        isHopping = false;
    }

    m_flags.resetBit(eFlags::DriftReset);

    if (status.offBit(eStatus::DriftManual)) {
        if (!isHopping && status.onBit(eStatus::TouchingGround)) {
            resetDriftManual();

            if (action()->flags().offBit(KartAction::eFlags::Rotating) || m_speed <= 20.0f) {
                m_outsideDriftAngle = decayDriftAngle(m_outsideDriftAngle,
                        param()->stats().driftOutsideDecrement);
            }
        }
    } else {
        // The native check uses > to maintain drift, and >= to start one.
        const f32 minimumSpeed = MINIMUM_DRIFT_THRESOLD * m_baseSpeed / m_speedModifier *
                driftSurfaceScale(*collide(), status, collisionData(), m_kclSpeedFactor);
        const bool canMaintainDrift = m_speed > minimumSpeed;

        if (status.offBit(eStatus::OverZipper) &&
                (status.offAnyBit(eStatus::DriftInput, eStatus::Accelerate) ||
                        status.onBit(eStatus::InAction, eStatus::RejectRoadTrigger,
                                eStatus::Wall3Collision, eStatus::WallCollision) ||
                        !canMaintainDrift)) {
            if (canMaintainDrift) {
                releaseMt();
            }

            resetDriftManual();
            m_flags.setBit(eFlags::DriftReset);
        } else {
            controlOutsideDriftAngle();
        }
    }
}

/// @stage 2
/// @brief Called when the player lands from a drift hop, or to start a slipdrift.
/// @addr{0x8057E3F4}
void KartMove::startManualDrift() {
    constexpr f32 OUTSIDE_DRIFT_BONUS = 0.5f;

    const auto &stats = param()->stats();
    auto &status = KartObjectProxy::status();

    if (stats.driftType != KartParam::Stats::DriftType::Inside_Drift_Bike) {
        f32 driftAngle = 0.0f;

        if (status.onBit(eStatus::Hop)) {
            const EGG::Vector3f rotZ = dynamics()->mainRot().rotateVector(EGG::Vector3f::ez);
            EGG::Vector3f rotRej = rotZ.rej(m_hopUp);

            if (rotRej.normalise() != 0.0f) {
                const EGG::Vector3f hopCrossRot = m_hopDir.cross(rotRej);
                driftAngle =
                        EGG::Mathf::atan2(hopCrossRot.length(), m_hopDir.dot(rotRej)) * RAD2DEG;
            }
        }

        m_outsideDriftAngle += driftAngle * static_cast<f32>(-m_hopStickX);
        m_outsideDriftAngle = std::max(-60.0f, std::min(60.0f, m_outsideDriftAngle));
    }

    status.resetBit(eStatus::Hop, eStatus::SlipdriftCharge);

    if (status.offBit(eStatus::DriftInput)) {
        return;
    }

    const f32 minimumSpeed = MINIMUM_DRIFT_THRESOLD * m_baseSpeed / m_speedModifier *
            driftSurfaceScale(*collide(), status, collisionData(), m_kclSpeedFactor);
    if (m_hopStickX == 0 || m_speed < minimumSpeed) {
        return;
    }

    status.setBit(eStatus::DriftManual).resetBit(eStatus::Hop);
    m_driftState = DriftState::ChargingMt;
    m_snakingOpposite = false;
    m_outsideDriftBonus = OUTSIDE_DRIFT_BONUS * (m_speedRatioCapped * stats.driftManualTightness);
}

/// @stage 2
/// @brief Stops charging a mini-turbo, and applies boost if charged.
/// @addr{0x80582F9C}
void KartMove::releaseMt() {
    if (m_driftState >= DriftState::ChargedMt && status().offBit(eStatus::Brake)) {
        applyDriftTurbo(m_driftState);
    }
    m_driftState = DriftState::NotDrifting;
}

void KartMove::setCpuDriftVisual(s32 direction, DriftState tier) {
    m_cpuDriftDirection = direction;
    m_cpuDriftVisual = tier;
    m_cpuDriftPose += .25f * (static_cast<f32>(direction) - m_cpuDriftPose);
    if (EGG::Mathf::abs(m_cpuDriftPose) < .001f) m_cpuDriftPose = 0.f;
}

void KartMove::clearCpuDriftVisual() {
    m_cpuDriftDirection = 0;
    m_cpuDriftPose = 0.f;
    m_cpuDriftVisual = DriftState::NotDrifting;
}

void KartMove::releaseCpuDriftTurbo(DriftState tier) {
    applyDriftTurbo(tier);
}

s16 KartMove::driftTurboDuration(DriftState tier) const {
    const s16 base = param()->stats().miniTurbo;
    if (tier == DriftState::ChargedUmt) return 5 * base;
    if (tier == DriftState::ChargedSmt) return 3 * base;
    return base;
}

void KartMove::applyDriftTurbo(DriftState tier) {
    if (status().offBit(eStatus::BeforeRespawn, eStatus::InAction)) {
        activateBoost(KartBoost::Type::AllMt, driftTurboDuration(tier));
        // Retail ReleaseMT increments GP stats even if the timer was already longer
        // (USA 0x8057c9a0); this is not the shared boost activation counter.
        ++m_miniTurboSerial;
        if (tier == DriftState::ChargedUmt) m_ultraTurboSerial = m_miniTurboSerial;
        cueSound(SoundCue::BoostVoice); // retail asks again whether or not it activated
    }
}

/// @stage 2
/// @brief Every frame, handles mini-turbo charging and outside drifting bike rotation.
/// @addr{0x8057EAB8}
void KartMove::controlOutsideDriftAngle() {
    if (state()->airtime() > 5) {
        return;
    }

    if (param()->stats().driftType != KartParam::Stats::DriftType::Inside_Drift_Bike) {
        if (m_hopStickX == -1) {
            f32 angle = m_outsideDriftAngle;
            f32 targetAngle = param()->stats().driftOutsideTargetAngle;
            if (angle > targetAngle) {
                m_outsideDriftAngle = std::max(m_outsideDriftAngle - 2.0f, targetAngle);
            } else if (angle < targetAngle) {
                m_outsideDriftAngle += 150.0f * param()->stats().driftManualTightness;
                m_outsideDriftAngle = std::min(m_outsideDriftAngle, targetAngle);
            }
        } else if (m_hopStickX == 1) {
            f32 angle = m_outsideDriftAngle;
            f32 targetAngle = -param()->stats().driftOutsideTargetAngle;
            if (targetAngle > angle) {
                m_outsideDriftAngle = std::min(m_outsideDriftAngle + 2.0f, targetAngle);
            } else if (targetAngle < angle) {
                m_outsideDriftAngle -= 150.0f * param()->stats().driftManualTightness;
                m_outsideDriftAngle = std::max(m_outsideDriftAngle, targetAngle);
            }
        }
    }

    calcMtCharge();
}

/// @stage 1+
/// @brief Every frame, calculates kart rotation based on player input.
/// @addr{0x8057C69C}
void KartMove::calcRotation() {
    if (m_wallRide || m_wallHopFrames) {
        calcRotCannon(m_dir);
        return;
    }
    if (m_chargeFlightFrames) {
        // Match the flight heading instead of adding normal steering yaw
        // on top of the charge jump's bounded turn.
        auto front = dynamics()->mainRot().rotateVector(EGG::Vector3f::ez);
        front.y = 0.f;
        const float yawError = EGG::Mathf::atan2(front.cross(m_hopDir).y, front.dot(m_hopDir));
        calcVehicleRotation(.25f * yawError);
        return;
    }
    f32 turn;
    auto &status = KartObjectProxy::status();
    bool drifting = state()->isDrifting() && status.offBit(eStatus::JumpPadMushroomCollision);
    bool autoDrift = status.onBit(eStatus::AutoDrift);
    const auto &stats = param()->stats();

    if (drifting) {
        turn = autoDrift ? stats.driftAutomaticTightness : stats.driftManualTightness;
    } else {
        turn = autoDrift ? stats.handlingAutomaticTightness : stats.handlingManualTightness;
    }

    if (drifting && stats.driftType != KartParam::Stats::DriftType::Inside_Drift_Bike) {
        m_outsideDriftBonus *= 0.99f;
        turn += m_outsideDriftBonus;
    }

    bool forwards = true;
    if (status.onBit(eStatus::Brake) && m_speed <= 0.0f) {
        forwards = false;
    }

    turn *= m_realTurn;
    if (status.onBit(eStatus::ChargingSSMT)) {
        turn = m_realTurn * 0.04f;
    } else {
        if (status.onBit(eStatus::Hop) && m_hopPosY > 0.0f) {
            turn *= 1.4f;
        }

        if (!drifting) {
            bool noTurn = false;
            if (status.offBit(eStatus::WallCollision, eStatus::Wall3Collision) &&
                    EGG::Mathf::abs(m_speed) < 1.0f) {
                if (!(status.onBit(eStatus::Hop) && m_hopPosY > 0.0f)) {
                    turn = 0.0f;
                    noTurn = true;
                }
            }
            if (forwards && !noTurn) {
                if (m_speed >= 20.0f) {
                    turn *= 0.5f;
                    if (m_speed < 70.0f) {
                        turn += (1.0f - (m_speed - 20.0f) / 50.0f) * turn;
                    }
                } else {
                    turn = (turn * 0.4f) + (m_speed / 20.0f) * (turn * 0.6f);
                }
            }
        }

        if (!forwards) {
            turn = -turn;
        }

        if (status.onBit(eStatus::ZipperBoost) && status.offBit(eStatus::DriftManual)) {
            turn *= 2.0f;
        }

        f32 stickX = EGG::Mathf::abs(state()->stickX());
        if (autoDrift && stickX > 0.3f) {
            f32 stickScalar = (stickX - 0.3f) / 0.7f;
            stickX = drifting ? 0.2f : 0.5f;
            turn += stickScalar * (turn * stickX * m_speedRatioCapped);
        }
    }

    if (status.offBit(eStatus::InAction, eStatus::ZipperTrick)) {
        if (status.offBit(eStatus::TouchingGround)) {
            if (status.onBit(eStatus::RampBoost) && m_jump->isBoostRampEnabled()) {
                turn = 0.0f;
            } else if (status.offBit(eStatus::JumpPadMushroomCollision)) {
                u32 airtime = state()->airtime();
                if (airtime >= 70) {
                    turn = 0.0f;
                } else if (airtime >= 30) {
                    turn = std::max(0.0f, turn * (1.0f - (airtime - 30) * 0.025f));
                }
            }
        }

        const EGG::Vector3f forward = dynamics()->mainRot().rotateVector(EGG::Vector3f::ez);
        f32 angle = EGG::Mathf::atan2(forward.cross(m_dir).length(), forward.dot(m_dir));
        angle = EGG::Mathf::abs(angle) * RAD2DEG;

        if (angle > 60.0f) {
            turn *= std::max(0.0f, 1.0f - (angle - 60.0f) / 40.0f);
        }
    }

    calcVehicleRotation(turn);
}

/// @stage 2
/// @brief Every frame, computes speed based on acceleration and any active boosts.
/// @addr{0x8057AB68}
void KartMove::calcVehicleSpeed() {
    const auto *raceMgr = System::RaceManager::Instance();
    auto &status = KartObjectProxy::status();

    if (platformJumpFlight()) {
        m_acceleration = m_chargeFlightFrames && status.onBit(eStatus::Boost) ? m_boost.acceleration() : 0.f;
        m_speedDragMultiplier = 1.f;
        return;
    }

    if (raceMgr->isStageReached(System::RaceManager::Stage::Race)) {
        f32 speedFix = dynamics()->speedFix();
        if (status.onBit(eStatus::InAction) ||
                ((status.onBit(eStatus::WallCollisionStart) || state()->wallBonkTimer() == 0 ||
                         EGG::Mathf::abs(speedFix) >= 3.0f) &&
                        status.offBit(eStatus::DriftManual))) {
            m_speed += speedFix;
        }
    }

    if (m_speed < -20.0f) {
        m_speed += 0.5f;
    }

    bool water = false;

    if (status.offBit(eStatus::CpuRecovery) &&
            (status.onBit(eStatus::MovingWaterVertical) ||
            (status.onBit(eStatus::MovingWaterDecaySpeed) &&
                    status.offBit(eStatus::MushroomBoost) && EGG::Mathf::abs(m_speed) > 5.0f))) {
        water = true;
        m_speed *= collide()->pullPath().roadSpeedDecay();
    }

    m_acceleration = 0.0f;
    m_speedDragMultiplier = 1.0f;

    if (status.onBit(eStatus::InAction)) {
        action()->calcVehicleSpeed();
        return;
    }

    if ((status.onAllBit(eStatus::SoftWallPush, eStatus::TouchingGround) &&
                status.offBit(eStatus::AnyWheelCollision)) ||
            status.offBit(eStatus::TouchingGround) ||
            status.onBit(eStatus::DisableAcceleration, eStatus::ChargingSSMT)) {
        if (status.onBit(eStatus::RampBoost) && state()->airtime() < 4) {
            m_acceleration = 7.0f;
        } else {
            if (status.onBit(eStatus::JumpPad) && status.offBit(eStatus::Accelerate)) {
                m_speedDragMultiplier = 0.99f;
            } else {
                if (status.onBit(eStatus::OverZipper)) {
                    m_speedDragMultiplier = 0.999f;
                } else {
                    if (state()->airtime() > 5) {
                        m_speedDragMultiplier = 0.999f;
                    }
                }
            }
            m_speed *= m_speedDragMultiplier;
        }
    } else if (status.offBit(eStatus::Boost)) {
        if (status.offBit(eStatus::JumpPad, eStatus::RampBoost)) {
            if (status.onBit(eStatus::Accelerate)) {
                // Retail RMCU 0x68574..0x68594, section 5 + 0x2bfc.
                m_acceleration = status.onBit(eStatus::Star, eStatus::ThunderCloud, eStatus::Mega) ?
                        (water ? calcVehicleAcceleration() : 3.0f * m_speedModifier) :
                        status.onBit(eStatus::HalfPipeRamp) ? 5.0f : calcVehicleAcceleration();
            } else {
                if (status.offBit(eStatus::Brake) ||
                        status.onBit(eStatus::DisableBackwardsAccel, eStatus::SoftWallPush)) {
                    m_speed *= m_speed > 0.0f ? 0.98f : 0.95f;
                } else if (m_drivingDirection == DrivingDirection::Braking) {
                    m_acceleration = -1.5f;
                } else if (m_drivingDirection == DrivingDirection::WaitingForBackwards) {
                    if (++m_backwardsAllowCounter > 15) {
                        m_drivingDirection = DrivingDirection::Backwards;
                    }
                } else if (m_drivingDirection == DrivingDirection::Backwards) {
                    m_acceleration = -2.0f;
                }
            }

            if (status.offBit(eStatus::Boost, eStatus::DriftManual, eStatus::AutoDrift)) {
                const auto &stats = param()->stats();

                f32 x = 1.0f - EGG::Mathf::abs(m_weightedTurn) * m_speedRatioCapped;
                const f32 turnSpeed = m_speed * (stats.turningSpeed + (1.0f - stats.turningSpeed) * x);
                // Limit steering drag on Auto only. A hit or a slow surface
                // can still reduce speed through the normal physics path.
                m_speed = m_cpuTurnSpeedFloor > 0.f && m_speed > 0.f
                        ? std::max(turnSpeed,std::min(m_speed,m_cpuTurnSpeedFloor)) : turnSpeed;
            }
        } else {
            m_acceleration = water ? calcVehicleAcceleration() : 7.0f;
        }
    } else {
        m_acceleration = water ? calcVehicleAcceleration() : m_boost.acceleration();
    }
}

/// @stage 2
/// @addr{0x8057B028}
void KartMove::calcDeceleration() {
    f32 vel = 0.0f;
    f32 initialVel = 1.0f - m_smoothedUp.y;
    if (EGG::Mathf::abs(m_speed) < 30.0f && m_smoothedUp.y > 0.0f && initialVel > 0.0f) {
        initialVel = std::min(initialVel * 2.0f, 2.0f);
        vel += initialVel;
        vel *= std::min(0.5f, std::max(-0.5f, -bodyFront().y));
    }
    m_speed += vel;
}

/// @stage 2
/// @brief Every frame, computes acceleration based off the character/vehicle stats.
/// @addr{0x8057B868}
f32 KartMove::calcVehicleAcceleration() const {
    f32 ratio = m_speed / m_softSpeedLimit;
    if (ratio < 0.0f) {
        return 1.0f;
    }

    std::span<const f32> as;
    std::span<const f32> ts;
    if (state()->isDrifting()) {
        as = param()->stats().accelerationDriftA;
        ts = param()->stats().accelerationDriftT;
    } else {
        as = param()->stats().accelerationStandardA;
        ts = param()->stats().accelerationStandardT;
    }

    size_t i = 0;
    f32 acceleration = 0.0f;
    f32 t_curr = 0.0f;
    for (; i < ts.size(); ++i) {
        if (ratio < ts[i]) {
            acceleration = as[i] + ((as[i + 1] - as[i]) / (ts[i] - t_curr)) * (ratio - t_curr);
            break;
        }

        t_curr = ts[i];
    }

    const f32 result = i < ts.size() ? acceleration : as.back();
    return state()->isDrifting() ? result : result * m_speedModifier;
}

/// @stage 2
/// @brief Every frame, applies acceleration to the kart's internal velocity.
/// @addr{0x8057B9BC}
void KartMove::calcAcceleration() {
    constexpr f32 ROTATION_SCALAR_NORMAL = 0.5f;
    constexpr f32 ROTATION_SCALAR_MIDAIR = 0.2f;
    constexpr f32 ROTATION_SCALAR_BOOST_RAMP = 4.0f;
    constexpr f32 OOB_SLOWDOWN_RATE = 0.95f;
    constexpr f32 TERMINAL_VELOCITY = 90.0f;

    m_lastSpeed = m_speed;
    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::InAction)) {
        dynamics()->setKillExtVelY(status.onBit(eStatus::RespawnKillY));
    }

    // Retail RMCU .text 0x6930c..0x69344: Bullet sets speed and soft
    // limit directly to 145 * engine-class rate * controller rate (1 here).
    if (m_bulletActive) {
        m_speed = m_hardSpeedLimit * m_engineClassRate;
        m_softSpeedLimit = m_speed;
    } else if (status.onBit(eStatus::Burnout)) {
        m_speed = 0.0f;
    } else {
        if (m_acceleration < 0.0f) {
            if (m_speed < -20.0f) {
                m_acceleration = 0.0f;
            } else {
                if (m_speed + m_acceleration <= -20.0f) {
                    m_acceleration = -20.0f - m_speed;
                }
            }
        }

        m_speed += m_acceleration;
    }

    if (status.onBit(eStatus::BeforeRespawn)) {
        m_speed *= OOB_SLOWDOWN_RATE;
    } else {
        if (status.onBit(eStatus::ChargingSSMT)) {
            m_speed *= 0.8f;
        } else {
            if (m_drivingDirection == DrivingDirection::Braking && m_speed < 0.0f) {
                m_speed = 0.0f;
                m_drivingDirection = DrivingDirection::WaitingForBackwards;
                m_backwardsAllowCounter = 0;
            }
        }
    }

    // Retail uses the AISpeedRace speed (+0x1c) for CPUs touching the ground.
    f32 speedLimit = status.onBit(eStatus::JumpPad) ? m_jumpPadMaxSpeed :
            (m_cpu && status.onBit(eStatus::TouchingGround)) ? m_cpuSpeed :
                                                               m_baseSpeed;
    const f32 boostMultiplier = m_boost.multiplier();
    f32 boostSpdLimit = m_boost.speedLimit();
    // Retail RMCU 0x6949c..0x69528: these are floors, so a real
    // Mushroom/panel boost retains its own higher limit and acceleration.
    if (status.onBit(eStatus::ThunderCloud, eStatus::Mega)) {
        boostSpdLimit = std::max(boostSpdLimit, 95.0f);
    }
    if (status.onBit(eStatus::Star)) {
        boostSpdLimit = std::max(boostSpdLimit, 105.0f);
    }
    // Retail state bit 65 (slipstream boost) floors the boost limit at 115.
    if (m_slipstreamBoost) {
        boostSpdLimit = std::max(boostSpdLimit, 115.0f);
    }
    m_jumpPadBoostMultiplier = boostMultiplier;

    f32 scaleMultiplier = m_shockSpeedMultiplier;
    if (status.onBit(eStatus::Crushed)) {
        scaleMultiplier *= 0.7f;
    }

    f32 wheelieBonus = boostMultiplier + getWheelieSoftSpeedLimitBonus();
    speedLimit *= status.onBit(eStatus::JumpPadFixedSpeed) ?
            1.0f :
            scaleMultiplier * (wheelieBonus * m_kclSpeedFactor);

    bool ignoreScale = status.onBit(eStatus::RampBoost, eStatus::ZipperInvisibleWall,
            eStatus::OverZipper, eStatus::HalfPipeRamp);
    f32 boostSpeed = ignoreScale ? 1.0f : scaleMultiplier;
    // Retail 805755d8..805755e4: only the boost floor gets the class
    // multiplier here. The normal stat base was already scaled at init.
    boostSpeed *= (boostSpdLimit * (m_engineClassRate * m_speedModifier * m_kclSpeedFactor));

    if (status.offBit(eStatus::JumpPad) && boostSpeed > 0.0f && boostSpeed > speedLimit) {
        speedLimit = boostSpeed;
    }

    m_jumpPadSoftSpeedLimit = boostSpeed;

    if (status.onBit(eStatus::RampBoost)) {
        speedLimit = std::max(speedLimit, 100.0f);
    }

    // Bypass kart/offroad/boost scaling as the original Bullet branch does;
    // retain the common wall response, hard cap and internal velocity path.
    if (m_bulletActive) {
        speedLimit = m_hardSpeedLimit * m_engineClassRate;
    }

    if (platformJumpFlight()) {
        speedLimit = std::max(speedLimit, m_speed);
        m_softSpeedLimit = std::max(m_softSpeedLimit, m_speed);
    }
    m_lastDir = (m_speed > 0.0f) ? 1.0f * m_dir : -1.0f * m_dir;

    f32 local_c8 = 1.0f;
    speedLimit *= calcWallCollisionSpeedFactor(local_c8);

    if (m_softSpeedLimit <= speedLimit) {
        m_softSpeedLimit = speedLimit;
    } else if (status.offBit(eStatus::WallCollision, eStatus::Wall3Collision)) {
        m_softSpeedLimit = std::max(m_softSpeedLimit - 3.0f, speedLimit);
    } else {
        m_softSpeedLimit = speedLimit;
    }

    m_softSpeedLimit = std::min(m_hardSpeedLimit, m_softSpeedLimit);

    m_speed = std::min(m_softSpeedLimit, std::max(-m_softSpeedLimit, m_speed));

    if (status.onBit(eStatus::JumpPad)) {
        m_speed = std::max(m_speed, m_jumpPadMinSpeed);
    }

    calcWallCollisionStart(local_c8);

    m_speedRatio = EGG::Mathf::abs(m_speed / m_baseSpeed);
    m_speedRatioCapped = std::min(1.0f, m_speedRatio);

    EGG::Vector3f crossVec = m_smoothedUp.cross(m_dir);
    if (m_speed < 0.0f) {
        crossVec = -crossVec;
    }

    f32 rotationScalar = ROTATION_SCALAR_NORMAL;
    if (collide()->surfaceFlags().onBit(KartCollide::eSurfaceFlags::BoostRamp)) {
        rotationScalar = ROTATION_SCALAR_BOOST_RAMP;
    } else if (status.offBit(eStatus::TouchingGround)) {
        rotationScalar = ROTATION_SCALAR_MIDAIR;
    }

    if (!m_wallRide && !platformJumpFlight()) {
        EGG::Matrix34f local_90;
        local_90.setAxisRotation(DEG2RAD * rotationScalar, crossVec);
        m_vel1Dir = local_90.multVector33(m_vel1Dir);
    }

    const auto *raceMgr = System::RaceManager::Instance();
    if (!platformJumpFlight() &&
            status.offBit(eStatus::InAction, eStatus::DisableBackwardsAccel, eStatus::Accelerate) &&
            status.onBit(eStatus::TouchingGround) &&
            raceMgr->isStageReached(System::RaceManager::Stage::Race)) {
        calcDeceleration();
    }

    m_processedSpeed = m_speed;
    EGG::Vector3f nextSpeed = m_chargePole.approach > 0.f && !m_chargeBounce.pending ?
            chargePoleVelocity() : m_speed * m_vel1Dir;

    f32 maxSpeedY = status.onBit(eStatus::OverZipper) ? KartHalfPipe::TerminalVelocity() :
                                                        TERMINAL_VELOCITY;
    nextSpeed.y = std::min(nextSpeed.y, maxSpeedY);

    if (status.onBit(eStatus::InATrick) && m_jump->type() == TrickType::WorldRoll &&
            status.offBit(eStatus::TouchingGround) && !m_wallRide) {
        dynamics()->setStepGlide(m_jump->glideLayers());
        if (m_jump->forwardStep()) {
            // One dive impulse per fresh press, without a second turbo.
            auto v = dynamics()->extVel();
            v.y -= std::clamp(v.y + 110.f, 0.f, 8.f);
            dynamics()->setExtVel(v);
            auto forward = m_vel1Dir;
            forward.y = 0.f;
            if (forward.normalise() > .1f) nextSpeed += forward * 18.f;
        }
    }
    dynamics()->setIntVel(dynamics()->intVel() + nextSpeed);

    if (status.onBit(eStatus::TouchingGround) &&
            status.offBit(eStatus::DriftManual, eStatus::Hop)) {
        if (status.onBit(eStatus::Brake)) {
            if (m_drivingDirection == DrivingDirection::Forwards) {
                m_drivingDirection = m_processedSpeed > 5.0f ? DrivingDirection::Braking :
                                                               DrivingDirection::Backwards;
            }
        } else {
            if (m_processedSpeed >= 0.0f) {
                m_drivingDirection = DrivingDirection::Forwards;
            }
        }
    } else {
        m_drivingDirection = DrivingDirection::Forwards;
    }
}

/// @addr{0x8057B108}
/// @stage 2
/// @brief Every frame, computes a speed scalar if we are colliding with a wall.
f32 KartMove::calcWallCollisionSpeedFactor(f32 &f1) {
    auto &status = KartObjectProxy::status();

    if (chargeBounceReplacesWallImpact()) return 1.0f;

    if (status.offBit(eStatus::WallCollision, eStatus::Wall3Collision)) {
        return 1.0f;
    }

    onWallCollision();

    if (status.onBit(eStatus::ZipperInvisibleWall, eStatus::OverZipper)) {
        return 1.0f;
    }

    EGG::Vector3f wallNrm = collisionData().wallNrm;
    if (wallNrm.y > 0.0f) {
        wallNrm.y = 0.0f;
        wallNrm.normalise();
    }

    f32 dot = m_lastDir.dot(wallNrm);

    // USA80574980..9a0: the AI escape flag is tested after the wall hook
    // and normal preparation, before modifying the response scalar.
    if (m_flags.onBit(eFlags::CpuRecovery)) {
        return 1.0f;
    }

    if (dot < 0.0f) {
        f1 = std::max(0.0f, dot + 1.0f);

        return std::min(1.0f, f1 * (status.onBit(eStatus::WallCollision) ? 0.4f : 0.7f));
    }

    return 1.0f;
}

/// @addr{0x8057B2A0}
/// @stage 2
/// @brief If we started to collide with a wall this frame, applies rotation.
void KartMove::calcWallCollisionStart(f32 param_2) {
    m_flags.resetBit(eFlags::WallBounce);

    auto &status = KartObjectProxy::status();

    if (chargeBounceReplacesWallImpact()) return;

    if (status.offBit(eStatus::WallCollisionStart)) {
        return;
    }

    m_outsideDriftAngle = 0.0f;
    if (status.offBit(eStatus::InAction)) {
        m_dir = bodyFront();
        m_vel1Dir = m_dir;
        m_landingDir = m_dir;
        m_smoothedForward = m_dir;
    }

    if (status.offBit(eStatus::ZipperInvisibleWall, eStatus::OverZipper) && param_2 < 0.9f) {
        f32 speedDiff = m_lastSpeed - m_speed;
        const CollisionData &colData = collisionData();

        if (speedDiff > 30.0f) {
            m_flags.setBit(eFlags::WallBounce);
            EGG::Vector3f newPos = colData.relPos + pos();
            f32 dot = -bodyUp().dot(colData.relPos) * 0.5f;
            EGG::Vector3f scaledUp = dot * bodyUp();
            newPos -= scaledUp;

            speedDiff = std::min(60.0f, speedDiff);
            EGG::Vector3f scaledWallNrm = speedDiff * colData.wallNrm;

            auto [proj, rej] = scaledWallNrm.projAndRej(m_vel1Dir);
            proj *= 0.3f;
            rej *= 0.9f;

            if (status.onBit(eStatus::Boost)) {
                proj = EGG::Vector3f::zero;
                rej = EGG::Vector3f::zero;
            }

            if (bodyFront().dot(colData.wallNrm) > 0.0f) {
                proj = EGG::Vector3f::zero;
            }
            rej *= 0.9f;

            EGG::Vector3f projRejSum = proj + rej;
            f32 bumpDeviation = 0.0f;
            if (m_flags.offBit(eFlags::DriftReset) && status.onBit(eStatus::TouchingGround)) {
                bumpDeviation = param()->stats().bumpDeviationLevel;
            }

            dynamics()->applyWrenchScaled(newPos, projRejSum, bumpDeviation);
        } else if (wallKclType() == COL_TYPE_SPECIAL_WALL && wallKclVariant() == 2) {
            dynamics()->addForce(colData.wallNrm * 15.0f);
            collide()->startFloorMomentRate();
        }

        if (wallKclType() == COL_TYPE_SPECIAL_WALL && wallKclVariant() == 0) {
            dynamics()->addForce(colData.wallNrm * 15.0f);
            collide()->startFloorMomentRate();
            cueSound(SoundCue::BushWall);
        }
    }
}

/// @stage 1+
/// @brief STAGE Computes the x-component of angular velocity based on the kart's speed.
/// @addr{0x8057D1D4}
void KartMove::calcStandstillBoostRot() {
    f32 next = 0.0f;
    f32 scalar = 1.0f;

    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::TouchingGround)) {
        if (System::RaceManager::Instance()->stage() == System::RaceManager::Stage::Countdown) {
            next = 0.015f * -state()->startBoostCharge();
        } else if (status.offBit(eStatus::ChargingSSMT)) {
            if (status.offBit(eStatus::JumpPad, eStatus::RampBoost,
                        eStatus::SoftWallUnlockRotation)) {
                f32 speedDiff = m_lastSpeed - m_speed;
                scalar = std::min(3.0f, std::max(speedDiff, -3.0f));

                if (status.onBit(eStatus::MushroomBoost)) {
                    next = (scalar * 0.15f) * 0.25f;
                    if (status.onBit(eStatus::Wheelie)) {
                        next *= 0.5f;
                    }
                } else {
                    next = (scalar * 0.15f) * 0.08f;
                }
                scalar = m_driftingParams->boostRotFactor;
            }
        } else {
            constexpr s16 MAX_SSMT_CHARGE = 75;
            next = 0.015f * (-static_cast<f32>(m_ssmtCharge) / static_cast<f32>(MAX_SSMT_CHARGE));
        }
    }

    if (m_flags.onBit(eFlags::WallBounce)) {
        m_standStillBoostRot = isBike() ? next * 3.0f : next * 10.0f;
    } else {
        m_standStillBoostRot += scalar * (next * m_invScale - m_standStillBoostRot);
    }
}

/// @stage 2
/// @brief Responds to player input to handle up/down kart tilt mid-air.
/// @addr{0x805869DC}
void KartMove::calcDive() {
    constexpr f32 DIVE_LIMIT = 0.8f;

    m_divingRot *= 0.96f;

    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::TouchingGround, eStatus::CannonStart, eStatus::InCannon,
                eStatus::InAction, eStatus::OverZipper)) {
        return;
    }

    f32 stickY = state()->stickY();

    if (status.onBit(eStatus::InATrick) && m_jump->type() == TrickType::BikeSideStuntTrick) {
        stickY = std::min(1.0f, stickY + 0.4f);
    }

    u32 airtime = state()->airtime();

    if (airtime > 50) {
        if (EGG::Mathf::abs(stickY) < 0.1f) {
            m_divingRot += 0.05f * (-0.025f - m_divingRot);
        }
    } else {
        stickY *= (airtime / 50.0f);
    }

    m_divingRot = std::max(-DIVE_LIMIT, std::min(DIVE_LIMIT, m_divingRot + stickY * 0.005f));

    EGG::Vector3f angVel2 = dynamics()->angVel2();
    angVel2.x += m_divingRot;
    dynamics()->setAngVel2(angVel2);

    if (state()->airtime() < 50) {
        return;
    }

    EGG::Vector3f topRotated = dynamics()->mainRot().rotateVector(EGG::Vector3f::ey);
    EGG::Vector3f forwardRotated = dynamics()->mainRot().rotateVector(EGG::Vector3f::ez);
    f32 upDotTop = m_up.dot(topRotated);
    EGG::Vector3f upCrossTop = m_up.cross(topRotated);
    f32 crossNorm = upCrossTop.length();
    f32 angle = EGG::Mathf::abs(EGG::Mathf::atan2(crossNorm, upDotTop));

    f32 fVar1 = angle * RAD2DEG - 20.0f;
    if (fVar1 <= 0.0f) {
        return;
    }

    f32 mult = std::min(1.0f, fVar1 / 20.0f);
    if (forwardRotated.y > 0.0f) {
        dynamics()->setGravity((1.0f - 0.2f * mult) * dynamics()->gravity());
    } else {
        dynamics()->setGravity((0.2f * mult + 1.0f) * dynamics()->gravity());
    }
}

/// @addr{Inlined in 0x805788DC}
/// @stage 2
/// @brief Calculates whether we are starting a standstill mini-turbo.
void KartMove::calcSsmtStart() {
    auto &status = KartObjectProxy::status();

    if (EGG::Mathf::abs(m_speed) >= 10.0f || status.onBit(eStatus::Boost, eStatus::RampBoost) ||
            status.offAnyBit(eStatus::Accelerate, eStatus::Brake)) {
        status.resetBit(eStatus::ChargingSSMT);
        return;
    }

    status.setBit(eStatus::ChargingSSMT).resetBit(eStatus::HopStart, eStatus::DriftInput);
}

/// @addr{0x80579968}
void KartMove::calcHopPhysics() {
    m_hopVelY = m_hopVelY * 0.998f + m_hopGravity;
    m_hopPosY += m_hopVelY;

    if (m_hopPosY < 0.0f) {
        m_hopPosY = 0.0f;
        m_hopVelY = 0.0f;
    }
}

/// @addr{0x80579960}
void KartMove::calcRejectRoad() {
    m_reject.calcRejectRoad();
}

/// @addr{0x80583F2C}
bool KartMove::calcZipperCollision(f32 radius, f32 scale, EGG::Vector3f &pos,
        EGG::Vector3f &upLocal, const EGG::Vector3f &prevPos, Field::CollisionInfo *colInfo,
        Field::KCLTypeMask *maskOut, Field::KCLTypeMask flags) const {
    upLocal = mainRot().rotateVector(EGG::Vector3f::ey);
    pos = dynamics()->pos() + (-scale * m_scale.y) * upLocal;

    auto *colDir = Field::CollisionDirector::Instance();
    return colDir->checkSphereFullPush(radius, pos, prevPos, flags, colInfo, maskOut, 0);
}

/// @addr{0x805879A4}
f32 KartMove::calcSlerpRate(f32 scale, const EGG::Quatf &from, const EGG::Quatf &to) const {
    f32 dotNorm = std::max(-1.0f, std::min(1.0f, from.dot(to)));
    f32 acos = EGG::Mathf::acos(dotNorm);
    return acos > 0.0f ? std::min(0.1f, scale / acos) : 0.1f;
}

/// @addr{0x80586DB4}
void KartMove::applyForce(f32 force, const EGG::Vector3f &hitDir, bool stop) {
    constexpr s16 BUMP_COOLDOWN = 5;

    if (m_bumpTimer >= 1) {
        return;
    }

    dynamics()->addForce(force * hitDir.perpInPlane(m_up, true));
    collide()->startFloorMomentRate();

    m_bumpTimer = BUMP_COOLDOWN;

    if (stop) {
        m_speed = 0.0f;
    }
}

/// @addr{0x8057CF0C}
/// @brief Every frame, calculates rotation, EV, and angular velocity for the kart.
void KartMove::calcVehicleRotation(f32 turn) {
    f32 tiltMagnitude = 0.0f;
    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::InAction, eStatus::SoftWallUnlockRotation) &&
            status.onBit(eStatus::AnyWheelCollision)) {
        EGG::Vector3f front = componentZAxis();
        front = front.perpInPlane(m_up, true);
        EGG::Vector3f frontSpeed = velocity().rej(front).perpInPlane(m_up, false);
        f32 magnitude = tiltMagnitude;

        if (frontSpeed.squaredLength() > std::numeric_limits<f32>::epsilon()) {
            magnitude = frontSpeed.length();

            if (front.z * frontSpeed.x - front.x * frontSpeed.z > 0.0f) {
                magnitude = -magnitude;
            }

            tiltMagnitude = -1.0f;
            if (-1.0f <= magnitude) {
                tiltMagnitude = std::min(1.0f, magnitude);
            }
        }
    } else if (status.offBit(eStatus::Hop) || m_hopPosY <= 0.0f) {
        EGG::Vector3f angVel0 = dynamics()->angVel0();
        angVel0.z *= 0.98f;
        dynamics()->setAngVel0(angVel0);
    }

    f32 lean =
            m_invScale * (tiltMagnitude * param()->stats().tilt * EGG::Mathf::abs(m_weightedTurn));

    calcStandstillBoostRot();

    EGG::Vector3f angVel0 = dynamics()->angVel0();
    angVel0.x += m_standStillBoostRot;
    angVel0.z += lean;
    dynamics()->setAngVel0(angVel0);

    EGG::Vector3f angVel2 = dynamics()->angVel2();
    angVel2.y += turn;
    dynamics()->setAngVel2(angVel2);

    calcDive();
}

/// @stage 2
/// @brief Every frame during a drift, calculates MT/SMT charge based on player input.
/// @addr{0x8057EE50}
void KartMove::calcMtCharge() {
    // TODO: Some of these are shared between the base and derived class implementations.
    constexpr u16 MAX_MT_CHARGE = 270;
    constexpr u16 MAX_SMT_CHARGE = 300;
    constexpr u16 BASE_MT_CHARGE = 2;
    constexpr u16 BASE_SMT_CHARGE = 2;
    constexpr f32 BONUS_CHARGE_STICK_THRESHOLD = 0.4f;
    constexpr u16 EXTRA_MT_CHARGE = 3;

    const bool purple = mkw::racePlatformFeature(mkw::PlatformFeature::PurpleDrift);
    const bool snaking = mkw::racePlatformFeature(mkw::PlatformFeature::Snaking);
    if (m_driftState == DriftState::ChargedUmt) return;
    if (m_driftState == DriftState::ChargedSmt && (!purple || !snaking)) {
        if (purple && ++m_smtCharge >= 360) m_driftState = DriftState::ChargedUmt;
        return;
    }

    f32 stickX = state()->stickX();
    if (snaking) {
        const float into = -stickX * m_hopStickX;
        if (into < -.42f) m_snakingOpposite = true;
        if (into <= .42f || !m_snakingOpposite) return;
        m_snakingOpposite = false;
        if (m_driftState == DriftState::ChargingMt) {
            m_mtCharge = MAX_MT_CHARGE;
            m_driftState = DriftState::ChargingSmt;
        } else if (m_driftState == DriftState::ChargingSmt) {
            m_smtCharge = MAX_SMT_CHARGE;
            m_driftState = DriftState::ChargedSmt;
        } else if (m_driftState == DriftState::ChargedSmt) {
            // Orange takes two outward-to-inward pairs. Count two more
            // complete pairs in this drift for purple using the SMT counter.
            constexpr u16 additionalPurplePairs = 2;
            if (++m_smtCharge >= MAX_SMT_CHARGE + additionalPurplePairs) {
                m_driftState = DriftState::ChargedUmt;
            }
        }
        return;
    }

    if (m_driftState == DriftState::ChargingMt) {
        m_mtCharge += BASE_MT_CHARGE;

        if (-BONUS_CHARGE_STICK_THRESHOLD <= stickX) {
            if (BONUS_CHARGE_STICK_THRESHOLD < stickX && m_hopStickX == -1) {
                m_mtCharge += EXTRA_MT_CHARGE;
            }
        } else if (m_hopStickX != -1) {
            m_mtCharge += EXTRA_MT_CHARGE;
        }

        if (m_mtCharge > MAX_MT_CHARGE) {
            m_mtCharge = MAX_MT_CHARGE;
            m_driftState = DriftState::ChargingSmt;
        }
    }

    if (m_driftState != DriftState::ChargingSmt) {
        return;
    }

    m_smtCharge += BASE_SMT_CHARGE;

    if (-BONUS_CHARGE_STICK_THRESHOLD <= stickX) {
        if (BONUS_CHARGE_STICK_THRESHOLD < stickX && m_hopStickX == -1) {
            m_smtCharge += EXTRA_MT_CHARGE;
        }
    } else if (m_hopStickX != -1) {
        m_smtCharge += EXTRA_MT_CHARGE;
    }

    if (m_smtCharge > MAX_SMT_CHARGE) {
        m_smtCharge = MAX_SMT_CHARGE;
        m_driftState = DriftState::ChargedSmt;
    }
}

/// @addr{0x80583658}
void KartMove::initOob() {
    m_platformCharge = {};
    m_landingChargeBoost = KartBoost::Type::Max;
    m_landingChargeQueued = false;
    m_featherFlightFrames = 0;
    m_worldAirTicks = 0;
    m_worldLanded = false;
    clearChargeJumpFlight();
    m_featherLanded = false;
    m_wallSearch = m_wallRide = m_wallContactGrace = m_wallHopFrames = m_wallLandingFrames = m_wallDepartureFrames =
            m_antiGravityFrames = 0;
    m_halfPipeHoverFrames = 0;
    m_cannonHover = m_hoverCannonLanding = false;
    clearBoost();
    clearJumpPad();
    clearRampBoost();
    clearZipperBoost();
    clearSsmt();
    clearOffroadInvincibility();
}

bool KartMove::spinBoostSpinning() const {
    return m_chargeBounce.spinTicks || spinBoostTarget() != ~0u;
}

float KartMove::spinBoostTurns() const {
    if (m_chargeBounce.spinTicks) {
        // Each rebound contributes one full turn, even if the previous turn is still playing.
        const unsigned elapsed = mkw::ChargeBounceSpinTicks - 1 -
                (m_chargeBounce.spinTicks - 1) % mkw::ChargeBounceSpinTicks;
        return mkw::chargeBounceSpinTurns(elapsed);
    }
    return spinBoostTarget() != ~0u ?
            mkw::hoverSpinTurns(mkw::HoverSpinCooldown - m_spinBoostCooldown) : 0.f;
}

unsigned KartMove::spinBoostTarget() const {
    return m_spinBoostCooldown > mkw::HoverSpinCooldown - mkw::HoverSpinTicks ?
            m_spinBoostTarget : ~0u;
}

void KartMove::activateSpinBoost(unsigned opponent) {
    if (antiGravity()) startSpinBoost(opponent, mkw::hoverSpinBoostDuration(param()->stats().miniTurbo));
}

bool KartMove::queueChargeJumpBounce(const Field::ObjectBase *object, EGG::Vector3f normal) {
    if (!canProbeChargePole() || !object || m_chargeBounce.last == object) return false;
    normal.y = 0.f;
    if (normal.normalise() <= .001f) return false;
    m_chargeBounce.pending = object;
    m_chargeBounce.normal = normal;
    return true;
}

void KartMove::updateChargePoleClearance() {
    if (m_chargePole.approach > 0.f && !m_chargeBounce.pending) {
        const auto position = dynamics()->pos();
        const auto relative = position - m_chargePole.center;
        m_chargePole.rose |= position.y > m_chargePole.startY + 16.f;
        if (relative.dot(m_chargePole.forward) >= m_chargePole.departure && m_chargePole.rose) {
            m_chargePole = {};
        }
    }
}

bool KartMove::worldAirInput() const {
    // A normal 10-unit drift hop lasts about 15 ticks. Brief road gaps
    // and the setup hop must not turn repeated R taps into landing turbos.
    const bool launch=platformJumpFlight() || status().onBit(eStatus::JumpPad,eStatus::RampBoost,
            eStatus::Trickable,eStatus::InATrick) || state()->boostRampType()>=0;
    return !m_wallRide && state()->airtime() && (launch || state()->airtime()>=18) &&
            status().offBit(eStatus::TouchingGround, eStatus::OverZipper, eStatus::HalfpipeMidair,
                    eStatus::BeforeRespawn, eStatus::TriggerRespawn, eStatus::InRespawn,
                    eStatus::InCannon, eStatus::CannonStart, eStatus::BattleHidden,
                    eStatus::InAction, eStatus::Bullet) &&
            mkw::racePlatformFeature(mkw::PlatformFeature::ChargeJump) &&
            System::RaceManager::Instance()->stage() == System::RaceManager::Stage::Race;
}

void KartMove::redirectAir(float side) {
    if (!side) return;
    auto heading = platformJumpFlight() ? m_hopDir : m_vel1Dir;
    auto right = heading.cross(EGG::Vector3f::ey);
    if (!right.normalise()) return;
    heading += right * (.32f * side);
    heading.normalise();
    if (platformJumpFlight()) {
        m_chargeFlightForward = m_hopDir = heading;
    } else {
        auto velocity = dynamics()->extVel();
        const float lateral = velocity.dot(right);
        velocity += right * (std::clamp(lateral + 18.f * side, -32.f, 32.f) - lateral);
        dynamics()->setExtVel(velocity);
    }
}

bool KartMove::canGrindFromTrick() const {
    return !m_wallRide && !m_chargePole.approach && m_speed > 5.f &&
            status().onBit(eStatus::InATrick) &&
            (!platformJumpFlight() || m_jump->type() == TrickType::WorldRoll) &&
            status().offBit(eStatus::TouchingGround, eStatus::OverZipper, eStatus::HalfpipeMidair,
                    eStatus::BeforeRespawn, eStatus::TriggerRespawn, eStatus::InRespawn,
                    eStatus::InCannon, eStatus::CannonStart, eStatus::BattleHidden,
                    eStatus::InAction, eStatus::Bullet);
}

EGG::Vector3f KartMove::chargePoleHeading() const {
    // Both a wall dismount and an air roll can move sideways while the
    // chassis still faces along the wall. Use the incoming motion for contact.
    if (m_wallHopFrames || (status().onBit(eStatus::InATrick) && m_jump->type() == TrickType::WorldRoll)) {
        auto motion = (platformJumpFlight() ? m_hopDir : m_vel1Dir) * m_speed + dynamics()->extVel();
        motion.y = 0.f;
        if (motion.normalise() > .1f) return motion;
    }
    if (platformJumpFlight()) return m_hopDir;
    // A native ramp trick pitches the travel vector upward. Probe the wall
    // and the pole's cross section along its ground-plane heading.
    EGG::Vector3f heading{m_vel1Dir.x, 0.f, m_vel1Dir.z};
    heading.normalise();
    return heading;
}

bool KartMove::canProbeChargePole() const {
    return (platformJumpFlight() || canGrindFromTrick()) &&
            mkw::racePlatformFeature(mkw::PlatformFeature::ChargeJump) &&
            System::RaceManager::Instance()->stage() == System::RaceManager::Stage::Race &&
            !m_chargeBounce.pending && !m_chargeBounce.separationTicks &&
            m_chargePole.approach == 0.f && !m_wallRide &&
            status().offBit(eStatus::TouchingGround, eStatus::BeforeRespawn, eStatus::TriggerRespawn,
                    eStatus::InRespawn, eStatus::InCannon, eStatus::CannonStart, eStatus::BattleHidden,
                    eStatus::InAction, eStatus::Bullet);
}

namespace {
constexpr Field::KCLTypeMask ChargeWallMask =
        KCL_TYPE_BIT(COL_TYPE_WALL) | KCL_TYPE_BIT(COL_TYPE_WALL_2) |
        KCL_TYPE_BIT(COL_TYPE_PLAYER_WALL);

// Acorn Heights KCL 0x806c/0x80ec: paired shafts and caps are separate
// shells. Adjacent posts share edges and cannot pass the generic loop test.
// Bounds come from the authored wall components, never the surrounding fences.
bool AcornPole(const EGG::Vector3f &position, const EGG::Vector3f &forward,
        float kartRadius, float speed, EGG::Vector3f &center, float &radius,
        const EGG::Vector3f *contact) {
    struct Column { float x, z, bottom, top, extent; };
    static constexpr Column columns[] = {
        {10300, 30400, 18170, 21170, 354},
        {30000, 57900, 9170, 12170, 354},
        {15200, 48600, 18870, 19871, 581.4f},
        {44100, 62500, 9170, 9671, 252.5f},
        {44100, 62500, 7670, 9046, 108.6f},
        {46600, 61300, 8770, 9271, 287.1f},
        {46600, 61300, 7269, 8645, 123.5f},
        {48800, 59500, 8470, 8971, 291.5f},
        {48800, 59500, 6969, 8345, 125.7f},
        {50500, 57000, 7970, 8471, 281.6f},
        {50500, 57000, 6469, 7845, 121.4f},
        {58300, 36500, 4470, 4971, 287.1f},
        {58300, 36500, 2969, 4345, 123.5f},
        {60700, 40600, 4370, 4871, 290.4f},
        {60700, 40600, 2869, 4245, 125.0f},
        {53700, 40600, 5070, 5571, 290.4f},
        {53700, 40600, 3569, 4945, 125.0f},
        {41200, 58600, 11870, 12871, 548.4f},
        {43200, 61600, 10870, 11871, 548.4f},
        {27200, 60600, 13870, 14871, 574.8f},
        {26200, 46600, 16870, 17871, 581.4f},
        {23200, 41600, 17870, 18871, 581.4f},
        {12000, 45000, 17370, 17871, 264.6f},
        {12000, 45000, 15869, 17245, 113.6f},
        {30900, 55900, 12470, 12971, 273.9f},
        {30900, 55900, 10969, 12345, 117.9f},
        {14100, 48200, 16170, 16671, 290.4f},
        {14100, 48200, 14669, 16045, 125.0f},
        {62200, 33000, 4470, 4971, 291.5f},
        {62200, 33000, 2969, 4345, 125.7f},
        {54900, 17900, 3970, 4471, 291.5f},
        {54900, 17900, 2470, 3846, 125.7f},
        {59700, 29300, 4470, 4971, 264.6f},
        {59700, 29300, 2969, 4345, 113.6f},
        {55800, 33100, 4470, 4971, 273.9f},
        {55800, 33100, 2969, 4345, 117.9f},
        {58000, 24200, 4470, 4971, 264.6f},
        {58000, 24200, 2969, 4345, 113.6f},
    };
    const auto right = forward.cross(EGG::Vector3f::ey);
    const float y = contact ? contact->y : position.y + 55.f;
    float best = 1.e9f;
    for (const auto &c : columns) {
        if (y < c.bottom || y > c.top) continue;
        const EGG::Vector3f point{c.x, y, c.z};
        if (contact) {
            if ((point-*contact).squaredLength() <= (c.extent+22.f)*(c.extent+22.f)) return true;
            continue;
        }
        const auto delta = point-position;
        const float ahead = delta.dot(forward);
        const float reach = c.extent + kartRadius + 16.f;
        if (ahead >= best || ahead < 1.65f*reach || ahead > 1.9f*reach+speed ||
                std::abs(delta.dot(right)) >= reach) continue;
        center = point;
        radius = reach;
        best = ahead;
    }
    return best < 1.e9f;
}

struct ChargeWallSection {
    EGG::Vector3f a, b, normal;
    float lowY, highY;
};

constexpr float ChargePoleMaxRadius = mkw::ChargePoleMaxClearanceRadius;
constexpr float ChargePoleMaxLook = ChargePoleMaxRadius * 1.9f + 160.f;
constexpr float ChargePoleEdgeJoin = 2.f;

// Static track columns use the same WALL flags as fences. Recover a small
// closed cross-section from the actual authored wall triangles. Looking at
// the material alone cannot distinguish them from a connected open barrier.
bool FindCourseChargePole(const Field::KColData &data, const EGG::Vector3f &position,
        const EGG::Vector3f &forward, float kartRadius, float speed,
        EGG::Vector3f &center, float &radius, const EGG::Vector3f *contact = nullptr,
        const Field::ObjColMgr *mesh = nullptr) {
    const auto right = forward.cross(EGG::Vector3f::ey);
    if (!mesh && mkw::ActiveAcornHeights &&
            AcornPole(position,forward,kartRadius,speed,center,radius,contact)) return true;
    const float sectionY = contact ? contact->y : position.y + 55.f;
    const auto start = contact ? *contact : position;
    const auto end = contact ? start : start + forward * ChargePoleMaxLook;
    const float padding = contact ? mkw::ChargePoleMaxSide + 24.f : ChargePoleMaxRadius + 160.f;
    EGG::BoundBox3f bounds;
    bounds.min = EGG::Vector3f::inf;
    bounds.max = -EGG::Vector3f::inf;
    // Transform the corners of the world-space query into the object KCL's
    // coordinates. The section itself is always cut in world space.
    for (float x : {std::min(start.x,end.x)-padding, std::max(start.x,end.x)+padding})
        for (float z : {std::min(start.z,end.z)-padding, std::max(start.z,end.z)+padding})
            for (float y : {sectionY-1.f, sectionY+1.f}) {
                const EGG::Vector3f corner{x,y,z};
                const auto point = mesh ? mesh->meshPoint(corner) : corner;
                bounds.min = bounds.min.minimize(point);
                bounds.max = bounds.max.maximize(point);
            }
    std::array<u16,512> prismIds{};
    const size_t prismCount = data.collectPrisms(bounds, ChargeWallMask, prismIds);
    if (prismCount == prismIds.size()) return false;
    std::array<ChargeWallSection,128> sections{};
    unsigned count = 0;
    const auto normals = data.nrms();
    for (size_t i = 0; i < prismCount; ++i) {
        const auto &p = data.prisms()[prismIds[i]];
        const auto n = normals[p.fnrm_i];
        const auto normal = mesh ? mesh->worldNormal(n) : n;
        if (std::abs(normal.y) > .35f) continue;
        const auto a = data.vertices()[p.pos_i];
        const auto b = Field::KColData::GetVertex(p.height, a, n, normals[p.enrm3_i], normals[p.enrm1_i]);
        const auto c = Field::KColData::GetVertex(p.height, a, n, normals[p.enrm3_i], normals[p.enrm2_i]);
        const std::array vertices = mesh ? std::array{mesh->worldPoint(a),mesh->worldPoint(b),mesh->worldPoint(c)} :
                std::array{a,b,c};
        std::array<EGG::Vector3f,2> ends{};
        unsigned nEnds = 0;
        for (unsigned e = 0; e < 3; ++e) {
            const auto &v0 = vertices[e];
            const auto &v1 = vertices[(e + 1) % 3];
            if ((v0.y <= sectionY) == (v1.y <= sectionY)) continue;
            ends[nEnds++] = v0 + (v1-v0) * ((sectionY-v0.y) / (v1.y-v0.y));
        }
        if (nEnds != 2 || (ends[1]-ends[0]).squaredLength() < .0001f) continue;
        const auto mid = (ends[1]+ends[0]) * .5f - start;
        if (contact ? (mid.squaredLength() > padding * padding) :
                (mid.dot(forward) < -280.f || mid.dot(forward) > ChargePoleMaxLook + 240.f ||
                        std::abs(mid.dot(right)) > padding)) continue;
        if (count == sections.size()) return false;
        sections[count++] = {ends[0], ends[1], normal, std::min({vertices[0].y,vertices[1].y,vertices[2].y}),
                std::max({vertices[0].y,vertices[1].y,vertices[2].y})};
    }

    const auto close = [](const EGG::Vector3f &a, const EGG::Vector3f &b) {
        return (a-b).squaredLength() <= ChargePoleEdgeJoin * ChargePoleEdgeJoin;
    };
    std::array<bool, sections.size()> processed{};
    float bestDepth = ChargePoleMaxLook;
    for (unsigned i = 0; i < count; ++i) {
        if (processed[i]) continue;
        processed[i] = true;
        const auto start = sections[i].a;
        auto cursor = sections[i].b;
        auto low = start.minimize(cursor), high = start.maximize(cursor);
        std::array<unsigned, 48> perimeter{};
        perimeter[0] = i;
        unsigned steps = 1;
        float lowY = sections[i].lowY, highY = sections[i].highY;
        bool closed = false;
        while (steps <= perimeter.size()) {
            if (close(start,cursor)) { closed = steps >= 3; break; }
            unsigned next = count;
            bool reverse = false;
            for (unsigned j = 0; j < count; ++j) {
                if (processed[j]) continue;
                const bool atA = close(sections[j].a,cursor);
                const bool atB = close(sections[j].b,cursor);
                if (!atA && !atB) continue;
                // A branch belongs to complex wall geometry.
                if (next != count) { next = count; break; }
                next = j;
                reverse = atB;
            }
            if (next == count || steps == perimeter.size()) break;
            processed[next] = true;
            perimeter[steps++] = next;
            lowY = std::min(lowY, sections[next].lowY);
            highY = std::max(highY, sections[next].highY);
            cursor = reverse ? sections[next].a : sections[next].b;
            low = low.minimize(cursor);
            high = high.maximize(cursor);
            constexpr float MaxProjectedSide = 1.41421356f * mkw::ChargePoleMaxSide;
            if (std::max(high.x - low.x, high.z - low.z) > MaxProjectedSide) break;
        }
        if (!closed || highY - lowY < 100.f) continue;
        const auto candidate = (low + high) * .5f;
        const auto shapeEnd = perimeter.begin() + steps;
        const float clearance = kartRadius + 16.f;
        float reach = (high - low).length() * .5f + clearance;
        if (reach > ChargePoleMaxRadius) {
            // The world-aligned box overstates the radius of rotated corners.
            float radiusSquared = 0.f;
            for (auto segment = perimeter.begin(); segment != shapeEnd; ++segment) {
                const auto &edge = sections[*segment];
                radiusSquared = std::max({radiusSquared, (edge.a - candidate).squaredLength(),
                        (edge.b - candidate).squaredLength()});
            }
            if (std::sqrt(radiusSquared) + clearance > ChargePoleMaxRadius) continue;
            reach = ChargePoleMaxRadius;
        }

        float bestArea = std::numeric_limits<float>::max();
        float width = 0.f, length = 0.f;
        for (auto axis = perimeter.begin(); axis != shapeEnd; ++axis) {
            auto across = sections[*axis].normal;
            across.y = 0.f;
            across.normalise();
            const auto along = across.cross(EGG::Vector3f::ey);
            float minAcross = 0.f, maxAcross = 0.f, minAlong = 0.f, maxAlong = 0.f;
            for (auto segment = perimeter.begin(); segment != shapeEnd; ++segment) {
                const auto &edge = sections[*segment];
                for (const auto &point : {edge.a - candidate, edge.b - candidate}) {
                    const float x = point.dot(across), z = point.dot(along);
                    minAcross = std::min(minAcross, x);
                    maxAcross = std::max(maxAcross, x);
                    minAlong = std::min(minAlong, z);
                    maxAlong = std::max(maxAlong, z);
                }
            }
            const float x = maxAcross - minAcross, z = maxAlong - minAlong;
            if (x * z < bestArea) {
                bestArea = x * z;
                width = std::min(x, z);
                length = std::max(x, z);
            }
        }
        if (!mkw::compactChargePoleFootprint(width, length)) continue;

        // A small enclosed hole has its collision faces pointed inwards.
        // A column has outward faces around the whole perimeter.
        if (std::any_of(perimeter.begin(), shapeEnd, [&](unsigned segment) {
                const auto &edge = sections[segment];
                return ((edge.a+edge.b)*.5f-candidate).dot(edge.normal) < -2.f;
            })) continue;
        const auto delta = candidate-position;
        const float ahead = delta.dot(forward);
        if (contact) {
            // This is the face from the original wall query. Only reject it
            // when it lies on the bounded body of this particular column.
            constexpr float edgeTolerance = 22.f;
            if (contact->x >= low.x-edgeTolerance && contact->x <= high.x+edgeTolerance &&
                    contact->z >= low.z-edgeTolerance && contact->z <= high.z+edgeTolerance) {
                return true;
            }
            continue;
        }
        if (ahead >= bestDepth || ahead < 1.65f * reach || ahead > 1.9f * reach + speed ||
                std::abs(delta.dot(right)) >= reach) continue;
        bestDepth = ahead;
        center = candidate;
        radius = reach;
    }
    return bestDepth < ChargePoleMaxLook;
}

} // namespace

void KartMove::probeCourseChargePole() {
    if (!canProbeChargePole()) return;
    auto *collision = Field::CollisionDirector::Instance();
    const auto *course = Field::CourseColMgr::Instance()->data();
    if (!collision || !course) return;
    const auto position = dynamics()->pos();
    const auto forward = chargePoleHeading();
    const float kartRadius = std::max(100.f * scale().x, collide()->boundingRadius());
    // The large columns need the turn to begin beyond the 860-unit probe.
    if (mkw::ActiveAcornHeights) {
        EGG::Vector3f center;
        float radius;
        if (AcornPole(position,forward,kartRadius,m_speed,center,radius,nullptr) &&
                queueChargePole(nullptr,center,radius)) {
            applyChargeJumpBounce(true);
            return;
        }
    }
    std::array<const Field::ObjectDrivable *,4> checked{};
    bool checkedCourse = false;
    unsigned checkedCount = 0;
    for (float distance : {200.f, 420.f, 640.f, 860.f}) {
        Field::CollisionInfo hit;
        const auto sample = position + forward * distance + EGG::Vector3f::ey * 55.f;
        if (!collision->checkSphereFull(220.f, sample, EGG::Vector3f::inf, ChargeWallMask,
                &hit, nullptr, 0) || hit.wallDist <= 0.f) continue;
        const Field::ObjColMgr *mesh = nullptr;
        if (hit.wallObject) {
            const auto end = checked.begin() + checkedCount;
            if (std::find(checked.begin(), end, hit.wallObject) != end) continue;
            checked[checkedCount++] = hit.wallObject;
            mesh = hit.wallObject->chargeCollisionMesh();
            if (!mesh || !mesh->hasMeshScale()) continue;
        } else {
            if (checkedCourse) continue;
            checkedCourse = true;
        }
        EGG::Vector3f center;
        float radius;
        if (FindCourseChargePole(mesh ? mesh->meshData() : *course, position, forward, kartRadius,
                m_speed, center, radius, nullptr, mesh) && queueChargePole(hit.wallObject, center, radius)) {
            applyChargeJumpBounce(!hit.wallObject);
            return;
        }
    }
}

bool KartMove::queueChargePole(const Field::ObjectBase *object, const EGG::Vector3f &center, float radius) {
    const auto forward = chargePoleHeading();
    const auto right = forward.cross(EGG::Vector3f::ey);
    const auto relative = center - dynamics()->pos();
    const float sideways = relative.dot(right);
    const float ahead = relative.dot(forward);
    // Detect the trunk before the hull enters it, leaving room for a smooth turn.
    const float departure = 1.9f * radius;
    if (ahead < 1.65f * radius || ahead > departure + std::max(0.f, m_speed) ||
            std::abs(sideways) >= radius) return false;
    auto normal = relative - forward * (ahead * 2.f);
    normal.y = 0.f;
    if (object) {
        if (!queueChargeJumpBounce(object, normal)) return false;
    } else {
        if (normal.normalise() <= .001f) return false;
        m_chargeBounce.normal = normal;
    }
    // Estimate which side the kart is headed for before the trunk reaches
    // the kart's centre. Include analogue steering so a near-centred
    // approach can keep turning to either side instead of snapping away.
    const float steer = state()->stickX();
    const float travelTicks = ahead / std::max(1.f, m_speed);
    const float lateralTravel = dynamics()->velocity().dot(right) * travelTicks;
    const float steerTravel = .5f * ahead * mkw::ChargeJumpAirSteer * steer * travelTicks;
    const float predictedSide = lateralTravel + steerTravel - sideways;
    const float side = std::abs(predictedSide) > 1.f ? std::copysign(1.f, predictedSide) :
            std::copysign(1.f, steer != 0.f ? steer : -sideways);
    // A turn that crosses the initial line to the trunk needs more margin
    // on the approach and exit. Keep the original arc when already clear.
    const float crossing = std::max(0.f, side * sideways);
    const float offset = sideways + side * (1.32f * radius + 1.65f * crossing);
    m_chargePole = {center - right * sideways, forward, ahead, departure, offset, dynamics()->pos().y};
    return true;
}

EGG::Vector3f KartMove::chargePoleVelocity() const {
    const auto &pole = m_chargePole;
    const auto position = dynamics()->pos();
    const auto right = pole.forward.cross(EGG::Vector3f::ey);
    const auto relative = position - pole.center;
    const float progress = relative.dot(pole.forward);
    const float currentOffset = relative.dot(right);
    const auto deltaAt = [&](float advance) {
        const float offset = mkw::chargePoleOffset(progress + advance, pole.approach,
                pole.departure, pole.offset);
        return pole.forward * advance + right * (offset - currentOffset);
    };
    // Keep the speed along the arc. Applied as velocity so solid track geometry can still stop it.
    const float speed = std::max(0.f, m_speed);
    float lower = 0.f, upper = speed;
    for (int i = 0; i < 9; ++i) {
        const float step = (lower + upper) * .5f;
        if (deltaAt(step).squaredLength() < speed * speed) lower = step;
        else upper = step;
    }
    auto step = deltaAt((lower + upper) * .5f);
    if (step.normalise() > 0.f) step *= speed;
    return step;
}

void KartMove::clearChargeJumpFlight() {
    m_chargeFlightFrames = 0;
    m_chargeLandingBoost = 0;
    m_chargeLandingBoosted = false;
    m_chargeBounce = {};
    m_chargePole = {};
}

void KartMove::applyChargeJumpBounce(bool coursePole) {
    if (!m_chargeBounce.pending && !coursePole) return;
    // A rideable wall has already had first refusal.
    m_chargeBounce.last = m_chargeBounce.pending;
    m_chargeBounce.pending = nullptr;
    const auto &away = m_chargeBounce.normal;
    auto forward = chargePoleHeading();
    if (m_chargePole.approach == 0.f) {
        forward -= away * std::min(0.f, forward.dot(away));
        if (forward.normalise() < .1f) {
            forward = away.cross(EGG::Vector3f::ey);
            if (state()->stickX() < 0.f) forward = -forward;
        }
        forward += away * .14f;
        forward.normalise();
    }
    if (status().onBit(eStatus::InATrick)) m_jump->end();
    m_wallHopFrames = m_wallDepartureFrames = m_wallLandingFrames = 0;
    m_worldAirTicks = 1;
    hop(false);
    m_hopDir = m_chargeFlightForward = forward;
    m_hopUp = EGG::Vector3f::ey;
    m_hopVelY *= mkw::ChargeJumpBounceLift;
    auto velocity = dynamics()->extVel();
    if (m_chargePole.approach > 0.f) {
        m_chargePole.startY = dynamics()->pos().y;
        velocity = EGG::Vector3f::zero;
    } else {
        velocity += away * (mkw::ChargeJumpBounceSeparation - std::min(0.f, velocity.dot(away)));
    }
    velocity.y = m_hopVelY;
    dynamics()->setExtVel(velocity);
    // The dynamics pass removes longitudinal external velocity. Apply the
    // forward impulse to the native speed scalar once, without a turbo timer.
    m_speed = std::min(m_hardSpeedLimit, m_speed + mkw::ChargeJumpBounceForward);
    if (featherFlight()) {
        m_featherFlightFrames = mkw::FeatherFlightTicks;
    } else {
        m_chargeFlightFrames = mkw::ChargeJumpFlightTicks;
        m_wallSearch = mkw::ChargeJumpWallWindow;
    }
    m_landingChargeBoost = KartBoost::Type::Max;
    if (!m_chargeBounce.rebounded) m_landingChargeQueued = false;
    m_chargeBounce.rebounded = true;
    m_chargeBounce.separationTicks = mkw::ChargeJumpBounceSpacingTicks;
    m_chargeBounce.spinTicks += mkw::ChargeBounceSpinTicks;
    m_chargeLandingBoost = std::max(m_chargeLandingBoost, driftTurboDuration(DriftState::ChargedSmt));
    ++m_platformTakeoffSerial;
    m_platformTakeoffPosition = dynamics()->pos();
    m_jump->startPlatformStunt();
}

bool KartMove::chargeBounceReplacesWallImpact() const {
    return m_chargeBounce.separationTicks == mkw::ChargeJumpBounceSpacingTicks &&
            collisionData().wallNrm.dot(m_chargeBounce.normal) > .75f;
}

bool KartMove::startSpinBoost(unsigned opponent, s16 duration) {
    if (m_spinBoostCooldown || status().onBit(eStatus::InAction, eStatus::Bullet)) return false;
    m_spinBoostTarget = opponent;
    m_spinBoostCooldown = mkw::HoverSpinCooldown;
    m_soundCues.spinBoostVoice = true;
    activateBoost(KartBoost::Type::AllMt, duration);
    return true;
}

bool KartMove::nearFlightSupport() const {
    auto *col = Field::CourseColMgr::Instance();
    if (!col) return false;
    // CourseColMgr only covers course.kcl. The red mushrooms and other
    // moving roads live in ObjectDrivableDirector, with their own live KCL.
    auto *roads = Field::ObjectDrivableDirector::Instance();
    const auto v = dynamics()->velocity();
    for (float t = 0.f; t <= 18.f; t += 3.f) {
        const auto sample = pos() + v * t - EGG::Vector3f::ey * (.65f * t * t);
        if (col->checkSphereFull(1.f, 480.f, nullptr, sample, EGG::Vector3f::inf,
                KCL_TYPE_DRIVER_FLOOR | ChargeWallMask, nullptr, nullptr)) return true;
        if (roads && roads->checkSphereFull(480.f, sample, EGG::Vector3f::inf,
                KCL_TYPE_DRIVER_FLOOR & ~KCL_TYPE_BIT(COL_TYPE_SOLID_OOB), nullptr, nullptr, 0)) return true;
    }
    return false;
}

void KartMove::calcPlatformDriving() {
    auto &flags = status();
    const bool grounded = flags.onBit(eStatus::TouchingGround);
    const bool offCourse = flags.onBit(eStatus::BeforeRespawn, eStatus::InRespawn, eStatus::InCannon);
    const bool action = flags.onBit(eStatus::InAction, eStatus::Bullet);
    const bool chargeEnabled = mkw::racePlatformFeature(mkw::PlatformFeature::ChargeJump);
    const bool racing = System::RaceManager::Instance()->stage() == System::RaceManager::Stage::Race;
    m_featherLanded = false;
    m_chargeLandingBoosted = false;
    m_worldLanded = false;
    // Wall support is part of a flight. A pole or a wall refreshes the void
    // guard, but repeating a trick in empty space never resets it.
    if (!chargeEnabled || !racing || offCourse || action ||
            flags.onBit(eStatus::TriggerRespawn, eStatus::CannonStart, eStatus::BattleHidden,
                        eStatus::OverZipper, eStatus::HalfpipeMidair)) {
        m_worldAirTicks = 0;
    } else if (m_wallRide) {
        m_worldAirTicks = 1;
    } else if (grounded && (!m_wallLandingFrames || (flags.onBit(eStatus::AnyWheelCollision) && dynamics()->extVel().y <= 0.f))) {
        m_worldLanded = m_worldAirTicks >= 2 || (m_worldAirTicks && (platformJumpFlight() || m_wallLandingFrames));
        m_worldAirTicks = 0;
    } else if (m_worldAirTicks || platformJumpFlight() || flags.onBit(eStatus::InATrick) ||
               state()->airtime() >= 1) {
        ++m_worldAirTicks;
        // Only sample during a sustained plunge. Never advance a checkpoint
        // from the air. A viable landing or a wall keeps the flight alive.
        if (m_worldAirTicks >= 60 && m_worldAirTicks % 6 == 0 && dynamics()->extVel().y < -56.f &&
                !System::RaceConfig::Instance()->raceScenario().freeRoam) {
            auto *map = System::CourseMap::Instance();
            const auto cp = System::RaceManager::Instance()->player(param()->playerIdx()).checkpointId();
            f32 ratio = 0.f;
            const bool outside = cp < map->getCheckPointCount() && map->getCheckPathCount() &&
                    map->findSector(pos(), cp, ratio) < 0;
            if ((outside || m_worldAirTicks >= 96) && !nearFlightSupport()) {
                collide()->activateOob(true, nullptr, false, false);
                m_worldAirTicks = 0;
                return;
            }
        }
    }
    if (offCourse || action || !chargeEnabled || !racing ||
            flags.onBit(eStatus::TriggerRespawn, eStatus::CannonStart, eStatus::BattleHidden)) {
        if ((m_chargeFlightFrames || m_chargeLandingBoost) && flags.onBit(eStatus::InATrick)) {
            m_jump->end();
        }
        clearChargeJumpFlight();
    }
    if (offCourse || action) {
        if (platformJumpFlight() && flags.onBit(eStatus::InATrick)) m_jump->end();
        m_featherFlightFrames = 0;
    } else if (featherFlight()) {
        if (grounded && m_featherFlightFrames < mkw::FeatherFlightTicks - 3 &&
                dynamics()->extVel().y <= 0.f) {
            m_featherLanded = true;
            m_featherFlightFrames = 0;
            flags.resetBit(eStatus::Hop);
        } else if (m_featherFlightFrames == 1 && m_worldAirTicks && canGrindFromTrick()) {
            // An extended roll hands void recovery to the continuous flight timer.
        } else if (!--m_featherFlightFrames) {
            // A jump that never finds a floor must hand control back to Lakitu.
            clearChargeJumpFlight();
            flags.resetBit(eStatus::Hop);
            if (flags.onBit(eStatus::InATrick)) m_jump->end();
            if (!System::RaceConfig::Instance()->raceScenario().freeRoam) {
                collide()->activateOob(true, nullptr, false, false);
            }
            return;
        }
    }
    if (offCourse || action) m_spinBoostCooldown = 0;
    else if (m_spinBoostCooldown) --m_spinBoostCooldown;
    if (m_chargeBounce.separationTicks) --m_chargeBounce.separationTicks;
    if (m_chargeBounce.spinTicks) --m_chargeBounce.spinTicks;
    // Suspension can already have reversed Y on the first ground frame.
    // That contact is the same one that settled the World landing sector.
    const bool firstLanding = m_worldLanded && flags.onBit(eStatus::GroundStart);
    const bool chargeLanded = m_chargeFlightFrames && grounded &&
            m_chargeFlightFrames < mkw::ChargeJumpFlightTicks - 3 &&
            (firstLanding || dynamics()->extVel().y <= 0.f);
    if (chargeLanded || (m_featherLanded && m_chargeLandingBoost)) {
        const s16 duration = m_chargeLandingBoost;
        const unsigned spinTicks = m_chargeBounce.spinTicks;
        const bool poleLanding = m_chargeBounce.rebounded;
        clearChargeJumpFlight();
        m_chargeBounce.spinTicks = spinTicks;
        flags.resetBit(eStatus::Hop);
        if (flags.onBit(eStatus::InATrick)) m_jump->end();
        if (duration) {
            activateBoost(KartBoost::Type::AllMt, duration);
            m_chargeLandingBoosted = true;
            if (poleLanding) {
                m_wallSearch = 0;
                m_landingChargeBoost = KartBoost::Type::AllMt;
            }
        }
    } else if (m_chargeFlightFrames > 1) {
        --m_chargeFlightFrames;
    }
    using HoverPolicy = mkw::HoverCoursePolicy;
    const auto policy = mkw::ActiveHoverCoursePolicy;
    const bool wasActive = antiGravity();
    const bool hoverEnabled = mkw::racePlatformFeature(mkw::PlatformFeature::AntiGravity);
    constexpr unsigned HalfPipeLandingHold = 3 * 60;
    if (!hoverEnabled || offCourse) {
        m_halfPipeHoverFrames = 0;
    } else if (flags.onBit(eStatus::HalfPipeRamp, eStatus::OverZipper, eStatus::HalfpipeMidair)) {
        m_halfPipeHoverFrames = HalfPipeLandingHold + 1;
    } else if (m_halfPipeHoverFrames && (grounded || m_halfPipeHoverFrames <= HalfPipeLandingHold)) {
        // Keep the flight latch until landing, then run the hold even across small bumps.
        --m_halfPipeHoverFrames;
    }
    if (!hoverEnabled || policy == HoverPolicy::Disabled) {
        m_entireCourseHover = m_hoverCannonLanding = false;
        m_antiGravityFrames = 0;
    } else if (policy == HoverPolicy::EntireCourse) {
        if (!m_entireCourseHover && !offCourse && std::abs(m_speed) > 1.f &&
                System::RaceManager::Instance()->isStageReached(System::RaceManager::Stage::Race)) {
            m_entireCourseHover = true;
        }
    } else if (offCourse) {
        if (flags.onBit(eStatus::BeforeRespawn, eStatus::InRespawn)) m_hoverCannonLanding = false;
        m_antiGravityFrames = 0;
    } else if (m_hoverCannonLanding) {
        if (grounded) {
            m_hoverCannonLanding = false;
            m_antiGravityFrames = 0;
        }
    } else {
        // Carry the visual state through brief gaps in contact. The native
        // suspension and gravity still determine how the kart moves.
        const auto* routeHover = mkw::authoredHoverRoute(policy);
        if (m_antiGravityFrames && (grounded || m_antiGravityFrames > 20 || routeHover)) {
            --m_antiGravityFrames;
        }
        if (policy == HoverPolicy::DsRainbowOriginal) {
            if (m_authoredHoverRoad) m_antiGravityFrames = 15;
        } else if (routeHover) {
            if (m_authoredHoverRoad && (grounded || wasActive || routeHover->airborneEntry || routeHover->startsInHover))
                m_antiGravityFrames = std::max(m_antiGravityFrames, 15u);
        } else if (grounded && (policy == HoverPolicy::StadiumBlueRoad || policy == HoverPolicy::ToadHarbor)) {
            const auto &position = dynamics()->pos();
            const bool onMarkedRoad = policy == HoverPolicy::StadiumBlueRoad
                ? mkw::stadiumHoverRoad(position.x, position.y, position.z)
                : mkw::toadHarborHoverRoad(position.x, position.y, position.z);
            if (onMarkedRoad) {
                m_antiGravityFrames = std::max(m_antiGravityFrames, 6u);
            }
        } else if (grounded) {
            const auto checkpoint = System::RaceManager::Instance()->player(param()->playerIdx()).checkpointId();
            if (mkw::authoredHoverSector(policy, checkpoint)) {
                m_antiGravityFrames = std::max(m_antiGravityFrames, 15u);
            }
        }
    }
    if (!wasActive && antiGravity()) ++m_antiGravitySerial;

    if (offCourse || action) {
        if (m_platformCharge.preparing) flags.resetBit(eStatus::Hop);
        m_platformCharge = {};
        m_landingChargeBoost = KartBoost::Type::Max;
        m_landingChargeQueued = false;
        m_wallSearch = m_wallRide = m_wallContactGrace = m_wallHopFrames = m_wallLandingFrames = m_wallDepartureFrames = 0;
        return;
    }
    if (!chargeEnabled || !racing ||
            flags.onBit(eStatus::TriggerRespawn, eStatus::CannonStart, eStatus::BattleHidden)) {
        if (m_platformCharge.preparing) flags.resetBit(eStatus::Hop);
        m_platformCharge = {};
        m_landingChargeBoost = KartBoost::Type::Max;
        m_landingChargeQueued = false;
        m_wallSearch = m_wallRide = m_wallContactGrace = m_wallHopFrames = m_wallLandingFrames = m_wallDepartureFrames = 0;
        return;
    }
    if (m_wallDepartureFrames) --m_wallDepartureFrames;
    if (m_wallLandingFrames) {
        constexpr unsigned SuspensionSettleTicks = 4;
        --m_wallLandingFrames;
        if (grounded && dynamics()->extVel().y <= 0.f) {
            // Let the suspension absorb the touchdown before restoring chassis contacts.
            m_wallLandingFrames = std::min(m_wallLandingFrames, SuspensionSettleTicks);
        }
    }

    // Automatic drift suppresses DriftInput and HopStart in KartState.
    // The raw controller still carries R in both steering modes.
    const auto &input = inputs()->currentState();
    const bool driftHeld = input.drift();
    const bool pressed = driftHeld && !inputs()->lastState().drift();
    const float steer = state()->stickX();
    const bool centered = mkw::chargeJumpStraight(input.stick.x);
    const bool automatic = flags.onBit(eStatus::AutoDrift);
    if ((m_chargeFlightFrames || featherFlight()) && !grounded && steer != 0.f) {
        const float turn = mkw::ChargeJumpAirSteer * steer;
        m_hopDir += m_hopDir.cross(EGG::Vector3f::ey) * turn;
        m_hopDir.normalise();
        if (m_chargeFlightFrames) {
            constexpr float ForwardAtLimit = .866025404f; // cos(30 degrees)
            constexpr float SideAtLimit = .5f; // sin(30 degrees)
            if (m_hopDir.dot(m_chargeFlightForward) < ForwardAtLimit) {
                const auto right = m_chargeFlightForward.cross(EGG::Vector3f::ey);
                m_hopDir = m_chargeFlightForward * ForwardAtLimit +
                        right * std::copysign(SideAtLimit, m_hopDir.dot(right));
            }
        }
    }
    if (m_landingChargeBoost != KartBoost::Type::Max && !m_boost.active(m_landingChargeBoost)) {
        m_landingChargeBoost = KartBoost::Type::Max;
    }
    const bool boostedLanding = m_landingChargeBoost != KartBoost::Type::Max;
    const bool wheelsDown = flags.onBit(eStatus::AnyWheelCollision);
    const bool descending = dynamics()->extVel().y <= 0.f;
    if (!driftHeld || !centered || flags.offBit(eStatus::Accelerate) || flags.onBit(eStatus::Brake)) {
        m_landingChargeQueued = false;
    } else if (!wheelsDown && pressed &&
            (boostedLanding || m_chargeBounce.rebounded || (m_wallHopFrames && descending))) {
        m_landingChargeQueued = true;
    }

    if (featherFlight() && !canGrindFromTrick()) {
        probeCourseChargePole();
        return;
    }

    if (m_wallHopFrames) {
        // KartState may already have resolved the trick landing and applied
        // suspension forces before we consume the buffered button press.
        const bool landed = wheelsDown && m_wallHopFrames < mkw::WallHopTicks - 2 &&
                (descending || boostedLanding);
        if (landed || !--m_wallHopFrames) {
            m_wallHopFrames = 0;
            flags.resetBit(eStatus::Hop);
            if (!landed) m_landingChargeQueued = false;
        } else {
            m_up = EGG::Vector3f::ey;
            m_smoothedUp += (m_up - m_smoothedUp) * .22f;
            m_smoothedUp.normalise();
            probeCourseChargePole();
            return;
        }
    }
    const bool allowed = !m_wallSearch && !m_wallRide && !platformJumpFlight() && m_speed > 5.f &&
            flags.onBit(eStatus::Accelerate) &&
            flags.offBit(eStatus::DriftAuto, eStatus::DriftManual, eStatus::Brake,
                    eStatus::CannonStart, eStatus::OverZipper, eStatus::Burnout);
    const bool jumpGround = grounded && flags.offBit(eStatus::Hop, eStatus::JumpPad, eStatus::InATrick);
    const bool canCharge = allowed && jumpGround && m_speedRatioCapped >= .6f &&
            flags.offBit(eStatus::SlipdriftCharge);
    if (boostedLanding && canCharge && wheelsDown &&
            centered && driftHeld && (pressed || m_landingChargeQueued) &&
            !m_platformCharge.preparing && !m_platformCharge.ticks && !m_platformCharge.landingWait) {
        // The rebound already supplied the setup jump. Keep its landing
        // boost running while the next neutral R hold builds charge.
        m_platformCharge.ticks = 1;
        m_landingChargeBoost = KartBoost::Type::Max;
        m_landingChargeQueued = false;
        return;
    }
    if ((!boostedLanding && !m_chargeBounce.rebounded) ||
            (wheelsDown && m_landingChargeBoost != KartBoost::Type::TrickAndZipper))
        m_landingChargeQueued = false;
    if (m_platformCharge.preparing) {
        if (!centered) {
            // Steering during the entry hop belongs to ordinary drift.
            // Let manual drift take over the same Hop on this very frame.
            if (automatic && flags.onBit(eStatus::Hop)) m_flags.setBit(eFlags::AutoDriftHop);
            m_platformCharge = {};
            return;
        }
        const bool interrupted = flags.offBit(eStatus::Hop) || flags.onBit(eStatus::JumpPad, eStatus::InATrick);
        if (!interrupted) {
            // TouchingGround can stay set at takeoff. Do not count those frames.
            const bool landed = grounded && m_hopVelY <= 0.f;
            // Commit to charge only after a neutral entry hop has landed.
            // Once charging, steering can aim the eventual release.
            m_platformCharge.stepHop(landed, driftHeld, allowed);
            if (!landed) return;
            flags.resetBit(eStatus::Hop);
        } else {
            m_platformCharge = {};
        }
        return;
    }
    const bool canPrepare = canCharge && pressed && (automatic || canHop());
    if (m_platformCharge.beginHop(canPrepare, input.stick.x)) {
        // Manual uses the ordinary R hop in calcManualDrift. Automatic has
        // no HopStart input flag, so it needs the explicit neutral R hop.
        if (automatic) hop();
        return;
    }
    const auto release = m_platformCharge.step(allowed, driftHeld, jumpGround, steer);
    if (release.tier) {
        hop(false);
        m_hopVelY *= mkw::ChargeJumpLift;
        m_hopDir = m_dir;
        m_hopDir.y = 0.f;
        if (m_hopDir.normalise() == 0.f) m_hopDir = EGG::Vector3f::ez;
        m_hopUp = EGG::Vector3f::ey;
        m_chargeFlightForward = m_hopDir;
        const auto right = m_hopDir.cross(m_hopUp);
        m_hopDir += right * (mkw::ChargeJumpSideSlope * release.steer);
        m_hopDir.normalise();
        // The launch heading and speed carry all horizontal motion.
        dynamics()->setExtVel(EGG::Vector3f::ey * m_hopVelY);
        m_speed = std::min(m_hardSpeedLimit, m_speed + mkw::ChargeJumpForward);
        m_wallSearch = mkw::ChargeJumpWallWindow;
        m_chargeFlightFrames = mkw::ChargeJumpFlightTicks;
        m_chargeLandingBoost = release.tier == 4 ? 90 : release.tier == 3 ? 54 : 27;
        ++m_platformTakeoffSerial;
        m_platformTakeoffPosition = dynamics()->pos();
        m_jump->startPlatformStunt();
        return;
    }

    const bool trickGrind = canGrindFromTrick();
    if (!m_wallSearch && !m_wallRide && !trickGrind) {
        probeCourseChargePole();
        return;
    }
    if (m_wallSearch) {
        if (m_wallSearch > 1 || !m_chargeFlightFrames) --m_wallSearch;
        // Wait for wheel contact to clear after hop, then stop looking on landing.
        if (!m_wallSearch || m_wallSearch >= mkw::ChargeJumpWallWindow - 2) return;
        if (grounded) {
            if (m_wallSearch < mkw::ChargeJumpWallWindow - 5) m_wallSearch = 0;
            return;
        }
    }

    if (m_wallRide) {
        const bool jumpOff = driftHeld && !inputs()->lastState().drift();
        const bool reachedRoad = grounded && flags.onBit(eStatus::AnyWheelCollision) &&
                dynamics()->velocity().y < -2.f;
        const float toward = -m_dir.cross(EGG::Vector3f::ey).dot(m_wallRideUp) * steer;
        const bool climb = input.stick.y > .35f || toward > .7f;
        if (climb && m_wallRide <= 3) m_wallRide = 6;
        --m_wallRide;
        bool crest = false;
        if (climb && !jumpOff && !reachedRoad && dynamics()->velocity().y > 0.f) {
            const auto up = EGG::Vector3f::ey;
            const auto lip = dynamics()->pos() - m_wallRideUp * 215.f;
            auto *col = Field::CollisionDirector::Instance();
            Field::CollisionInfo road, block;
            crest = col && col->checkSphereFull(205.f, lip, EGG::Vector3f::inf,
                    KCL_TYPE_DRIVER_FLOOR, &road, nullptr, 0) &&
                    road.floorNrm.y > .65f && road.floorDist > 0.f && road.floorDist < 135.f &&
                    !col->checkSphereFull(130.f, dynamics()->pos() - m_wallRideUp * 105.f + up * 105.f,
                            EGG::Vector3f::inf, ChargeWallMask, &block, nullptr, 0);
        }
        if (crest || jumpOff || reachedRoad || !m_wallRide || !--m_wallContactGrace) {
            m_wallRide = 0;
            m_wallLandingFrames = mkw::WallHopTicks;
            m_wallDepartureFrames = 7;
            m_landingChargeBoost = KartBoost::Type::Max;
            m_landingChargeQueued = false;
            auto away = m_wallRideUp;
            away.y = 0.f;
            away.normalise();
            m_up = EGG::Vector3f::ey;
            m_smoothedUp += (m_up - m_smoothedUp) * .22f;
            m_smoothedUp.normalise();
            if (crest) {
                m_wallDepartureFrames = 12;
                m_smoothedUp = m_up;
                dynamics()->setTop(m_up);
                dynamics()->setExtVel(away * -28.f + m_up * 10.f);
            } else if (jumpOff) {
                hop(false);
                m_hopVelY = m_hopVelY * mkw::WallHopLift + mkw::WallHopUpImpulse;
                m_hopUp = EGG::Vector3f::ey;
                m_hopDir = m_dir;
                m_wallHopFrames = mkw::WallHopTicks;
                m_jump->startPlatformStunt();
                dynamics()->setExtVel(away * 26.f + EGG::Vector3f::ey * m_hopVelY);
            } else {
                const float fall = reachedRoad ? 0.f : std::min(0.f, dynamics()->extVel().y);
                dynamics()->setExtVel(away * 9.f + EGG::Vector3f::ey * fall);
            }
            return;
        }
    }

    if (m_wallSearch || trickGrind || m_wallRide % 3 == 0) {
        updateWallRideContact(m_wallSearch || trickGrind);
        if (!m_wallRide) {
            probeCourseChargePole();
            return;
        }
    }
    dynamics()->setTotalForce(EGG::Vector3f::zero);
    const auto upWall = EGG::Vector3f::ey.perpInPlane(m_wallRideUp, true);
    const auto right = m_dir.cross(EGG::Vector3f::ey);
    const float wallSide = -right.dot(m_wallRideUp);
    const float previousSlide = dynamics()->extVel().dot(upWall);
    dynamics()->setExtVel(upWall * mkw::wallRideVerticalSpeed(input.stick.y > .35f ? (wallSide < 0.f ? -1.f : 1.f) : steer, wallSide, m_wallRide, previousSlide));
    m_vel1Dir = m_dir;
    dynamics()->setStepGravityDirection(m_wallRideUp, true);
    m_up = m_wallRideUp;
    m_smoothedUp += (m_wallRideUp - m_smoothedUp) * .28f;
    m_smoothedUp.normalise();
    dynamics()->setTop(m_smoothedUp);
    dynamics()->setStabilizationFactor(.30f);
    activateBoost(KartBoost::Type::AllMt, 6);
}

void KartMove::wallDepartureHitCeiling() {
    // A roof can push a still tilted kart down before its wheels can support it.
    // Restore the native chassis floor query and end the remaining upward lift.
    m_wallLandingFrames = 0;
    m_hopVelY = std::min(0.f, m_hopVelY);
    auto velocity = dynamics()->extVel();
    velocity.y = std::min(0.f, velocity.y);
    dynamics()->setExtVel(velocity);
}

void KartMove::tryWallRideAfterMovement() {
    if (m_wallRide || m_wallDepartureFrames ||
            !mkw::racePlatformFeature(mkw::PlatformFeature::ChargeJump) ||
            System::RaceManager::Instance()->stage() != System::RaceManager::Stage::Race ||
            status().onBit(eStatus::TouchingGround, eStatus::BeforeRespawn, eStatus::TriggerRespawn,
                    eStatus::InRespawn, eStatus::InCannon, eStatus::CannonStart, eStatus::BattleHidden,
                    eStatus::InAction, eStatus::Bullet)) return;

    const bool searching = m_wallSearch && m_wallSearch < mkw::ChargeJumpWallWindow - 2;
    if (searching || canGrindFromTrick()) updateWallRideContact(true);
}

void KartMove::updateWallRideContact(bool mayAttach) {
    constexpr auto WallMask = KCL_TYPE_BIT(COL_TYPE_WALL) | KCL_TYPE_BIT(COL_TYPE_WALL_2);
    constexpr unsigned ContactGraceFrames = 7;
    const auto position = dynamics()->pos();
    const float standOff = std::clamp(collide()->boundingRadius() * .72f, 75.f, 150.f);
    const float reach = standOff + 85.f;
    auto *collision = Field::CollisionDirector::Instance();
    Field::CollisionInfo wall;
    if (!collision || !collision->checkSphereFull(reach, position, EGG::Vector3f::inf,
                WallMask, &wall, nullptr, 0) || wall.wallDist <= 0.f) return;

    const auto normal = wall.wallNrm;
    const auto heading = chargePoleHeading();
    bool canAttach = mayAttach && mkw::chargeJumpWallEntry(normal.y,
            heading.dot(normal), reach - wall.wallDist, standOff + 50.f);
    const bool sameWall = m_wallRide && EGG::Mathf::abs(normal.y) <= .35f &&
            normal.dot(m_wallRideUp) > .75f;
    if (!canAttach && !sameWall) return;

    const auto *mesh = wall.wallObject ? wall.wallObject->chargeCollisionMesh() : nullptr;
    const auto *course = wall.wallObject ? (mesh && mesh->hasMeshScale() ? &mesh->meshData() : nullptr) :
            Field::CourseColMgr::Instance()->data();
    if (canAttach) {
        const auto contact = position - normal * (reach - wall.wallDist);
        EGG::Vector3f unused;
        float unusedRadius;
        const float kartRadius = std::max(100.f * scale().x, collide()->boundingRadius());
        if (course && FindCourseChargePole(*course, position, heading, kartRadius,
                    m_speed, unused, unusedRadius, &contact, mesh)) canAttach = false;
    }
    if (canAttach) {
        m_wallRide = mkw::WallRideTicks;
        m_wallHopFrames = m_wallLandingFrames = m_featherFlightFrames = 0;
        m_worldAirTicks = 1;
        m_wallSearch = 0;
        clearChargeJumpFlight();
        dynamics()->setExtVel(EGG::Vector3f::zero);
        if (status().onBit(eStatus::InATrick)) m_jump->end();
        status().resetBit(eStatus::Hop);
    } else if (!sameWall) {
        return;
    }

    m_wallRideMesh = course;
    m_wallContactGrace = ContactGraceFrames;
    m_wallRideUp = normal;
    const auto forward = canAttach ? heading : m_dir;
    const auto tangent = mkw::horizontalWallHeading(
            {normal.x,normal.y,normal.z}, {forward.x,forward.y,forward.z});
    m_dir = {tangent.x,tangent.y,tangent.z};

    if (fullRot().rotateVector(EGG::Vector3f::ey).dot(normal) <= .93f) {
        // Hold the kart near the wall while it rolls onto its tires.
        EGG::Vector3f away{normal.x,0.f,normal.z};
        away.normalise();
        const float correction = std::clamp(wall.wallDist - (reach - standOff), -24.f, 24.f);
        dynamics()->setPos(position + away * (correction / away.dot(normal)));
    }
}

void KartMove::alignWallRideTires() {
    if (fullRot().rotateVector(EGG::Vector3f::ey).dot(m_wallRideUp) <= .93f) return;
    constexpr auto WallMask = KCL_TYPE_BIT(COL_TYPE_WALL) | KCL_TYPE_BIT(COL_TYPE_WALL_2);
    const float radius = std::max(230.f, collide()->boundingRadius() + 75.f);
    const auto position = pos();
    Field::CollisionInfo wall;
    if (!Field::CollisionDirector::Instance()->checkSphereFull(radius, position,
                EGG::Vector3f::inf, WallMask, &wall, nullptr, 0) || wall.wallDist <= 0.f ||
            wall.wallNrm.dot(m_wallRideUp) <= .94f) return;

    float compressed = 0.f, extended = std::numeric_limits<float>::max();
    for (u16 i = 0; i < suspCount(); ++i) {
        const auto [minReach, maxReach] =
                suspensionPhysics(i)->wallRideReach(body()->wheelMatrix(i), wall.wallNrm);
        compressed = std::max(compressed, minReach);
        extended = std::min(extended, maxReach);
    }
    // Seat both axles inside their native travel after the chassis collision pass.
    const float gap = radius - wall.wallDist;
    const float target = std::max(compressed + 1.f, std::min(compressed + 8.f, extended));
    EGG::Vector3f away{wall.wallNrm.x, 0.f, wall.wallNrm.z};
    away.normalise();
    const float correction = std::clamp(target - gap, -42.f, 42.f);
    dynamics()->setPos(position + away * (correction / away.dot(wall.wallNrm)));
}

bool KartMove::activateFeather() {
    auto &flags = status();
    if (platformJumpFlight() || m_wallRide || !flags.onBit(eStatus::TouchingGround) ||
            flags.onBit(eStatus::InAction, eStatus::InCannon, eStatus::Bullet, eStatus::BeforeRespawn,
                    eStatus::InRespawn, eStatus::Hop, eStatus::InATrick)) {
        return false;
    }
    hop(false);
    m_hopUp = EGG::Vector3f::ey;
    m_hopDir = m_dir;
    m_hopDir.y = 0.f;
    if (m_hopDir.normalise() == 0.f) m_hopDir = EGG::Vector3f::ez;
    m_featherFlightFrames = mkw::FeatherFlightTicks;
    m_featherLanded = false;
    m_platformCharge = {};
    m_wallSearch = 0;
    ++m_platformTakeoffSerial;
    m_platformTakeoffPosition = dynamics()->pos();
    m_jump->startPlatformStunt();
    m_hopVelY = mkw::FeatherJumpVelocity;
    dynamics()->setExtVel(EGG::Vector3f::ey * m_hopVelY);
    return true;
}

void KartMove::hop(bool playSound) {
    if (playSound) cueSound(SoundCue::Hop);
    status().setBit(eStatus::Hop).resetBit(eStatus::DriftManual);
    onHop();

    m_hopUp = dynamics()->mainRot().rotateVector(EGG::Vector3f::ey);
    m_hopDir = dynamics()->mainRot().rotateVector(EGG::Vector3f::ez);
    m_driftState = DriftState::NotDrifting;
    m_smtCharge = 0;
    m_mtCharge = 0;
    m_hopStickX = 0;
    m_hopFrame = 0;
    m_hopPosY = 0.0f;
    m_hopGravity = dynamics()->gravity();
    m_hopVelY = m_driftingParams->hopVelY;
    m_outsideDriftBonus = 0.0f;

    EGG::Vector3f extVel = dynamics()->extVel();
    extVel.y = 0.0f + m_hopVelY;
    dynamics()->setExtVel(extVel);

    EGG::Vector3f totalForce = dynamics()->totalForce();
    totalForce.y = 0.0f;
    dynamics()->setTotalForce(totalForce);
}

/// @addr{Inlined at 0x80587590}
void KartMove::tryStartBoostPanel() {
    constexpr s16 BOOST_PANEL_DURATION = 60;

    // Retail RMCU 0x80580d6c refuses panels, ramps and jump pads with status 4, 32, 72,
    // 82, 83, 91 (Bullet) or 135 set; this port produces 4, 32 and 91.
    if (status().onBit(eStatus::BeforeRespawn, eStatus::InAction, eStatus::Bullet)) {
        return;
    }

    activateBoost(KartBoost::Type::MushroomAndBoostPanel, BOOST_PANEL_DURATION);
    setOffroadInvincibility(BOOST_PANEL_DURATION);
    m_floorInkClear=true; // USA80580f30..7c: accepted panel clears screen ink.
}

/// @stage 2
/// @brief Sets offroad invincibility and enables the ramp boost bitfield flag.
/// @addr{Inlined at 0x80587590}
void KartMove::tryStartBoostRamp() {
    constexpr s16 BOOST_RAMP_DURATION = 60;

    auto &status = KartObjectProxy::status();

    // Retail RMCU 0x80580d6c: no ramp boost for a Bullet (see tryStartBoostPanel).
    if (status.onBit(eStatus::BeforeRespawn, eStatus::InAction, eStatus::Bullet)) {
        return;
    }

    status.setBit(eStatus::RampBoost);
    m_rampBoost = BOOST_RAMP_DURATION;
    setOffroadInvincibility(BOOST_RAMP_DURATION);
    m_floorInkClear=true; // USA80581088..d0: accepted ramp has the same cure.
    cueSound(SoundCue::BoostRamp);
}

/// @stage 2
/// @brief Applies calculations to start interacting with a @ref COL_TYPE_JUMP_PAD "jump pad".
/// @addr{0x8057FD18}
/// @details If applicable, updates @ref KartDynamics::m_extVel "external velocity"
void KartMove::tryStartJumpPad() {
    static constexpr std::array<JumpPadProperties, 8> JUMP_PAD_PROPERTIES = {{
            {50.0f, 50.0f, 35.0f},
            {50.0f, 50.0f, 47.0f},
            {59.0f, 59.0f, 30.0f},
            {73.0f, 73.0f, 45.0f},
            {73.0f, 73.0f, 53.0f},
            {56.0f, 56.0f, 50.0f},
            {55.0f, 55.0f, 35.0f},
            {56.0f, 56.0f, 50.0f},
    }};

    auto &status = KartObjectProxy::status();

    // Retail RMCU 0x805794b4: also refused for a Bullet (status 91).
    if (status.onBit(eStatus::BeforeRespawn, eStatus::InAction, eStatus::HalfPipeRamp,
                eStatus::Bullet)) {
        return;
    }

    status.setBit(eStatus::JumpPad);
    s32 jumpPadVariant = state()->jumpPadVariant();
    m_jumpPadProperties = &JUMP_PAD_PROPERTIES[jumpPadVariant];

    if (jumpPadVariant == 3 || jumpPadVariant == 4) {
        if (m_jumpPadBoostMultiplier > 1.3f || m_jumpPadSoftSpeedLimit > 110.0f) {
            // Set speed to 100 if the player has boost from a boost panel or mushroom(item) before
            // hitting the jump pad
            static constexpr std::array<JumpPadProperties, 2> JUMP_PAD_PROPERTIES_SHROOM_BOOST = {{
                    {100.0f, 100.0f, 70.0f},
                    {100.0f, 100.0f, 65.0f},
            }};
            m_jumpPadProperties = &JUMP_PAD_PROPERTIES_SHROOM_BOOST[jumpPadVariant != 3];
        }

        status.setBit(eStatus::JumpPadFixedSpeed);
    }

    if (jumpPadVariant == 4) {
        status.setBit(eStatus::JumpPadMushroomTrigger, eStatus::JumpPadMushroomVelYInc,
                eStatus::JumpPadMushroomCollision);
    } else {
        EGG::Vector3f extVel = dynamics()->extVel();
        EGG::Vector3f totalForce = dynamics()->totalForce();

        extVel.y = m_jumpPadProperties->velY;
        totalForce.y = 0.0f;

        dynamics()->setExtVel(extVel);
        dynamics()->setTotalForce(totalForce);

        if (jumpPadVariant != 3) {
            EGG::Vector3f dir = m_dir;
            dir.y = 0.0f;
            dir.normalise();
            m_speed *= m_dir.dot(dir);
            m_dir = dir;
            m_vel1Dir = dir;
            status.setBit(eStatus::JumpPadDisableYsusForce);
        }
    }

    m_jumpPadMinSpeed = m_jumpPadProperties->minSpeed;
    m_jumpPadMaxSpeed = m_jumpPadProperties->maxSpeed;
    m_speed = std::max(m_speed, m_jumpPadMinSpeed);
    cueSound(jumpPadVariant == 4 ? SoundCue::JumpPadMushroom : SoundCue::JumpPad);
}

/// @addr{0x80582530}
void KartMove::tryEndJumpPad() {
    auto &status = KartObjectProxy::status();
    if (status.onBit(eStatus::JumpPadMushroomTrigger)) {
        if (status.onBit(eStatus::GroundStart)) {
            status.resetBit(eStatus::JumpPadMushroomTrigger, eStatus::JumpPadFixedSpeed,
                    eStatus::JumpPadMushroomVelYInc);
        }

        if (status.onBit(eStatus::JumpPadMushroomVelYInc)) {
            EGG::Vector3f newExtVel = dynamics()->extVel();
            newExtVel.y += 20.0f;
            if (m_jumpPadProperties->velY < newExtVel.y) {
                newExtVel.y = m_jumpPadProperties->velY;
                status.resetBit(eStatus::JumpPadMushroomVelYInc);
            }
            dynamics()->setExtVel(newExtVel);
        }
    }

    if (status.onBit(eStatus::GroundStart) && status.offBit(eStatus::JumpPadMushroomTrigger)) {
        cancelJumpPad();
    }
}

/// @addr{0x80582DB4}
void KartMove::cancelJumpPad() {
    m_jumpPadMinSpeed = 0.0f;
    status().resetBit(eStatus::JumpPad);
}

/// @addr{0x8057F090}
void KartMove::activateBoost(KartBoost::Type type, s16 frames) {
    // Retail plays the boost sound before the timer check (USA 0x80578874).
    cueSound(SoundCue::Boost);
    if (m_boost.activate(type, frames)) {
        cueSound(SoundCue::BoostVoice);
        status().setBit(eStatus::Boost);
    }
}

/// @addr{0x8058212C}
void KartMove::applyStartBoost(s16 frames) {
    activateBoost(KartBoost::Type::AllMt, frames);
    m_startEffectDuration = frames;
    ++m_startEffectSerial;
}

/// @addr{0x8057F3D8}
void KartMove::activateMushroom() {
    constexpr s16 MUSHROOM_DURATION = 90;

    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::BeforeRespawn, eStatus::InAction)) {
        return;
    }

    activateBoost(KartBoost::Type::MushroomAndBoostPanel, MUSHROOM_DURATION);

    m_mushroomBoostTimer = MUSHROOM_DURATION;
    status.setBit(eStatus::MushroomBoost);
    setOffroadInvincibility(MUSHROOM_DURATION);
}

/// @addr{0x8057F96C}
void KartMove::activateZipperBoost() {
    constexpr s16 BASE_DURATION = 50;
    constexpr s16 TRICK_DURATION = 100;

    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::BeforeRespawn, eStatus::InAction)) {
        return;
    }

    s16 boostDuration = status.onBit(eStatus::ZipperTrick) ? TRICK_DURATION : BASE_DURATION;
    activateBoost(KartBoost::Type::TrickAndZipper, boostDuration);

    setOffroadInvincibility(boostDuration);
    m_zipperBoostTimer = 0;
    m_zipperBoostMax = boostDuration;
    status.setBit(eStatus::ZipperBoost);
}

/// @stage 2
/// @brief Ignores offroad KCL collision for a set amount of time.
/// @addr{0x805824C8}
/// @param timer Framecount to ignore offroad
void KartMove::setOffroadInvincibility(s16 timer) {
    if (timer > m_offroadInvincibility) {
        m_offroadInvincibility = timer;
    }

    status().setBit(eStatus::BoostOffroadInvincibility);
}

/// @stage 2
/// @brief Checks a timer to see if we are still ignoring offroad slowdown.
/// @addr{0x805824F0}
void KartMove::calcOffroadInvincibility() {
    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::BoostOffroadInvincibility)) {
        return;
    }

    if (--m_offroadInvincibility > 0) {
        return;
    }

    status.resetBit(eStatus::BoostOffroadInvincibility);
}

/// @stage 2
/// @brief Checks a timer to see if we are still boosting from a mushroom.
void KartMove::calcMushroomBoost() {
    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::MushroomBoost)) {
        return;
    }

    if (--m_mushroomBoostTimer > 0) {
        return;
    }

    status.resetBit(eStatus::MushroomBoost);
}

/// @addr{0x80582E34}
void KartMove::calcZipperBoost() {
    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::ZipperBoost)) {
        return;
    }

    status.setBit(eStatus::Accelerate);

    if (status.offBit(eStatus::OverZipper) && ++m_zipperBoostTimer >= m_zipperBoostMax) {
        m_zipperBoostTimer = 0;
        status.resetBit(eStatus::ZipperBoost);
    }

    if (m_zipperBoostTimer < 10) {
        EGG::Vector3f angVel = dynamics()->angVel0();
        angVel.y = 0.0f;
        dynamics()->setAngVel0(angVel);
    }
}

/// @addr{0x8057F7A8}
void KartMove::landTrick() {
    static constexpr std::array<s16, 3> KART_TRICK_BOOST_DURATION = {{
            40,
            70,
            85,
    }};
    static constexpr std::array<s16, 3> BIKE_TRICK_BOOST_DURATION = {{
            45,
            80,
            95,
    }};

    // Pole rebounds and charge jumps settle their turbo through the platform landing state.
    if (m_chargeFlightFrames || (featherFlight() && m_chargeLandingBoost) ||
            status().onBit(eStatus::BeforeRespawn, eStatus::InAction)) {
        return;
    }

    s16 duration;
    if (isBike()) {
        duration = BIKE_TRICK_BOOST_DURATION[static_cast<u32>(m_jump->variant())];
    } else {
        duration = KART_TRICK_BOOST_DURATION[static_cast<u32>(m_jump->variant())];
    }

    activateBoost(KartBoost::Type::TrickAndZipper, duration);
    // KartState calls this before clearing InATrick. A chassis contact can
    // precede tire contact, so leave the wheel check to calcPlatformDriving.
    m_landingChargeBoost = KartBoost::Type::TrickAndZipper;
    if (!m_wallHopFrames && inputs()->currentState().drift() &&
            mkw::chargeJumpStraight(inputs()->currentState().stick.x)) m_landingChargeQueued = true;
}

/// @addr{0x80580F28}
void KartMove::activateCrush(u16 timer) {
    status().setBit(eStatus::Crushed);
    m_crushTimer = timer;
    m_kartScale->startCrush();
    cueSound(SoundCue::Press);
}

/// @addr{0x80580F9C}
void KartMove::calcCrushed() {
    if (status().offBit(eStatus::Crushed)) {
        return;
    }

    if (--m_crushTimer == 0) {
        status().resetBit(eStatus::Crushed);
        m_kartScale->endCrush();
        cueSound(SoundCue::PressEnd);
    }
}

/// @addr{0x8058160C}
void KartMove::calcScale() {
    m_kartScale->calc();

    const EGG::Vector3f sizeScale = m_kartScale->sizeScale();
    setScale(m_kartScale->pressScale() * sizeScale * m_battleRecovery.scale());
    m_totalScale = m_shockSpeedMultiplier * m_megaScale * m_battleRecovery.scale();
    m_hitboxScale = std::max(sizeScale.z, m_totalScale);

    if (sizeScale.z != 1.0f) {
        setInertiaScale(m_scale);
    }

    m_invScale = m_scale.z > 1.0f ? 1.0f / m_scale.z : 1.0f;
}

/// @brief RMCU 0x80579a04 (PlayerSub10_activateStar): 450 frames of Star, refused while an
/// action or the Bullet is active. It clears Blooper ink and lifts a crush, but not a shrink.
/// @return Whether the Star started.
bool KartMove::activateStar() {
    constexpr s16 STAR_DURATION = 450; // .data 2ee8

    auto &status = KartObjectProxy::status();
    if (status.onBit(eStatus::InAction, eStatus::Bullet)) {
        return false;
    }

    status.setBit(eStatus::Star);
    m_starTimer = STAR_DURATION;
    setOffroadInvincibility(STAR_DURATION);
    status.resetBit(eStatus::Ink);

    if (status.onBit(eStatus::Crushed)) {
        status.resetBit(eStatus::Crushed, eStatus::PressAction);
        m_kartScale->endCrush();
        cueSound(SoundCue::PressEnd);
    }

    return true;
}

/// @brief RMCU 0x80579b8c: the Star counts down while its status is set.
void KartMove::calcStar() {
    auto &status = KartObjectProxy::status();
    if (status.offBit(eStatus::Star)) {
        return;
    }

    if (--m_starTimer < 1) {
        status.resetBit(eStatus::Star);
    }
}

/// @brief RMCU 0x8057a2b0 (PlayerSub10_activateMega): 450 frames of Mega. It cures a Lightning
/// shrink and a crush, then grows through kinoko_scale_up.
void KartMove::activateMega() {
    constexpr s16 MEGA_DURATION = 450; // .data 2df4

    auto &status = KartObjectProxy::status();
    status.setBit(eStatus::Mega);
    m_megaTimer = MEGA_DURATION;
    cueSound(SoundCue::MegaUse);

    if (status.onBit(eStatus::Shocked)) {
        status.resetBit(eStatus::Shocked);
        m_shockTimer = 0;
        m_kartScale->endShrink(0);
        cueSound(SoundCue::Grow);
    }

    if (status.onBit(eStatus::Crushed)) {
        status.resetBit(eStatus::Crushed, eStatus::PressAction);
        m_kartScale->endCrush();
        cueSound(SoundCue::PressEnd);
    }

    m_kartScale->startShrink(1);
    m_megaEnding = false;
}

/// @brief RMCU 0x8057a478: ends the Mega early. `immediate` also drops the collision scale.
void KartMove::endMega(bool immediate) {
    status().resetBit(eStatus::Mega);
    m_megaTimer = 0;
    if (!immediate) {
        cueSound(SoundCue::MegaEnd);
    }

    if (!m_megaEnding) {
        m_kartScale->endShrink(1);
        m_megaEnding = true;
    }

    if (immediate) {
        m_megaScale = 1.0f;
    }
}

/// @brief RMCU 0x8057b1c4 (PlayerSub10_activateTc) sets bit 93; the cloud object clears it.
void KartMove::setThunderCloud(bool active) {
    if (active) {
        status().setBit(eStatus::ThunderCloud);
    } else {
        status().resetBit(eStatus::ThunderCloud);
    }
}

/// @brief RMCU 0x8057a55c: the Mega timer and the 0.02-up / 0.1-down collision scale, separate
/// from the CHR0 visual scale. The scale-down animation starts 25 frames before the end.
void KartMove::calcMega() {
    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::Mega)) {
        m_megaScale = std::max(1.0f, m_megaScale - 0.1f);
        return;
    }

    if (--m_megaTimer < 1) {
        status.resetBit(eStatus::Mega);
        m_megaTimer = 0;
        cueSound(SoundCue::MegaEnd);
        if (!m_megaEnding) {
            m_kartScale->endShrink(1);
            m_megaEnding = true;
        }
    } else if (!m_megaEnding && m_megaTimer < 26) {
        m_megaEnding = true;
        m_kartScale->endShrink(1);
    }

    m_megaScale = std::min(param()->stats().megaScale, m_megaScale + 0.02f);
}

/// @addr{0x80580778}
/// @brief RMCU 0x80579f14 (PlayerSub10_applyLightningEffect): Lightning, the Thunder Cloud and
/// shrinking objects. Star, Bullet, cannon and respawn states are immune; a Mega racer only loses
/// the Mega. Otherwise the strike starts its spin (refusable by a stronger action) and always
/// drops items and shrinks.
/// @param spinShrink Object/self shrink (action 15). @param cloudStrike Thunder Cloud (action 17).
/// Lightning uses action 10.
bool KartMove::applyLightningEffect(u16 timer, bool spinShrink, bool cloudStrike) {
    // Shrinking and item loss can still occur when the damage action refuses
    // to start, so guard the strike before applying any of its effects.
    const auto *race = System::RaceManager::Instance();
    if (race && !race->isStageReached(System::RaceManager::Stage::Race)) return false;

    auto &status = state()->status();

    if (status.onBit(eStatus::TriggerRespawn, eStatus::InRespawn, eStatus::AfterRespawn,
                eStatus::CannonStart, eStatus::InCannon, eStatus::Star, eStatus::Bullet)) {
        return false;
    }

    if (status.onBit(eStatus::Mega)) {
        endMega(false);
        return true;
    }

    Action reaction = Action::UNK_10;
    if (spinShrink) {
        reaction = Action::UNK_15;
    } else if (cloudStrike) {
        reaction = Action::UNK_17;
    }

    action()->start(reaction);
    Item::ItemDirector::Instance()->kartItem(param()->playerIdx()).loseFromDamage(
            KartAction::NO_ATTACKER);
    status.setBit(eStatus::Shocked);

    if (timer > m_shockTimer) {
        m_shockTimer = timer;
        m_kartScale->startShrink(0);
    }

    return true;
}

/// @addr{0x80580998}
void KartMove::calcShock() {
    auto &status = state()->status();

    if (status.onBit(eStatus::Shocked)) {
        if (--m_shockTimer == 0) {
            deactivateShock(false);
        }

        m_shockSpeedMultiplier = std::max(0.7f, m_shockSpeedMultiplier - 0.03f);
    } else {
        m_shockSpeedMultiplier = std::min(1.0f, m_shockSpeedMultiplier + 0.05f);
    }
}

/// @addr{0x80580A84}
void KartMove::deactivateShock(bool resetSpeed) {
    status().resetBit(eStatus::Shocked);
    m_shockTimer = 0;
    m_kartScale->endShrink(0);
    cueSound(SoundCue::Grow);

    if (resetSpeed) {
        m_shockSpeedMultiplier = 1.0f;
    }
}

/// @addr{0x8058498C}
void KartMove::enterCannon() {
    const bool wasHovering = antiGravity();
    const unsigned previousHoverSerial = m_antiGravitySerial;
    init(true, true);
    physics()->clearDecayingRot();
    m_boost.resetActive();

    auto &status = KartObjectProxy::status();

    status.resetBit(eStatus::Boost);

    cancelJumpPad();
    clearRampBoost();
    clearZipperBoost();
    clearSsmt();
    clearOffroadInvincibility();

    dynamics()->reset();

    clearDrift();

    status.resetBit(eStatus::Hop, eStatus::CannonStart)
            .setBit(eStatus::InCannon, eStatus::SkipWheelCalc);
    m_cannonHover = mkw::racePlatformFeature(mkw::PlatformFeature::AntiGravity) &&
        mkw::rd_glider::cannonKeepsHover(mkw::ActiveHoverCoursePolicy);
    // Both Electrodrome cannon points are glide exits from the banked roads.
    m_hoverCannonLanding = m_cannonHover &&
        mkw::ActiveHoverCoursePolicy == mkw::HoverCoursePolicy::Electrodrome;
    if (m_hoverCannonLanding) {
        m_antiGravitySerial = previousHoverSerial + !wasHovering;
    } else if (m_cannonHover && !m_entireCourseHover) {
        ++m_antiGravitySerial;
    }

    const auto [cannonPos, cannonDir] = getCannonPosRot();
    m_cannonEntryPos = pos();
    m_cannonEntryOfs = cannonPos - pos();
    m_cannonEntryOfsLength = m_cannonEntryOfs.normalise();
    m_cannonEntryOfs.normalise();
    m_dir = m_cannonEntryOfs;
    m_vel1Dir = m_cannonEntryOfs;
    m_cannonOrthog = EGG::Vector3f::ey.perpInPlane(m_cannonEntryOfs, true);
    m_cannonProgress.setZero();
    Field::ObjectCannon::activateFirst();
    cueSound(SoundCue::Cannon);
}

/// @addr{0x80584D58}
void KartMove::calcCannon() {
    auto [cannonPos, cannonDir] = getCannonPosRot();
    EGG::Vector3f forwardXZ = cannonPos - m_cannonEntryPos - m_cannonProgress;
    EGG::Vector3f forward = forwardXZ;
    f32 forwardLength = forward.normalise();
    forwardXZ.y = 0;
    forwardXZ.normalise();
    EGG::Vector3f local94 = m_cannonEntryOfs;
    local94.y = 0;
    local94.normalise();
    m_speedRatioCapped = 1.0f;
    m_speedRatio = 1.5f;
    EGG::Matrix34f cannonOrientation;
    cannonOrientation.makeOrthonormalBasis(forward, EGG::Vector3f::ey);
    EGG::Vector3f up = cannonOrientation.multVector33(EGG::Vector3f::ey);
    m_smoothedUp = up;
    m_up = up;

    if (forwardLength < 30.0f || local94.dot(forwardXZ) <= 0.0f) {
        exitCannon();
        return;
    }

    m_smoothedForward = cannonOrientation.multVector33(EGG::Vector3f::ez);
    m_speed = m_baseSpeed;
    const auto *cannonPoint =
            System::CourseMap::Instance()->getCannonPoint(state()->cannonPointId());
    size_t cannonParameterIdx = std::max<s16>(0, cannonPoint->parameterIdx());
    ASSERT(cannonParameterIdx < CANNON_PARAMETERS.size());
    const auto &cannonParams = CANNON_PARAMETERS[cannonParameterIdx];
    f32 newSpeed = cannonParams.speed;
    if (forwardLength < cannonParams.decelFactor) {
        f32 factor = std::max(0.0f, forwardLength / cannonParams.decelFactor);

        newSpeed = cannonParams.endDecel;
        if (newSpeed <= 0.0f) {
            newSpeed = m_baseSpeed;
        }

        newSpeed += factor * (cannonParams.speed - newSpeed);
        if (cannonParams.endDecel > 0.0f) {
            m_speed = std::min(newSpeed, m_speed);
        }
    }

    m_cannonProgress += m_cannonEntryOfs * newSpeed;

    EGG::Vector3f newPos = EGG::Vector3f::zero;
    if (cannonParams.height > 0.0f) {
        f32 fVar9 = EGG::Mathf::SinFIdx(
                (1.0f - (forwardLength / m_cannonEntryOfsLength)) * 180.0f * DEG2FIDX);
        newPos = fVar9 * cannonParams.height * m_cannonOrthog;
    }

    dynamics()->setPos(m_cannonEntryPos + m_cannonProgress + newPos);
    m_dir = m_cannonEntryOfs;
    m_vel1Dir = m_cannonEntryOfs;

    calcRotCannon(forward);

    dynamics()->setExtVel(EGG::Vector3f::zero);
}

/// @addr{0x805855BC}
void KartMove::calcRotCannon(const EGG::Vector3f &forward) {
    EGG::Vector3f local48 = forward;
    local48.normalise();
    EGG::Vector3f local54 = bodyFront();
    EGG::Vector3f local60 = local54 + ((local48 - local54) * 0.3f);
    local54.normalise();
    local60.normalise();
    // also local70, localA8
    EGG::Quatf local80;
    local80.makeVectorRotation(local54, local60);
    local80 *= dynamics()->fullRot();
    local80.normalise();
    EGG::Quatf localB8;
    localB8.makeVectorRotation(local80.rotateVector(EGG::Vector3f::ey), smoothedUp());
    EGG::Quatf newRot = local80.slerpTo(localB8.multSwap(local80), 0.3f);
    dynamics()->setFullRot(newRot);
    dynamics()->setMainRot(newRot);
}

/// @addr{0x805852C8}
void KartMove::exitCannon() {
    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::InCannon)) {
        return;
    }

    status.resetBit(eStatus::InCannon, eStatus::SkipWheelCalc).setBit(eStatus::AfterCannon);
    m_cannonHover = false;
    if (m_speedModifier > 1.0f) {
        m_speed = m_baseSpeed * (2.0f / 3.0f);
    }
    dynamics()->setIntVel(m_cannonEntryOfs * m_speed);
}

/// @addr{0x805799AC}
void KartMove::triggerRespawn() {
    // A zero-balloon vanish requests rescue too; it must not charge a second
    // fall penalty for the same loss. Ordinary course falls report once here.
    if (!m_battleRecovery.emptyPending() && status().offBit(eStatus::TriggerRespawn,eStatus::InRespawn))
        BattleEvents::Emit(BattleEvents::Kind::Fall,param()->playerIdx());
    m_timeInRespawn = 0;
    status().setBit(eStatus::TriggerRespawn);
    cueSound(SoundCue::Respawn);
}

/// @addr{0x80587B30}
KartMoveBike::KartMoveBike() : m_leanRot(0.0f) {}

/// @addr{0x80589704}
KartMoveBike::~KartMoveBike() = default;

/// @brief STAGE 1+ - Sets the wheelie bit flag and some wheelie-related variables.
/// @addr{0x80588350}
void KartMoveBike::startWheelie() {
    constexpr f32 MAX_WHEELIE_ROTATION = 0.07f;
    constexpr u16 WHEELIE_COOLDOWN = 20;

    status().setBit(eStatus::Wheelie);
    cueSound(SoundCue::Wheelie);
    m_wheelieFrames = 0;
    m_maxWheelieRot = MAX_WHEELIE_ROTATION;
    m_wheelieCooldown = WHEELIE_COOLDOWN;
    m_wheelieRotDec = 0.0f;
    m_autoHardStickXFrames = 0;
}

/// @addr{0x805883C4}
/// @stage 1+
/// @brief Clears the wheelie bit flag and resets the rotation decrement.
void KartMoveBike::cancelWheelie() {
    status().resetBit(eStatus::Wheelie);
    m_wheelieRotDec = 0.0f;
    m_autoHardStickXFrames = 0;
}

/// @addr{0x80587BB8}
void KartMoveBike::createSubsystems(const KartParam::Stats &stats) {
    m_jump = EGG::egg_new<KartJumpBike>(this);
    m_halfPipe = EGG::egg_new<KartHalfPipe>();
    m_kartScale = EGG::egg_new<KartScale>(stats);
}

/// @stage All
/// @brief Every frame, calculates rotation, EV, and angular velocity for the bike.
/// @addr{0x80587D68}
void KartMoveBike::calcVehicleRotation(f32 turn) {
    f32 leanRotInc = m_turningParams->leanRotIncRace;
    f32 leanRotCap = m_turningParams->leanRotCapRace;
    const auto *raceManager = System::RaceManager::Instance();

    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::ChargingSSMT)) {
        if (!raceManager->isStageReached(System::RaceManager::Stage::Race) ||
                EGG::Mathf::abs(m_speed) < 5.0f) {
            leanRotInc = m_turningParams->leanRotIncCountdown;
            leanRotCap = m_turningParams->leanRotCapCountdown;
        }
    } else {
        leanRotInc = m_turningParams->leanRotIncSSMT;
        leanRotCap = m_turningParams->leanRotCapSSMT;
    }

    m_leanRotCap += 0.3f * (leanRotCap - m_leanRotCap);
    m_leanRotInc += 0.3f * (leanRotInc - m_leanRotInc);

    f32 stickX = state()->stickX();
    f32 extVelXFactor = 0.0f;
    f32 leanRotMin = -m_leanRotCap;
    f32 leanRotMax = m_leanRotCap;

    if (status.onBit(eStatus::BeforeRespawn, eStatus::InAction, eStatus::Wheelie,
                eStatus::OverZipper, eStatus::RejectRoadTrigger, eStatus::AirtimeOver20,
                eStatus::SoftWallUnlockRotation, eStatus::SoftWallPush, eStatus::HWG,
                eStatus::CannonStart, eStatus::InCannon)) {
        m_leanRot *= m_turningParams->leanRotDecayFactor;
    } else if (!state()->isDrifting()) {
        if (stickX <= 0.2f) {
            if (stickX >= -0.2f) {
                m_leanRot *= m_turningParams->leanRotDecayFactor;
            } else {
                m_leanRot -= m_leanRotInc;
                extVelXFactor = m_turningParams->leanRotShallowFactor;
            }
        } else {
            m_leanRot += m_leanRotInc;
            extVelXFactor = -m_turningParams->leanRotShallowFactor;
        }
    } else {
        leanRotMax = m_turningParams->leanRotMaxDrift;
        leanRotMin = m_turningParams->leanRotMinDrift;

        if (m_hopStickX == 1) {
            leanRotMin = -leanRotMax;
            leanRotMax = -m_turningParams->leanRotMinDrift;
        }
        if (m_hopStickX == -1) {
            if (stickX == 0.0f) {
                m_leanRot += (0.5f - m_leanRot) * 0.05f;
            } else {
                m_leanRot += m_turningParams->driftStickXFactor * stickX;
                extVelXFactor = -m_turningParams->leanRotShallowFactor * stickX;
            }
        } else if (stickX == 0.0f) {
            m_leanRot += (-0.5f - m_leanRot) * 0.05f;
        } else {
            m_leanRot += m_turningParams->driftStickXFactor * stickX;
            extVelXFactor = -m_turningParams->leanRotShallowFactor * stickX;
        }
    }

    bool capped = false;
    if (leanRotMin <= m_leanRot) {
        if (leanRotMax < m_leanRot) {
            m_leanRot = leanRotMax;
            capped = true;
        }
    } else {
        m_leanRot = leanRotMin;
        capped = true;
    }

    if (!capped && !m_chargeFlightFrames && !preparingChargeJump() && !chargeJumping()) {
        dynamics()->setExtVel(dynamics()->extVel() + componentXAxis() * extVelXFactor);
    }

    f32 leanRotScalar = state()->isDrifting() ? 0.065f : 0.05f;

    calcStandstillBoostRot();

    dynamics()->setAngVel2(dynamics()->angVel2() +
            EGG::Vector3f(m_standStillBoostRot, turn * wheelieRotFactor(),
                    m_leanRot * leanRotScalar));

    calcDive();

    EGG::Vector3f top = m_up;

    if (status.offBit(eStatus::RejectRoad, eStatus::HalfPipeRamp, eStatus::OverZipper)) {
        f32 scalar = (m_speed >= 0.0f) ? m_speedRatioCapped * 2.0f : 0.0f;
        scalar = std::min(1.0f, scalar);
        top = scalar * m_up + (1.0f - scalar) * EGG::Vector3f::ey;

        if (std::numeric_limits<f32>::epsilon() < top.squaredLength()) {
            top.normalise();
        }
    }

    dynamics()->setTop_(top);
}

/// @brief On init, sets the bike's lean rotation cap and increment.
/// @addr{0x80587C54}
/// In addition to setting the lean rotation cap and increment on init,
/// this function also gets called when falling out-of-bounds.
void KartMoveBike::setTurnParams() {
    static constexpr std::array<TurningParameters, 2> TURNING_PARAMS_ARRAY = {{
            {0.8f, 0.08f, 1.0f, 0.1f, 1.2f, 0.8f, 0.08f, 0.6f, 0.15f, 1.6f, 0.9f, 180},
            {1.0f, 0.1f, 1.0f, 0.05f, 1.5f, 0.7f, 0.08f, 0.6f, 0.15f, 1.3f, 0.9f, 180},
    }};

    KartMove::setTurnParams();

    if (param()->stats().driftType == KartParam::Stats::DriftType::Outside_Drift_Bike) {
        m_turningParams = &TURNING_PARAMS_ARRAY[0];
    } else if (param()->stats().driftType == KartParam::Stats::DriftType::Inside_Drift_Bike) {
        m_turningParams = &TURNING_PARAMS_ARRAY[1];
    }

    if (System::RaceManager::Instance()->isStageReached(System::RaceManager::Stage::Race)) {
        m_leanRotInc = m_turningParams->leanRotIncRace;
        m_leanRotCap = m_turningParams->leanRotCapRace;
    } else {
        m_leanRotInc = m_turningParams->leanRotIncCountdown;
        m_leanRotCap = m_turningParams->leanRotCapCountdown;
    }
}

/// @addr{0x80587D00}
void KartMoveBike::init(bool b1, bool b2) {
    KartMove::init(b1, b2);

    m_leanRot = 0.0f;
    m_leanRotCap = 0.0f;
    m_leanRotInc = 0.0f;
    m_wheelieRot = 0.0f;
    m_maxWheelieRot = 0.0f;
    m_wheelieFrames = 0;
    m_wheelieCooldown = 0;
    m_autoHardStickXFrames = 0;
}

/// @addr{0x80588950}
void KartMoveBike::clear() {
    KartMove::clear();
    cancelWheelie();
}

/// @brief STAGE 1+ - Every frame, checks player input for wheelies and computes wheelie rotation.
/// @addr{0x805883F4}
void KartMoveBike::calcWheelie() {
    constexpr u32 FAILED_WHEELIE_FRAMES = 15;
    constexpr f32 AUTO_WHEELIE_CANCEL_STICK_THRESHOLD = 0.85f;

    if (mkw::racePlatformFeature(mkw::PlatformFeature::Wheelie)) tryStartWheelie();
    m_wheelieCooldown = std::max(0, m_wheelieCooldown - 1);

    auto &status = KartObjectProxy::status();

    if (status.onBit(eStatus::Wheelie)) {
        bool cancelAutoWheelie = false;

        if (status.offBit(eStatus::AutoDrift) ||
                EGG::Mathf::abs(state()->stickX()) <= AUTO_WHEELIE_CANCEL_STICK_THRESHOLD) {
            m_autoHardStickXFrames = 0;
        } else {
            if (++m_autoHardStickXFrames > 15) {
                cancelAutoWheelie = true;
            }
        }

        ++m_wheelieFrames;
        if (m_turningParams->maxWheelieFrames < m_wheelieFrames || cancelAutoWheelie ||
                (!canWheelie() && FAILED_WHEELIE_FRAMES <= m_wheelieFrames)) {
            cancelWheelie();
        } else {
            m_wheelieRot += 0.01f;
            EGG::Vector3f angVel0 = dynamics()->angVel0();
            angVel0.x *= 0.9f;
            dynamics()->setAngVel0(angVel0);
        }
    } else if (0.0f < m_wheelieRot) {
        m_wheelieRotDec -= 0.001f;
        m_wheelieRotDec = std::max(-0.03f, m_wheelieRotDec);
        m_wheelieRot += m_wheelieRotDec;
    }

    m_wheelieRot = std::max(0.0f, std::min(m_wheelieRot, m_maxWheelieRot));

    f32 vel1DirUp = m_vel1Dir.dot(EGG::Vector3f::ey);

    if (m_wheelieRot > 0.0f) {
        if (vel1DirUp <= 0.5f || m_wheelieFrames < FAILED_WHEELIE_FRAMES) {
            EGG::Vector3f angVel2 = dynamics()->angVel2();
            angVel2.x -= m_wheelieRot * (1.0f - EGG::Mathf::abs(vel1DirUp));
            dynamics()->setAngVel2(angVel2);
        } else {
            cancelWheelie();
        }

        status.setBit(eStatus::WheelieRot);
    } else {
        status.resetBit(eStatus::WheelieRot);
    }
}

/// @stage 2
/// @brief Virtual function that just cancels wheelies when you hop.
/// @addr{0x80588B30}
/// @todo This function may be called without actually hopping (slipdrift), in which case we should
/// rename this function.
void KartMoveBike::onHop() {
    if (status().onBit(eStatus::AutoDrift)) {
        return;
    }

    cancelWheelie();
}

/// @stage 2
/// @brief Called when you collide with a wall. All it does for bikes is cancel wheelies.
void KartMoveBike::onWallCollision() {
    cancelWheelie();
}

/// @stage 2
/// @brief Every frame during a drift, calculates MT charge based on player input.
/// @addr{0x80588888}
void KartMoveBike::calcMtCharge() {
    if (mkw::racePlatformFeature(mkw::PlatformFeature::PurpleDrift)) {
        KartMove::calcMtCharge();
        return;
    }
    constexpr u16 MAX_MT_CHARGE = 270;
    constexpr u16 BASE_MT_CHARGE = 2;
    constexpr f32 BONUS_CHARGE_STICK_THRESHOLD = 0.4f;
    constexpr u16 EXTRA_MT_CHARGE = 3;

    if (m_driftState != DriftState::ChargingMt) {
        return;
    }

    m_mtCharge += BASE_MT_CHARGE;

    f32 stickX = state()->stickX();
    if (-BONUS_CHARGE_STICK_THRESHOLD <= stickX) {
        if (BONUS_CHARGE_STICK_THRESHOLD < stickX && m_hopStickX == -1) {
            m_mtCharge += EXTRA_MT_CHARGE;
        }
    } else if (m_hopStickX != -1) {
        m_mtCharge += EXTRA_MT_CHARGE;
    }

    if (m_mtCharge > MAX_MT_CHARGE) {
        m_mtCharge = MAX_MT_CHARGE;
        m_driftState = DriftState::ChargedMt;
    }
}

/// @addr{0x80588B58}
void KartMoveBike::initOob() {
    KartMove::initOob();
    cancelWheelie();
}

/// @brief STAGE 1+ - Every frame, checks player input to see if we should start or stop a wheelie.
/// @addr{0x80588798}
void KartMoveBike::tryStartWheelie() {
    constexpr s16 COOLDOWN_FRAMES = 20;
    bool dpadUp = inputs()->currentState().trickUp();
    auto &status = KartObjectProxy::status();

    if (status.offBit(eStatus::Wheelie)) {
        if (dpadUp && status.onBit(eStatus::TouchingGround)) {
            if (status.onBit(eStatus::DriftManual, eStatus::WallCollision, eStatus::Wall3Collision,
                        eStatus::Hop, eStatus::DriftAuto, eStatus::InAction)) {
                return;
            }

            if (m_wheelieCooldown > 0) {
                return;
            }

            startWheelie();
        }
    } else if (inputs()->currentState().trickDown() && m_wheelieCooldown <= 0) {
        cancelWheelie();
        m_wheelieCooldown = COOLDOWN_FRAMES;
    }
}

} // namespace Kinoko::Kart
