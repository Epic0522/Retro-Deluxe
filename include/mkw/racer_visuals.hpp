#pragma once
#include <memory>
#include <citro3d.h>
#include <mkw/math.hpp>
#include <mkw/driver_collision_look.hpp>
namespace mkw {
class Renderer;
class Model;
class DriverAnimation;
class RaceItems;
class RaceHud;
class VehicleAnimation;
class WaterPropellers;
namespace rd_glider {class StandardGliders;}
struct WaterPropellerMount;
// Each opponent owns its deforming vertices. Textures remain shared by Model.
class RacerVisuals {
public:
    RacerVisuals();
    ~RacerVisuals();
    bool load();
    void reset();
    void resetAnimation();
    void step(unsigned tick,const RaceItems& items,std::span<const DriverCollisionLook> collisions={},const RaceHud* hud=nullptr);
    // Poses and culls every opponent for this frame, on the job worker where
    // possible. Call after Renderer::begin; race state must not change until draw.
    void prepare(const Renderer& renderer,const RaceItems& items,Vec3 viewer,unsigned tick,bool fullDetail=false,
                 uint16_t detailedBodyMask=0);
    // Draws in racer order; prepares inline first when prepare() was not called.
    // Original vehicle shadow volumes resolve on the world before racers draw.
    void draw(Renderer& renderer,const RaceItems& items,Vec3 viewer,unsigned tick,
              const Model* playerShadow=nullptr,const C3D_Mtx* playerTransform=nullptr,
              const WaterPropellers* propellers=nullptr,rd_glider::StandardGliders* gliders=nullptr);
    unsigned count() const;
    // Physics slots: zero means the local renderer owns the camera.
    void stageViewer(unsigned slot,bool cockpit,bool suppressSpin);
    Vec3 viewerSeat(unsigned slot);
    void setCockpitViewer(unsigned slot);
    bool driverHead(unsigned index,Vec3& world) const;
    const VehicleAnimation* vehicleAnimation(unsigned index) const;
    DriverAnimation* driverAnimation(unsigned index);
    const Model* driverLodModel(unsigned index) const;
    const Model* chassisModel(unsigned index) const;
    const WaterPropellerMount* waterPropellerMount(unsigned index) const;
    const VehicleAnimation* visibleHoverVehicle(unsigned index) const;
    const Model* visibleHoverWheel(unsigned index,unsigned wheel) const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
